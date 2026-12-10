#!/usr/bin/env python3
"""Read-only, loopback-only TErraBuddy fixture server. No device access."""

import argparse
import copy
import json
import mimetypes
import math
import secrets
import threading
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
PLANTS = ROOT / "TErraBuddy/data/plants"
SLUGS = ("aloe", "boston_fern", "jade", "monstera", "peace_lily", "philodendron", "pothos", "rubber_plant", "snake_plant", "spider_plant")
PARAMETERS = ("temperature", "soil_moisture", "light", "daily_light")
LIMITS = ("critical_min", "optimal_min", "optimal_max", "critical_max")
DAYS = ("below_optimal_days", "above_optimal_days")


def profile(slug):
    if slug not in SLUGS:
        raise ValueError("INVALID_PROFILE")
    result = json.loads((PLANTS / (slug + ".json")).read_text(encoding="utf-8"))
    result["user_defined"] = False
    return result


def text_valid(value, maximum, optional=False):
    return isinstance(value, str) and len(value.encode("utf-8")) <= maximum and (bool(value.strip()) or optional and value == "") and all(ord(c) >= 32 and ord(c) != 127 for c in value)


def custom_profile(body):
    if "base_slug" not in body:
        raise ValueError("INVALID_PROFILE")
    manual = body["base_slug"] is None
    result = {} if manual else profile(body["base_slug"])
    patch = body.get("overrides")
    if not isinstance(patch, dict) or set(patch) - {"name", "scientific_name", "persistence", *PARAMETERS}:
        raise ValueError("INVALID_PROFILE")
    for key in ("name", "scientific_name"):
        if key in patch:
            result[key] = patch[key]
    if manual:
        result.setdefault("scientific_name", "")
    if not text_valid(result.get("name"), 47) or not text_valid(result.get("scientific_name"), 63, True):
        raise ValueError("INVALID_PROFILE")
    for temporal in (False, True):
        incoming = patch.get("persistence", {}) if temporal else patch
        if not isinstance(incoming, dict) or temporal and set(incoming) - set(PARAMETERS):
            raise ValueError("INVALID_PROFILE")
        target = result.setdefault("persistence", {}) if temporal else result
        for parameter in PARAMETERS:
            keys = DAYS if temporal and parameter == "daily_light" else LIMITS
            changes = incoming.get(parameter, {})
            if not isinstance(changes, dict) or set(changes) - set(keys) or manual and set(changes) != set(keys):
                raise ValueError("INVALID_PROFILE")
            group = target.setdefault(parameter, {})
            for key in keys:
                if key not in changes:
                    continue
                value = changes[key]
                if value is not None:
                    if type(value) not in (int, float) or not math.isfinite(value):
                        raise ValueError("INVALID_PROFILE")
                    if temporal and (value != int(value) or value <= 0 or value > (49710 if parameter == "daily_light" else 4294967295)):
                        raise ValueError("INVALID_PROFILE")
                    if not temporal and ((parameter != "temperature" and value < 0) or (parameter == "soil_moisture" and value > 100)):
                        raise ValueError("INVALID_PROFILE")
                if manual or group[key]["value"] != value:
                    group[key] = {"value": value, "confidence": "ND" if value is None else "B"}
            if not temporal:
                values = [group[key]["value"] for key in keys]
                known = [value for value in values if value is not None]
                if known != sorted(known) or values[0] is not None and values[1] is not None and values[0] >= values[1] or values[2] is not None and values[3] is not None and values[2] >= values[3]:
                    raise ValueError("INVALID_PROFILE")
    result.update(schema_version=1, id=65535, slug="custom", provisional=True, user_defined=True, identification_confirmed=False, base_slug=body["base_slug"])
    result.pop("sources", None)
    return result


