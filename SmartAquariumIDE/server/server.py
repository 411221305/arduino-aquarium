"""Run on the UNO Q Linux side after uploading the sketch with Arduino IDE."""
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Event, Lock, RLock, Thread
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent
FISH_COUNT = 20
FISH_MASK = (1 << FISH_COUNT) - 1
REGION_COUNT = 3
STATIC = {
    "/": ("index.html", "text/html; charset=utf-8"),
    "/fish-catalog.js": ("fish-catalog.js", "text/javascript; charset=utf-8"),
    "/app.js": ("app.js", "text/javascript; charset=utf-8"),
    "/style.css": ("style.css", "text/css; charset=utf-8"),
}
STATIC.update({f"/fish/{i}.png": (f"fish/{i}.png", "image/png") for i in range(FISH_COUNT)})
QTE_PERIOD = (2400, 2100, 1800)
QTE_LOW = (340, 180, 560)
QTE_HIGH = (660, 470, 810)
QTE_MODES = ("timing", "hold", "timing", "taps", "timing")
QTE_ROUNDS = 3
QTE_TIMING = (0, 0, 1, 0, 2)
QTE_INPUTS = {"press": 0, "hold_start": 1, "hold_release": 2, "hold_cancel": 3}


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(10)

    def log_message(self, format, *args):
        if not getattr(self, "path", "").startswith(("/api/state", "/api/performance")):
            super().log_message(format, *args)

    def respond(self, status, body, content_type="application/json; charset=utf-8"):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def state(self):
        tank, owned, target, phase, result = self.server.fish_store.sync()
        outcome = result % 4
        qte = None
        if phase == 3:
            packed = int(self.server.bridge.call("get_qte_progress", timeout=3))
            if packed >= 0:
                round_index = (packed >> 13) & 7
                challenge = (packed >> 24) & 7
                if round_index < QTE_ROUNDS and challenge < len(QTE_MODES):
                    timing = QTE_TIMING[challenge]
                    qte = {"elapsed_ms": packed & 8191, "round": round_index,
                           "rounds": QTE_ROUNDS, "mode": QTE_MODES[challenge], "challenge": challenge,
                           "misses": (packed >> 16) & 3, "notice": (packed >> 18) & 3,
                           "held": bool((packed >> 20) & 1), "taps": (packed >> 21) & 7,
                           "hold_min_ms": 900, "hold_max_ms": 1700, "hold_limit_ms": 2200,
                           "tap_goal": 4, "tap_window_ms": 1800, "tap_gap_ms": 700,
                           "period_ms": QTE_PERIOD[timing],
                           "zone_start": QTE_LOW[timing], "zone_end": QTE_HIGH[timing],
                           "timeout_ms": 6500}
        result_body = None
        if result == 4:
            result_body = {"outcome": "pull_failed"}
        elif outcome:
            result_body = {"outcome": ("", "caught", "early", "missed")[outcome]}
            if outcome == 1:
                result_body["fish_id"] = result // 4
        return {
            "tank_mask": tank,
            "owned_mask": owned,
            "fishing_target": None,
            "fishing_region": self.server.fish_store.region,
            "fishing_phase": ("idle", "waiting", "bite", "pulling", "escaped", "landing")[phase],
            "fishing_result": result_body,
            "qte": qte,
            "wait_ms": int(self.server.bridge.call("get_wait", timeout=3)),
        }

    def do_GET(self):
        path = urlsplit(self.path).path
        if path in STATIC:
            filename, content_type = STATIC[path]
            self.respond(200, (ROOT / filename).read_bytes(), content_type)
        elif path == "/api/state":
            try:
                self.respond(200, self.state())
            except Exception as exc:
                print(f"Bridge read failed: {exc}", flush=True)
                self.respond(503, {"error": "無法連線到 MCU，請確認已上傳程式。"})
        elif path == "/api/performance":
            try:
                packed = int(self.server.bridge.call("get_frame_stats", timeout=3))
                timing = int(self.server.bridge.call("get_frame_timing", timeout=3))
                self.respond(200, {"fps": (packed >> 17) / 10,
                                   "pixel_bytes_per_frame": packed & 131071,
                                   "render_ms": timing & 255,
                                   "transfer_ms": (timing >> 8) & 1023,
                                   "windows_per_frame": timing >> 18})
            except Exception as exc:
                print(f"Frame stats read failed: {exc}", flush=True)
                self.respond(503, {"error": "無法讀取螢幕更新統計。"})
        else:
            self.respond(404, {"error": "找不到頁面。"})

    def do_POST(self):
        # Require JSON and reject cross-origin browser requests.
        origin = self.headers.get("Origin")
        if origin and urlsplit(origin).netloc != self.headers.get("Host"):
            self.respond(403, {"error": "來源不符。"})
            return
        if self.headers.get_content_type() != "application/json":
            self.respond(415, {"error": "請使用 JSON。"})
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 < length <= 1024:
                raise ValueError("invalid length")
            data = json.loads(self.rfile.read(length))
            if not isinstance(data, dict):
                raise ValueError("invalid body")
        except (ValueError, UnicodeError):
            self.respond(400, {"error": "資料格式錯誤。"})
            return
        try:
            path = urlsplit(self.path).path
            if path == "/api/feed":
                if self.server.bridge.call("simulate_feed", timeout=3) != 1:
                    self.respond(409, {"error": "請等待餵食冷卻或釣魚結束。"})
                    return
            elif path == "/api/fishing/start":
                region = data.get("region", 0)
                if type(region) is not int or not 0 <= region < REGION_COUNT:
                    self.respond(400, {"error": "海域無效。"})
                    return
                with self.server.fish_store.lock:
                    self.server.fish_store.sync()
                    if self.server.bridge.call("start_fishing", region, timeout=3) < 0:
                        self.respond(409, {"error": "正在釣魚或已收集所有魚種。"})
                        return
            elif path == "/api/fishing/reel":
                if self.server.bridge.call("reel_fishing", timeout=3) != 1:
                    self.respond(409, {"error": "目前無法收竿，請查看釣魚狀態。"})
                    return
            elif path == "/api/fishing/pull":
                if self.server.bridge.call("pull_fishing", 0, -1, timeout=3) != 1:
                    self.respond(409, {"error": "目前無法拉線，請稍後再試。"})
                    return
            elif path == "/api/fishing/input":
                action = data.get("action")
                round_index = data.get("round")
                if (not isinstance(action, str) or action not in QTE_INPUTS or
                        type(round_index) is not int or not 0 <= round_index < QTE_ROUNDS):
                    self.respond(400, {"error": "QTE 操作無效。"})
                    return
                if self.server.bridge.call("pull_fishing", QTE_INPUTS[action], round_index, timeout=3) != 1:
                    self.respond(409, {"error": "目前無法執行此操作。"})
                    return
                self.respond(200, {"accepted": True})
                return
            elif path == "/api/fish/manage":
                fish_id = data.get("id")
                action = data.get("action")
                if type(fish_id) is not int or not 0 <= fish_id < FISH_COUNT or action not in ("remove", "add"):
                    self.respond(400, {"error": "魚隻操作無效。"})
                    return
                with self.server.fish_store.lock:
                    self.server.fish_store.sync()
                    if self.server.bridge.call("manage_fish", fish_id, int(action == "add"), timeout=3) != 1:
                        self.respond(409, {"error": "釣魚中、魚缸已滿或魚隻狀態已改變。"})
                        return
                    self.server.fish_store.sync()
            else:
                self.respond(404, {"error": "找不到操作。"})
                return
            self.respond(200, self.state())
        except Exception as exc:
            print(f"Bridge action failed: {exc}", flush=True)
            self.respond(503, {"error": "操作結果未知，請重新整理狀態。"})


