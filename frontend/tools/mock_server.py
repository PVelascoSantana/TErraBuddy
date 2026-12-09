#!/usr/bin/env python3
"""Read-only, loopback-only TErraBuddy fixture server. No device access."""

import argparse
import copy
import json
import mimetypes
import secrets
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
WEB_ROOT = ROOT / "TErraBuddy/data/www"
FIXTURES = ROOT / "frontend/fixtures"
BASE = json.loads((FIXTURES / "monitoring.json").read_text(encoding="utf-8"))
BASE["boot_id"] = f"mock-{secrets.token_hex(4)}"
SCENARIOS = {item["id"]: item for item in json.loads((FIXTURES / "scenarios.json").read_text(encoding="utf-8"))}
STARTED = time.monotonic()


def merge(target, patch):
    """Apply authored fixture fields; never evaluate environmental risk."""
    for key, value in patch.items():
        if isinstance(value, dict) and isinstance(target.get(key), dict):
            merge(target[key], value)
        else:
            target[key] = copy.deepcopy(value)
    return target


def monitoring(scenario, elapsed_ms=0):
    result = merge(copy.deepcopy(BASE), SCENARIOS[scenario].get("patch", {}))
    result["uptime_ms"] += elapsed_ms
    result["sequence"] += elapsed_ms // 100
    if result["clock"]["available"]:
        result["clock"]["utc_s"] += elapsed_ms // 1000
    # Simulate fresh sensor delivery, not changing measurements or assessments.
    for key, reading in result["measurements"].items():
        age = reading["sample_age_ms"]
        if age is not None:
            period = 300000 if key == "soil_moisture" else 30000
            reading["sample_age_ms"] = (age + elapsed_ms) % period if reading["status"] == "OK" else age + elapsed_ms
    return result


class Handler(BaseHTTPRequestHandler):
    server_version = "TErraBuddyMock/1"

    def respond(self, status, body, content_type="application/json; charset=utf-8"):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False, allow_nan=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'")
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def error(self, status, code, message):
        self.respond(status, {"error": {"code": code, "message": message, "field": None, "retryable": status == 503}})

    def do_GET(self):
        allowed_hosts = {f"127.0.0.1:{self.server.server_port}", f"localhost:{self.server.server_port}"}
        if self.headers.get("Host") not in allowed_hosts:
            self.error(403, "INVALID_HOST", "Use the loopback server address.")
            return
        path = unquote(urlsplit(self.path).path)
        if path == "/dev/scenarios":
            self.respond(200, {"scenarios": [{"id": s["id"], "label": s["label"]} for s in SCENARIOS.values()]})
        elif path == "/api/v1/device":
            self.respond(200, {"api_version": 1, "mode": "MOCK", "name": "TErraBuddy · local prototype", "firmware": None, "capabilities": {"monitoring": True, "display_selection": False, "preferences_write": False, "profile_switch": False, "watering": False, "telegram": False}})
        elif path == "/api/v1/monitoring":
            scenario_id = self.headers.get("X-Mock-Scenario", "happy")
            scenario = SCENARIOS.get(scenario_id)
            if scenario is None:
                self.error(404, "UNKNOWN_SCENARIO", "Unknown local fixture.")
            elif scenario.get("http_status"):
                self.error(scenario["http_status"], "SIMULATED_DISCONNECTION", "The mock is simulating an unavailable device.")
            elif scenario.get("malformed"):
                self.respond(200, {"api_version": 1})
            else:
                self.respond(200, monitoring(scenario_id, int((time.monotonic() - STARTED) * 1000)))
        elif path == "/api/v1/display":
            self.respond(200, BASE["display"])
        elif path.startswith(("/api/", "/dev/")):
            self.error(404, "NOT_IMPLEMENTED", "This route is not part of the current read-only prototype.")
        else:
            relative = "index.html" if path == "/" else path.lstrip("/")
            candidate = (WEB_ROOT / relative).resolve()
            if not candidate.is_relative_to(WEB_ROOT.resolve()) or any(part.startswith(".") for part in Path(relative).parts):
                self.error(403, "INVALID_PATH", "Asset path is not allowed.")
            elif candidate.is_file() and candidate.suffix in {".html", ".css", ".js", ".svg", ".json"}:
                content_type = mimetypes.guess_type(candidate.name)[0] or "application/octet-stream"
                self.respond(200, candidate.read_bytes(), content_type + "; charset=utf-8")
            else:
                self.error(404, "NOT_FOUND", "Asset not found.")

    def reject_mutation(self):
        self.error(405, "READ_ONLY_PROTOTYPE", "State-changing operations are not implemented.")

    do_POST = reject_mutation
    do_PUT = reject_mutation
    do_PATCH = reject_mutation
    do_DELETE = reject_mutation


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"TErraBuddy mock: http://127.0.0.1:{server.server_port} — simulated data only", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nMock server stopped.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