class MockSession:
    """Volatile command simulation only: no environmental scoring or file writes."""
    def __init__(self):
        self.lock = threading.RLock()
        self.reset()

    def reset(self):
        self.boot = "mock-" + secrets.token_hex(4)
        self.generation, self.revision = 1, 1
        self.active = profile("boston_fern")
        self.name, self.pack, self.named = "Pepita", "kawaii", False
        self.token, self.expires = "", 0
        self.operation, self.pending = None, None
        self.metadata_bytes = 0

    def authorised(self, header):
        return bool(self.token) and time.monotonic() < self.expires and header == "Bearer " + self.token

    def identity(self):
        return {"boot_id": self.boot, "generation": self.generation, "revision": self.revision, "slug": self.active["slug"], "user_defined": self.active["user_defined"], "persisted": False}

    def submit(self, path, body):
        if (body.get("expected_boot_id"), body.get("expected_generation"), body.get("expected_revision")) != (self.boot, self.generation, self.revision):
            raise ValueError("CONTEXT_CONFLICT")
        identifier = body.get("request_id", "")
        if not isinstance(identifier, str) or not 1 <= len(identifier) <= 36 or not all(c.isascii() and (c.isalnum() or c in "-_") for c in identifier):
            raise ValueError("INVALID_REQUEST")
        if self.operation and self.operation["operation_id"] == identifier:
            raise ValueError("REQUEST_ID_REUSED")
        if self.pending:
            raise ValueError("COMMAND_BUSY")
        candidate = None
        if path != "/api/v1/preferences":
            if body.get("confirm_new_monitoring_context") is not True:
                raise ValueError("CONFIRMATION_REQUIRED")
            if "new_context" in body and type(body["new_context"]) is not bool:
                raise ValueError("INVALID_REQUEST")
            candidate = custom_profile(body) if path.endswith("custom-profiles") else profile(body.get("slug"))
        elif not ("plant_name" in body or "animation_pack" in body) or ("plant_name" in body and not text_valid(body["plant_name"], 47)) or ("animation_pack" in body and body["animation_pack"] not in ("classic", "kawaii")):
            raise ValueError("INVALID_PREFERENCES")
        self.operation = {"operation_id": identifier, "status": "QUEUED", "generation": self.generation, "revision": self.revision, "noop": False}
        self.pending = (time.monotonic() + 0.05, body, candidate)
        return {"operation_id": identifier, "status": "QUEUED"}

    def apply(self):
        if not self.pending or time.monotonic() < self.pending[0]:
            return
        _, body, candidate = self.pending
        self.pending = None
        noop = False
        if candidate is not None:
            noop = candidate == self.active and not body.get("new_context", False)
            if not noop:
                size = len(json.dumps(candidate).encode())
                if self.metadata_bytes + size > 96 * 1024:
                    self.operation.update(status="FAILED", error={"code": "CONTEXT_METADATA_FAILED"})
                    return
                self.metadata_bytes += size
                self.active = candidate
                self.generation += 1
                if not self.named:
                    self.name = candidate["name"]
        else:
            noop = ("plant_name" not in body or self.named and self.name == body["plant_name"]) and ("animation_pack" not in body or self.pack == body["animation_pack"])
            if "plant_name" in body:
                self.name, self.named = body["plant_name"], True
            if "animation_pack" in body:
                self.pack = body["animation_pack"]
        if not noop:
            self.revision += 1
        self.operation.update(status="SUCCEEDED", generation=self.generation, revision=self.revision, noop=noop)

    def project(self, data):
        self.apply()
        data["boot_id"] = self.boot
        data["profile"].update({key: self.active[key] for key in ("slug", "name", "scientific_name", "provisional", "user_defined")})
        data["profile"].update(generation=self.generation, config_revision=self.revision)
        data["preferences"].update(plant_name=self.name, animation_pack=self.pack, persisted=False)
        data["checkpoint_persistence_enabled"] = self.generation == 1
        if self.generation > 1:
            # A hot-reset fixture has no new evidence; never reuse Boston risk history.
            data["plant"].update(state="UNKNOWN", pending_state=None, transition_pending=False, coverage_adequate=False, coverage_reasons=["INITIAL_ACQUISITION", "DAILY_HISTORY_UNAVAILABLE"])
            data["alerts"] = []
            for reading in data["measurements"].values():
                reading.update(value=None, status="WAIT", sample_age_ms=None)
            for risk in data["assessments"].values():
                risk.update(score=None, adjusted_score=None, level="UNKNOWN", adjusted_level="UNKNOWN", deviation="UNKNOWN", reason="INITIAL_ACQUISITION", exposure_s=None, tolerance_s=None, persistence_ratio=None, attention_due=False, trend_per_hour=None)
            data["daily_light"]["current"] = None
            data["daily_light"]["previous"].update(available=False, reason="NO_VALID_PREVIOUS_DAY", utc_day=None, lux_hours=None, deviation="UNKNOWN", below_days=None, above_days=None, tolerance_s=None, persistence_ratio=None, attention_due=False)
        return data


