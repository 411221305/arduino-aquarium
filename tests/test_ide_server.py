import importlib.util
import json
import tempfile
from pathlib import Path
from threading import Thread
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen

path = Path(__file__).resolve().parents[1] / "SmartAquariumIDE/server/server.py"
spec = importlib.util.spec_from_file_location("ide_server", path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class FakeBridge:
    def __init__(self):
        self.tank = 15
        self.owned = 15
        self.target = None
        self.region = 0
        self.phase = 0
        self.result = 0
        self.round = 0
        self.challenges = (1, 3, 4)
        self.held = False
        self.taps = 0
        self.wait = 0
        self.uptime = 100

    def call(self, name, *args, timeout):
        if name == "get_fish_state":
            return (self.tank | (((self.target + 1) << 20) | (self.phase << 25) |
                                 (self.region << 28) if self.target is not None else 0))
        if name == "get_owned_fish":
            return self.owned
        if name == "get_fishing_result":
            return self.result
        if name == "get_uptime":
            return self.uptime
        if name == "get_wait":
            return self.wait
        if name == "get_frame_stats":
            return (157 << 17) | 20480
        if name == "get_frame_timing":
            return (13 << 18) | (57 << 8) | 3
        if name == "get_qte_progress":
            return ((self.round << 13) | (int(self.held) << 20) | (self.taps << 21)
                    | (self.challenges[self.round] << 24))
        if name == "simulate_feed":
            if self.wait or self.target is not None:
                return 0
            self.wait = 10000
            return 1
        if name == "start_fishing":
            self.region = args[0]
            candidates = [i for i in range(20) if (0 if i < 12 else 1 if i < 16 else 2) == self.region
                          and not self.owned & (1 << i)]
            if self.target is not None or not candidates:
                return -1
            self.target = candidates[0]
            self.phase = 1
            self.result = 0
            return self.target
        if name == "reel_fishing":
            if self.phase == 1:
                self.result = 2 + self.target * 4
                self.phase = 4
                return 1
            if self.phase == 2:
                self.phase = 3
                self.round = 0
                return 1
            return 0
        if name == "pull_fishing":
            action, expected = args
            if self.phase != 3 or (expected >= 0 and expected != self.round):
                return 0
            challenge = self.challenges[self.round]
            if challenge == 1:
                if action == 1 and not self.held:
                    self.held = True
                    return 1
                if action != 2 or not self.held:
                    return 0
                self.held = False
            elif challenge == 3:
                if action != 0:
                    return 0
                self.taps += 1
                if self.taps < 4:
                    return 1
                self.taps = 0
            elif action != 0:
                return 0
            self.round += 1
            if self.round == 3:
                self.phase = 5
            return 1
        if name == "manage_fish":
            id, add = args
            bit = 1 << id
            if self.target is not None or not self.owned & bit:
                return 0
            if add:
                if self.tank & bit or self.tank.bit_count() >= 4:
                    return 0
                self.tank |= bit
            else:
                self.tank &= ~bit
                self.owned &= ~bit
            return 1
        if name == "restore_fish":
            self.tank, self.owned = args
            return 1
        raise KeyError(name)

    def finish_fishing(self):
        bit = 1 << self.target
        self.owned |= bit
        if self.tank.bit_count() < 4:
            self.tank |= bit
        self.result = 1 + self.target * 4
        self.target = None
        self.phase = 0

    def finish_escape(self):
        self.target = None
        self.phase = 0


class ServerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.path = Path(self.temp.name) / "fish-state.json"
        self.fake = FakeBridge()
        self.server = module.Server(("127.0.0.1", 0), module.Handler)
        self.server.bridge = module.LockedBridge(self.fake)
        self.server.fish_store = module.FishStore(self.server.bridge, self.path)
        self.thread = Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.url = f"http://127.0.0.1:{self.server.server_port}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join()
        self.temp.cleanup()

    def post(self, path, data, **headers):
        req = Request(self.url + path, json.dumps(data).encode(),
                      {"Content-Type": "application/json", **headers}, method="POST")
        with urlopen(req, timeout=3) as response:
            return json.load(response)

    def state(self):
        with urlopen(self.url + "/api/state", timeout=3) as response:
            return json.load(response)

    def manage(self, id, action):
        return self.post("/api/fish/manage", {"id": id, "action": action})

    def test_display_performance(self):
        with urlopen(self.url + "/api/performance", timeout=3) as response:
            self.assertEqual(json.load(response), {
                "fps": 15.7, "pixel_bytes_per_frame": 20480,
                "render_ms": 3, "transfer_ms": 57, "windows_per_frame": 13,
            })

    def test_fishing_management_and_persistence(self):
        fed = self.post("/api/feed", {})
        self.assertEqual(fed["wait_ms"], 10000)
        self.assertNotIn("count", fed)
        with self.assertRaises(HTTPError):
            self.post("/api/feed", {})
        started = self.post("/api/fishing/start", {})
        self.assertEqual(started["fishing_phase"], "waiting")
        self.assertIsNone(started["fishing_target"])
        self.assertIsNone(started["fishing_result"])
        with self.assertRaises(HTTPError):
            self.manage(0, "remove")
        self.assertEqual(self.post("/api/fishing/reel", {})["fishing_result"]["outcome"], "early")
        self.fake.finish_escape()
        self.post("/api/fishing/start", {})
        self.fake.phase = 2
        pulling = self.post("/api/fishing/reel", {})
        self.assertEqual(pulling["fishing_phase"], "pulling")
        self.assertEqual(pulling["qte"]["round"], 0)
        for round_index, actions in enumerate((("hold_start", "hold_release"),
                                               ("press",)*4, ("press",))):
            for action in actions:
                self.post("/api/fishing/input", {"action": action, "round": round_index})
        self.assertEqual(self.state()["fishing_phase"], "landing")
        self.fake.finish_fishing()
        state = self.state()
        self.assertEqual(state["fishing_result"], {"outcome": "caught", "fish_id": 4})
        self.assertEqual((state["tank_mask"], state["owned_mask"]), (15, 31))
        with self.assertRaises(HTTPError):
            self.manage(4, "add")
        self.assertEqual(self.manage(0, "remove")["tank_mask"], 14)
        state = self.manage(4, "add")
        self.assertEqual((state["tank_mask"], state["owned_mask"]), (30, 30))
        self.fake.tank = self.fake.owned = 15
        self.fake.uptime = 1
        state = self.state()
        self.assertEqual((state["tank_mask"], state["owned_mask"]), (30, 30))
        self.assertEqual(json.loads(self.path.read_text()), {"version": 3, "tank": 30, "owned": 30})

    def test_qte_modes_and_invalid_input(self):
        self.post("/api/fishing/start", {})
        self.fake.phase = 2
        self.post("/api/fishing/reel", {})
        for challenges in ((0, 1, 2), (3, 4, 0)):
            self.fake.challenges = challenges
            for index, challenge in enumerate(challenges):
                self.fake.round = index
                qte = self.state()["qte"]
                self.assertEqual((qte["mode"], qte["rounds"], qte["challenge"]),
                                 (module.QTE_MODES[challenge], 3, challenge))
                if challenge in (0, 2, 4):
                    timing = module.QTE_TIMING[challenge]
                    self.assertEqual(qte["period_ms"], module.QTE_PERIOD[timing])
        self.fake.round = 2
        for body in ({"action": "bad", "round": 0}, {"action": "press", "round": True},
                     {"action": "press", "round": 3}):
            with self.assertRaises(HTTPError) as error:
                self.post("/api/fishing/input", body)
            self.assertEqual(error.exception.code, 400)
        with self.assertRaises(HTTPError) as error:
            self.post("/api/fishing/input", {"action": "press", "round": 0})
        self.assertEqual(error.exception.code, 409)

    def test_legacy_state_migration(self):
        self.path.write_text('{"mask": 14}', encoding="utf-8")
        store = module.FishStore(self.server.bridge, self.path)
        self.assertEqual(store.sync(), (14, 15, None, 0, 0))
        self.assertEqual(json.loads(self.path.read_text())["version"], 3)

    def test_extended_species_and_v1_migration(self):
        self.path.write_text(json.dumps({"inventory": 225 | (225 << 8)}), encoding="utf-8")
        store = module.FishStore(self.server.bridge, self.path)
        self.assertEqual(store.sync(), (225, 225, None, 0, 0))
        self.server.fish_store = store
        self.fake.owned |= 1 << 11
        self.assertEqual(store.sync()[1], 225 | (1 << 11))
        self.manage(0, "remove")
        self.assertEqual(self.manage(11, "add")["tank_mask"], 224 | (1 << 11))
        self.assertEqual(self.manage(11, "remove")["owned_mask"], 224)

    def test_new_species_catch_and_thumbnail(self):
        self.fake.target = 11
        self.fake.phase = 5
        self.fake.finish_fishing()
        state = self.state()
        self.assertEqual(state["fishing_result"], {"outcome": "caught", "fish_id": 11})
        self.assertTrue(state["owned_mask"] & (1 << 11))
        images = []
        for i in range(module.FISH_COUNT):
            with urlopen(self.url + f"/fish/{i}.png", timeout=3) as response:
                image = response.read()
                self.assertTrue(image.startswith(b"\x89PNG\r\n\x1a\n"))
                images.append(image)
        self.assertEqual(len(set(images)), module.FISH_COUNT)

    def test_regions_and_v2_migration(self):
        self.path.write_text(json.dumps({"version": 2, "inventory": 225 | (225 << 12)}), encoding="utf-8")
        store = module.FishStore(self.server.bridge, self.path)
        self.assertEqual(store.sync()[:2], (225, 225))
        self.server.fish_store = store
        self.assertEqual(json.loads(self.path.read_text()), {"version": 3, "tank": 225, "owned": 225})
        for region, first in ((1, 12), (2, 16)):
            state = self.post("/api/fishing/start", {"region": region})
            self.assertEqual(state["fishing_region"], region)
            self.assertEqual(self.fake.target, first)
            self.fake.finish_fishing()
            self.assertTrue(self.state()["owned_mask"] & (1 << first))
        for region in (-1, 3, True, "1"):
            with self.assertRaises(HTTPError) as error:
                self.post("/api/fishing/start", {"region": region})
            self.assertEqual(error.exception.code, 400)

    def test_catalog_regions(self):
        catalog = json.loads((path.parent / "fish-catalog.json").read_text(encoding="utf-8"))
        self.assertEqual(len(catalog["fish"]), module.FISH_COUNT)
        self.assertEqual([sum(f["region"] == r for f in catalog["fish"]) for r in range(3)], [12, 4, 4])

    def test_failed_pull_hides_fish_and_preserves_inventory(self):
        self.post("/api/fishing/start", {})
        self.fake.phase = 4
        self.fake.result = 4
        self.fake.finish_escape()
        state = self.state()
        self.assertEqual(state["fishing_result"], {"outcome": "pull_failed"})
        self.assertIsNone(state["qte"])
        self.assertEqual(state["owned_mask"], 15)

    def test_reject_invalid_or_cross_origin(self):
        for data, headers, status in [({"id": True, "action": "remove"}, {}, 400),
                                      ({"id": 0, "action": "remove"}, {"Origin": "http://example.org"}, 403)]:
            with self.assertRaises(HTTPError) as error:
                self.post("/api/fish/manage", data, **headers)
            self.assertEqual(error.exception.code, status)


if __name__ == "__main__":
    unittest.main()