class LockedBridge:
    def __init__(self, bridge):
        self.bridge = bridge
        self.lock = Lock()

    def call(self, *args, **kwargs):
        with self.lock:
            return self.bridge.call(*args, **kwargs)


class FishStore:
    """Keep tank membership and ownership across restarts."""
    def __init__(self, bridge, path):
        self.bridge = bridge
        self.path = path
        self.lock = RLock()
        self.uptime = None
        self.saved = None
        self.region = None
        self.needs_migration = False
        if path.exists():
            data = json.loads(path.read_text(encoding="utf-8"))
            version = data.get("version")
            if version == 3:
                tank, owned = data["tank"], data["owned"]
            elif version == 2:
                value = data["inventory"]
                if type(value) is not int or not 0 <= value < (1 << 24):
                    raise ValueError("Invalid saved fish inventory")
                tank, owned = value & 4095, value >> 12
                self.needs_migration = True
            elif version is None:
                value = data.get("inventory")
                if value is None:
                    mask = data["mask"]
                    if type(mask) is not int or not 0 <= mask <= 15:
                        raise ValueError("Invalid saved fish mask")
                    value = mask | (15 << 8)
                if type(value) is not int or not 0 <= value <= 65535:
                    raise ValueError("Invalid saved fish inventory")
                tank, owned = value & 255, value >> 8
                self.needs_migration = True
            else:
                raise ValueError("Unsupported fish state version")
            if (type(tank) is not int or type(owned) is not int or
                    not 0 <= tank <= FISH_MASK or not 0 <= owned <= FISH_MASK or
                    tank & ~owned or tank.bit_count() > 4):
                raise ValueError("Invalid saved fish mask")
            self.saved = (tank, owned)

    def sync(self):
        with self.lock:
            uptime = int(self.bridge.call("get_uptime", timeout=3))
            raw = int(self.bridge.call("get_fish_state", timeout=3))
            owned = int(self.bridge.call("get_owned_fish", timeout=3))
            rebooted = self.uptime is not None and uptime < self.uptime
            initial = self.uptime is None
            if (rebooted or initial) and self.saved is not None and raw >> 20 == 0:
                if self.bridge.call("restore_fish", *self.saved, timeout=3) != 1:
                    raise RuntimeError("Unable to restore fish")
                raw, owned = self.saved
            self.uptime = uptime
            tank = raw & FISH_MASK
            target = ((raw >> 20) & 31) - 1
            phase = (raw >> 25) & 7
            self.region = (raw >> 28) & 3 if target >= 0 else None
            result = int(self.bridge.call("get_fishing_result", timeout=3))
            if tank & ~owned:
                raise RuntimeError("Inconsistent fish state")
            inventory = (tank, owned)
            if inventory != self.saved or self.needs_migration:
                temporary = self.path.with_suffix(".json.tmp")
                temporary.write_text(json.dumps({"version": 3, "tank": tank, "owned": owned}) + "\n", encoding="utf-8")
                temporary.replace(self.path)
                self.saved = inventory
                self.needs_migration = False
            return tank, owned, target if 0 <= target < FISH_COUNT else None, phase, result

    def watch(self, stop):
        while not stop.wait(1):
            try:
                self.sync()
            except Exception as exc:
                print(f"Fish state sync failed: {exc}", flush=True)


class Server(ThreadingHTTPServer):
    daemon_threads = True
    request_queue_size = 32


def main():
    from arduino.router_bridge import Bridge

    bridge = Bridge()
    if not bridge.connect(timeout=5):
        bridge.disconnect()
        raise SystemExit("無法連線到 Arduino Router，請確認 UNO Q 已開機。")
    try:
        if bridge.call("get_protocol_version", timeout=3) != 5:
            raise SystemExit("請先上傳第四版水族箱程式。")
        with Server(("0.0.0.0", 8080), Handler) as server:
            server.bridge = LockedBridge(bridge)
            server.fish_store = FishStore(server.bridge, ROOT / "fish-state.json")
            server.fish_store.sync()
            stop = Event()
            watcher = Thread(target=server.fish_store.watch, args=(stop,), daemon=True)
            watcher.start()
            print("arduino水族箱網頁已啟動，連接埠 8080。按 Ctrl+C 停止。", flush=True)
            try:
                server.serve_forever()
            finally:
                stop.set()
                watcher.join(timeout=4)
    except KeyboardInterrupt:
        pass
    finally:
        bridge.disconnect()


if __name__ == "__main__":
    main()