SESSION = MockSession()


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
            self.respond(200, {"api_version": 1, "mode": "MOCK", "name": "TErraBuddy · local prototype", "firmware": None, "capabilities": {"monitoring": True, "catalogue": True, "custom_profiles": True, "owner_auth": True, "display_selection": False, "preferences_write": True, "profile_switch": True, "watering": False, "telegram": False}})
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
                with SESSION.lock:
                    self.respond(200, SESSION.project(monitoring(scenario_id, int((time.monotonic() - STARTED) * 1000))))
        elif path == "/api/v1/profiles":
            with SESSION.lock:
                self.respond(200, {"items": [{key: value[key] for key in ("slug", "name", "scientific_name", "provisional")} for value in (profile(slug) for slug in SLUGS)], "active": SESSION.identity()})
        elif path.startswith("/api/v1/profiles/"):
            slug = path.removeprefix("/api/v1/profiles/")
            with SESSION.lock:
                if slug == "custom" and SESSION.active["user_defined"]:
                    self.respond(200, SESSION.active)
                elif slug in SLUGS:
                    self.respond(200, profile(slug))
                else:
                    self.error(404, "PROFILE_NOT_FOUND", "Profile not found.")
        elif path == "/api/v1/preferences":
            with SESSION.lock:
                self.respond(200, {"context": SESSION.identity(), "plant_name": SESSION.name, "animation_pack": SESSION.pack, "persisted": False})
        elif path.startswith("/api/v1/operations/"):
            with SESSION.lock:
                SESSION.apply()
                if not SESSION.authorised(self.headers.get("Authorization")):
                    self.error(401, "OWNER_REQUIRED", "Owner session required.")
                elif SESSION.operation and SESSION.operation["operation_id"] == path.removeprefix("/api/v1/operations/"):
                    self.respond(200, SESSION.operation)
                else:
                    self.error(404, "OPERATION_NOT_FOUND", "Operation not found.")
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

    def mutate(self):
        path = urlsplit(self.path).path
        allowed = {"/api/v1/session": "POST", "/api/v1/active-profile": "PUT", "/api/v1/custom-profiles": "POST", "/api/v1/preferences": "PATCH", "/dev/reset": "POST"}
        if allowed.get(path) != self.command:
            return self.reject_mutation()
        host = self.headers.get("Host")
        if host not in {f"127.0.0.1:{self.server.server_port}", f"localhost:{self.server.server_port}"} or self.headers.get("Origin") != "http://" + host:
            return self.error(403, "INVALID_ORIGIN", "Same-origin request required.")
        with SESSION.lock:
            if path != "/api/v1/session" and not SESSION.authorised(self.headers.get("Authorization")):
                return self.error(401, "OWNER_REQUIRED", "Owner session required.")
            if self.headers.get("Content-Type") != "application/json":
                return self.error(415, "JSON_REQUIRED", "JSON required.")
            try:
                length = int(self.headers.get("Content-Length", 0))
                if not 0 < length <= (4096 if path.endswith("custom-profiles") else 512):
                    return self.error(413, "BODY_TOO_LARGE", "Invalid length.")
                self.connection.settimeout(3)
                body = json.loads(self.rfile.read(length))
                if not isinstance(body, dict):
                    raise ValueError("INVALID_REQUEST")
                if path == "/api/v1/session":
                    if body != {"code": "DEMO1234"}:
                        return self.error(401, "INVALID_OR_EXPIRED_CODE", "Use the local demo code.")
                    SESSION.token, SESSION.expires = secrets.token_hex(16), time.monotonic() + 1800
                    return self.respond(200, {"token": SESSION.token, "expires_in_s": 1800})
                if path == "/dev/reset":
                    SESSION.reset()
                    return self.respond(200, {"mode": "MOCK", "reset": True})
                allowed_fields = {"request_id", "expected_boot_id", "expected_generation", "expected_revision", "slug", "new_context", "confirm_new_monitoring_context", "base_slug", "overrides", "plant_name", "animation_pack"}
                if set(body) - allowed_fields:
                    raise ValueError("INVALID_REQUEST")
                return self.respond(202, SESSION.submit(path, body))
            except (ValueError, KeyError, TypeError) as error:
                code = str(error) if str(error) in {"INVALID_PROFILE", "INVALID_PREFERENCES", "CONTEXT_CONFLICT", "COMMAND_BUSY", "REQUEST_ID_REUSED", "CONFIRMATION_REQUIRED", "INVALID_REQUEST"} else "INVALID_JSON"
                return self.error(409 if code in {"CONTEXT_CONFLICT", "COMMAND_BUSY", "REQUEST_ID_REUSED"} else 422, code, code)

    do_POST = mutate
    do_PUT = mutate
    do_PATCH = mutate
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
