import importlib.util
import pathlib
import unittest

spec = importlib.util.spec_from_file_location(
    "robolink", pathlib.Path(__file__).parent.parent / "tools" / "robolink.py")
robolink = importlib.util.module_from_spec(spec)
spec.loader.exec_module(robolink)


class FakeLink:
    """trip_after: 单路 measure 在通电状态下累计到第几次后跳闸（模拟保护切断）。"""

    def __init__(self, on=None, fault=None, present=None, trip_after=None):
        self.on = {1: False, 2: False, 3: False, 4: False} | (on or {})
        self.fault = {1: False, 2: False, 3: False, 4: False} | (fault or {})
        self.present = {1: True, 2: True, 3: False, 4: False} | (present or {})
        self.trip_after = trip_after
        self.calls = []
        self._on_measures = {1: 0, 2: 0, 3: 0, 4: 0}

    def channel_obj(self, channel):
        return {"channel": channel, "label": f"CH{channel - 1}",
                "on": self.on[channel], "fault": self.fault[channel],
                "protect_ma": 0, "bus_mv": 0, "current_ma": 0,
                "power_mw": 0, "present": self.present[channel]}

    def call(self, method, params=None, timeout=5.0):
        params = params or {}
        self.calls.append((method, dict(params)))
        if method == "channel_measure":
            channel = params.get("channel", 0)
            if channel != 0 and self.on[channel]:
                self._on_measures[channel] += 1
                if self.trip_after and self._on_measures[channel] >= self.trip_after:
                    self.on[channel] = False
                    self.fault[channel] = True
            if channel == 0:
                return {"channels": [self.channel_obj(c) for c in (1, 2, 3, 4)]}
            return self.channel_obj(channel)
        if method == "channel_status":
            return {"channels": [self.channel_obj(c) for c in (1, 2, 3, 4)]}
        if method == "channel_control":
            channel = params["channel"]
            if params["action"] == "on" and self.fault[channel]:
                raise robolink.RpcError(-32602, "channel fault: clear_fault first")
            self.on[channel] = params["action"] == "on"
            return self.channel_obj(channel)
        if method == "inputs_read":
            return {"x0": True, "x1": True, "x2": True, "x3": True, "x4_mv": 0}
        if method == "play_tune":
            return {"tune": params["name"]}
        raise AssertionError(f"unexpected method {method}")


class PowerCycleTest(unittest.TestCase):
    def test_starts_off_ends_off(self):
        link = FakeLink()
        result = robolink.power_cycle(link, {"channel": 1, "off_ms": 0})
        self.assertFalse(result["final_on"])
        self.assertFalse(link.on[1])

    def test_starts_on_ends_on(self):
        link = FakeLink(on={2: True})
        result = robolink.power_cycle(link, {"channel": 2, "off_ms": 0})
        self.assertTrue(result["final_on"])
        self.assertTrue(link.on[2])

    def test_trip_during_window_final_on_false(self):
        # before 测流(第1次)正常，after 测流(第2次)跳闸: final_on 必须按实测导出
        link = FakeLink(on={1: True}, trip_after=2)
        result = robolink.power_cycle(link, {"channel": 1, "off_ms": 0})
        self.assertFalse(result["final_on"])
        self.assertTrue(result["after"]["fault"])

    def test_bool_channel_rejected(self):
        with self.assertRaises(robolink.RpcError):
            robolink.power_cycle(FakeLink(), {"channel": True})


class WaitInputTest(unittest.TestCase):
    def test_level_string_rejected(self):
        with self.assertRaises(robolink.RpcError):
            robolink.wait_input(FakeLink(), {"input": 0, "level": "false"})

    def test_timeout_returns_matched_false(self):
        result = robolink.wait_input(FakeLink(), {"input": 0, "level": False, "timeout_ms": 0})
        self.assertFalse(result["matched"])


class SelfTestTest(unittest.TestCase):
    def test_missing_and_final_all_off(self):
        link = FakeLink()
        result = robolink.self_test(link, {})
        self.assertFalse(result["pass"])
        self.assertEqual(result["missing"], [3, 4])
        self.assertTrue(all(not c["on"] for c in result["final"]["channels"]))

    def test_restores_was_on(self):
        link = FakeLink(on={2: True})
        robolink.self_test(link, {})
        self.assertTrue(link.on[2])
        self.assertFalse(link.on[1])

    def test_tripped_channel_left_off(self):
        # CH0 在其测试步内跳闸锁存: 测后不得恢复上电
        link = FakeLink(trip_after=1)
        result = robolink.self_test(link, {})
        self.assertTrue(result["channels"][0]["fault"])
        self.assertFalse(link.on[1])


spec2 = importlib.util.spec_from_file_location(
    "rule_example", pathlib.Path(__file__).parent.parent / "tools" / "robolink_rule_example.py")
rule_example = importlib.util.module_from_spec(spec2)
spec2.loader.exec_module(rule_example)


class RuleEdgeTest(unittest.TestCase):
    def test_rising_edge_only(self):
        self.assertTrue(rule_example.triggered(False, True))
        self.assertFalse(rule_example.triggered(True, True))
        self.assertFalse(rule_example.triggered(True, False))
        self.assertFalse(rule_example.triggered(False, False))


if __name__ == "__main__":
    unittest.main()
