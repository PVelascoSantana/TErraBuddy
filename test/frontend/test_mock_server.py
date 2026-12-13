"""Check fixture semantics and local mock HTTP access without hardware.

Ensures unavailable risks stay unknown and server routes never expose project files.
"""

import importlib.util
import json
import threading
import unittest
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("mock_server", ROOT / "frontend/tools/mock_server.py")
mock = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mock)


class FixtureTests(unittest.TestCase):
    def test_all_states_are_explicit_and_no_nan(self):
        states = set()

        for identifier, scenario in mock.SCENARIOS.items():
            if scenario.get("http_status") or scenario.get("malformed"):
                continue

            data = mock.monitoring(identifier, 200000)
            states.add(data["plant"]["state"])
            json.dumps(data, allow_nan=False)
            self.assertLess(len(json.dumps(data).encode()), 8192)

            for key, reading in data["measurements"].items():
                if reading["status"] == "OK":
                    self.assertIsNotNone(reading["value"])
                    self.assertLessEqual(reading["sample_age_ms"], reading["max_age_ms"])
                else:
                    self.assertIsNone(reading["value"])

                if key != "air_humidity":
                    risk = data["assessments"][key]

                    if risk["adjusted_level"] == "UNKNOWN":
                        self.assertIsNone(risk["adjusted_score"])

            self.assertNotIn("air_humidity", data["assessments"])

        self.assertEqual(states, {"HAPPY", "THIRSTY", "OVERWATERED", "HOT", "COLD", "LOW_LIGHT", "EXCESS_LIGHT", "SLEEPING", "UNKNOWN"})

    def test_fixture_selection_is_isolated(self):
        mock.monitoring("thirsty", 800000)
        happy = mock.monitoring("happy", 0)
        self.assertEqual(happy, mock.BASE)
        self.assertEqual(happy["plant"]["state"], "HAPPY")
        self.assertEqual(happy["alerts"], [])

    def test_instantaneous_low_light_is_not_daily_deficiency(self):
        data = mock.monitoring("low_instant")
        self.assertIsNone(data["assessments"]["light"]["adjusted_score"])
        self.assertEqual(data["plant"]["state"], "HAPPY")
        self.assertFalse(data["daily_light"]["previous"]["attention_due"])
        self.assertEqual(data["alerts"], [])

    def test_history_clock_sensor_and_stale_are_distinct(self):
        for identifier, reason in [("unknown", "DAILY_HISTORY_UNAVAILABLE"), ("unavailable", "MEASUREMENT_UNAVAILABLE"), ("stale", "MEASUREMENT_STALE"), ("no_clock", "CLOCK_UNAVAILABLE")]:
            self.assertIn(reason, mock.monitoring(identifier)["plant"]["coverage_reasons"])

        self.assertIsNone(mock.monitoring("no_clock")["daily_light"]["current"])
        stale = mock.monitoring("stale")
        self.assertTrue(stale["alerts"][0]["active"])
        self.assertFalse(stale["alerts"][0]["data_known"])


class ServerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = mock.ThreadingHTTPServer(("127.0.0.1", 0), mock.Handler)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
        cls.base = f"http://127.0.0.1:{cls.server.server_port}"

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join()

    def request(self, path, method="GET", headers=None):
        try:
            response = urlopen(Request(self.base + path, method=method, headers=headers or {}), timeout=3)
        except HTTPError as error:
            response = error

        with response:
            return response.status, response.headers, response.read()

    def test_static_root_and_monitoring(self):
        status, headers, body = self.request("/")
        self.assertEqual(status, 200)
        self.assertIn(b'lang="es"', body)
        self.assertIn("script-src 'self'", headers["Content-Security-Policy"])
        status, headers, body = self.request("/api/v1/monitoring")
        self.assertEqual(status, 200)
        self.assertEqual(headers["Cache-Control"], "no-store")
        self.assertEqual(json.loads(body)["plant"]["state"], "HAPPY")

    def test_read_only_and_no_filesystem_leak(self):
        for method in ["POST", "PUT", "DELETE"]:
            self.assertEqual(self.request("/api/v1/preferences", method)[0], 405)

        self.assertEqual(self.request("/api/v1/preferences", "PATCH")[0], 403)

        for path in ["/../plants/boston_fern.json", "/%2e%2e/plants/boston_fern.json", "/.git/config"]:
            self.assertEqual(self.request(path)[0], 403)

        for path in ["/logs/monitoring.csv", "/plants/boston_fern.json", "/js/", "/dev/not-found"]:
            self.assertEqual(self.request(path)[0], 404)

    def test_scenarios_do_not_change_server_state(self):
        status, _, body = self.request("/api/v1/monitoring", headers={"X-Mock-Scenario": "cold"})
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["plant"]["state"], "COLD")
        _, _, body = self.request("/api/v1/monitoring")
        self.assertEqual(json.loads(body)["plant"]["state"], "HAPPY")
        self.assertEqual(self.request("/api/v1/monitoring", headers={"X-Mock-Scenario": "disconnected"})[0], 503)
        self.assertEqual(self.request("/api/v1/monitoring", headers={"X-Mock-Scenario": "invalid"})[0], 404)

    def test_host_and_capabilities(self):
        self.assertEqual(self.request("/", headers={"Host": "untrusted.example"})[0], 403)
        _, _, body = self.request("/api/v1/device")
        device = json.loads(body)
        self.assertEqual(device["mode"], "MOCK")
        self.assertTrue(device["capabilities"]["profile_switch"])
        _, _, body = self.request("/api/v1/display")
        self.assertFalse(json.loads(body)["selection_supported"])


if __name__ == "__main__":
    unittest.main()
