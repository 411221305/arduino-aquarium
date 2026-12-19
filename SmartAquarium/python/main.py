from arduino.app_utils import App, Bridge
from arduino.app_bricks.web_ui import WebUI

ui = WebUI()


def state():
    return {
        "palette": int(Bridge.call("get_palette")),
        "count": int(Bridge.call("get_count")),
        "wait_ms": int(Bridge.call("get_wait")),
    }


def send_error(client, message):
    ui.send_message("aquarium_error", {"message": message}, client)


def initial_state(client, data):
    try:
        ui.send_message("aquarium_state", state(), client)
    except Exception as exc:
        print(f"State read failed: {exc}")
        send_error(client, "無法讀取 UNO Q 狀態，請稍後重試。")


def change_palette(client, data):
    try:
        value = data.get("palette") if isinstance(data, dict) else None
        if type(value) is not int or not 0 <= value <= 3:
            send_error(client, "色彩選項無效。")
            return
        if int(Bridge.call("set_palette", value)) < 0:
            send_error(client, "UNO Q 拒絕色彩設定。")
            return
        ui.send_message("aquarium_state", state())
    except Exception as exc:
        print(f"Palette change failed: {exc}")
        send_error(client, "色彩設定失敗，請稍後重試。")


def feed(client, data):
    try:
        accepted = int(Bridge.call("simulate_feed")) == 1
        ui.send_message("aquarium_state", state())
        if not accepted:
            send_error(client, "請等待冷卻時間結束。")
    except Exception as exc:
        print(f"Feed simulation failed: {exc}")
        send_error(client, "操作結果未知，請重新整理狀態後再試。")


ui.on_message("get_state", initial_state)
ui.on_message("set_palette", change_palette)
ui.on_message("simulate_feed", feed)
App.run()
