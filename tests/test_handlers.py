import importlib.util
import pathlib
import sys
import types
import unittest
from unittest.mock import MagicMock, patch


class HandlerTests(unittest.TestCase):
    def setUp(self):
        self.bridge = MagicMock()
        self.ui = MagicMock()
        utils = types.ModuleType("arduino.app_utils")
        utils.App = MagicMock()
        utils.Bridge = self.bridge
        web = types.ModuleType("arduino.app_bricks.web_ui")
        web.WebUI = MagicMock(return_value=self.ui)
        self.modules = patch.dict(sys.modules, {
            "arduino.app_utils": utils,
            "arduino.app_bricks.web_ui": web,
        })
        self.modules.start()
        path = pathlib.Path(__file__).resolve().parents[1] / "SmartAquarium/python/main.py"
        spec = importlib.util.spec_from_file_location("aquarium_handlers", path)
        self.handlers = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.handlers)

    def tearDown(self):
        self.modules.stop()

    def test_invalid_palette_is_rejected(self):
        for value in (-1, 4, True, "1", None):
            self.handlers.change_palette("client", {"palette": value})
        self.bridge.call.assert_not_called()
        self.assertEqual(self.ui.send_message.call_count, 5)

    def test_state_is_read_from_board(self):
        self.bridge.call.side_effect = [2, 7, 1234]
        self.handlers.initial_state("client", {})
        self.ui.send_message.assert_called_once_with(
            "aquarium_state", {"palette": 2, "count": 7, "wait_ms": 1234}, "client"
        )

    def test_rejected_feed_reports_cooldown(self):
        self.bridge.call.side_effect = [0, 0, 1, 9000]
        self.handlers.feed("client", {})
        self.assertEqual(self.ui.send_message.call_args.args[0], "aquarium_error")

    def test_bridge_failure_does_not_report_success(self):
        self.bridge.call.side_effect = RuntimeError("offline")
        self.handlers.change_palette("client", {"palette": 1})
        self.assertEqual(self.ui.send_message.call_args.args[0], "aquarium_error")


if __name__ == "__main__":
    unittest.main()
