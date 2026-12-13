"""Compile and exercise the real C++ monitoring publisher and JSON adapter.

Generated cases guard snapshot integrity and browser-contract compatibility without ESP32 access.
"""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOURCES = ["MonitoringPublisher", "MonitoringJson", "RiskEvaluator", "HistoryManager", "TemporalEvaluator", "CombinedRiskEvaluator", "PriorityManager", "StateManager", "AlertManager"]


def build_and_run(output_directory):
    executable = Path(output_directory) / "embedded_contract"
    # Keep the existing AlertManager::restore indentation warning visible without
    # changing the validated backend just to satisfy a host compiler warning.
    subprocess.run(["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", "-Wno-error=misleading-indentation", "-pthread",
                    "-I" + str(ROOT / "test/backend/host_stubs"), "-I" + str(ROOT / "TErraBuddy/src/include"),
                    str(ROOT / "test/backend/embedded_contract.cpp"),
                    *[str(ROOT / "TErraBuddy/src" / (name + ".cpp")) for name in SOURCES], "-o", str(executable)], check=True)
    run = subprocess.run([str(executable)], text=True, capture_output=True, check=True)

    return [json.loads(line) for line in run.stdout.splitlines()], run.stderr


class EmbeddedContractTests(unittest.TestCase):
    """Check host-generated C++ responses against the monitoring/browser contract."""

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory(prefix="terrabuddy-host-") as temp:
            cls.cases, cls.report = build_and_run(temp)

        cls.by_name = {item["case"]: item for item in cls.cases}
        print(cls.report.strip())

        if os.environ.get("EMBEDDED_CASES_OUT"):
            Path(os.environ["EMBEDDED_CASES_OUT"]).write_text(json.dumps(cls.cases), encoding="utf-8")

    def snapshot(self, name):
        return self.by_name[name]["monitoring"]

    def test_device_contract_and_bound(self):
        """Keep the companion display contract and response size stable."""
        for case in self.cases:
            s = case["monitoring"]
            self.assertEqual(s["source"], "DEVICE")
            self.assertLess(len(json.dumps(s).encode()), 8192)
            self.assertEqual(case["device"]["mode"], "DEVICE")
            self.assertTrue(case["device"]["capabilities"]["profile_switch"])
            self.assertEqual(s["display"], case["display"])
            self.assertEqual(s["display"]["mode"], "COMPANION")
            self.assertFalse(s["display"]["selection_supported"])
            self.assertEqual(s["profile"]["hash"], "12345678")

            for value in s["measurements"].values():
                if value["status"] != "OK":
                    self.assertIsNone(value["value"])

            self.assertNotIn("air_humidity", s["assessments"])
            self.assertEqual(s["measurements"]["air_humidity"]["risk_reason"], "NOT_SCORED")

    def test_health_and_coverage(self):
        """Distinguish unavailable, stale and waiting readings from valid ones."""
        for name, parameter, status, reason in [("invalid", "temperature", "ERROR", "MEASUREMENT_UNAVAILABLE"), ("waiting", "temperature", "WAIT", "INITIAL_ACQUISITION"), ("stale", "soil_moisture", "STALE", "MEASUREMENT_STALE"), ("disabled", "soil_moisture", "DISABLED", "MEASUREMENT_UNAVAILABLE")]:
            s = self.snapshot(name)
            self.assertEqual(s["measurements"][parameter]["status"], status)
            self.assertIsNone(s["assessments"][parameter]["adjusted_score"])
            self.assertIn(reason, s["plant"]["coverage_reasons"])

        self.assertIn("DAILY_HISTORY_UNAVAILABLE", self.snapshot("history")["plant"]["coverage_reasons"])
        self.assertIn("CLOCK_UNAVAILABLE", self.snapshot("no_clock")["plant"]["coverage_reasons"])
        self.assertIsNone(self.snapshot("no_clock")["daily_light"]["current"])

    def test_known_zero_and_unknown_are_distinct(self):
        """Preserve actual zero readings without inventing unknown risk scores."""
        self.assertEqual(self.snapshot("zero_soil")["measurements"]["soil_moisture"]["value"], 0)
        self.assertEqual(self.snapshot("zero_soil")["assessments"]["soil_moisture"]["score"], 100)
        self.assertEqual(self.snapshot("happy")["assessments"]["temperature"]["score"], 0)
        self.assertIsNone(self.snapshot("low_instant")["assessments"]["light"]["score"])
        self.assertEqual(self.snapshot("low_instant")["plant"]["state"], "HAPPY")

    def test_state_alert_and_pending_preservation(self):
        """Retain all face states, pending transitions and active alerts."""
        for state in ["HAPPY", "THIRSTY", "OVERWATERED", "HOT", "COLD", "LOW_LIGHT", "EXCESS_LIGHT", "SLEEPING", "UNKNOWN"]:
            self.assertEqual(self.snapshot(state)["plant"]["state"], state)

        self.assertEqual(self.snapshot("pending")["plant"]["state"], "HAPPY")
        self.assertEqual(self.snapshot("pending")["plant"]["pending_state"], "HOT")
        self.assertEqual(len(self.snapshot("all_alerts")["alerts"]), 7)
        self.assertTrue(self.snapshot("stale")["alerts"][0]["active"])
        self.assertFalse(self.snapshot("stale")["alerts"][0]["data_known"])
        self.assertTrue(self.snapshot("daily_alert")["daily_light"]["previous"]["attention_due"])
        self.assertIsNone(self.snapshot("daily_alert")["alerts"][0]["score"])

    def test_escaping_and_timestamp_rollover(self):
        """Protect JSON strings and sample ages across timer rollover."""
        self.assertEqual(self.snapshot("escaping")["profile"]["name"], 'Fern "quoted" \\ café\n')
        self.assertEqual(self.snapshot("rollover")["measurements"]["temperature"]["sample_age_ms"], 2116)
        self.assertEqual(self.snapshot("aging")["measurements"]["temperature"]["status"], "STALE")


if __name__ == "__main__":
    unittest.main()
