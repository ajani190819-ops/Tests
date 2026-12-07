#!/usr/bin/env python3
"""Real Windows WinHTTP/INI fixtures, isolated from installed apps and notes.

Requires preinstalled Python and ziglang==0.17.1. Default execution uses only a
loopback, memory-only HTTP fixture and a disposable LOCALAPPDATA profile.
--probe-branch explicitly adds read-only public discovery/health/status GETs;
it never posts a note, uploads a report, changes proxy/TLS policy or reads the
owner's app profile. A successful probe is not owner-device delivery acceptance.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = Path(__file__).resolve().parent.parent
ZIG_VERSION = "0.17.1"
FIXTURE_KEY = "n-windows-fixture-00000001"
FIXTURE_BODY = "Synthetic Windows transport fixture: café. Not an owner note.".encode("utf-8")
FIXTURE_RECEIPT = "r_0123456789abcdef01234567"
FIXTURE_FIELDS = ("native_windows", "synthetic_fixture", "query_preserved", "http_errors_preserved",
                  "invalid_replies_rejected", "post_redirect_blocked", "rate_backoff")


class NotesTransportFixture(ThreadingHTTPServer):
    """Loopback fixture only: no production receiver/inbox and no disk writes."""
    daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), NotesFixtureHandler)
        self.notes: dict[str, bytes] = {}
        self.note_posts = 0
        self.query_seen = False
        self.redirect_targets = 0


class NotesFixtureHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def reply(self, body: bytes, status=200, headers=None):
        self.send_response(status)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        for name, value in (headers or {}).items():
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/health":
            self.reply(b"ok")
        elif self.path == "/status":
            self.reply(b'{"waiting":false,"wait_id":""}')
        elif self.path == "/echo?ticket=fixture%2Fone&n=2":
            self.server.query_seen = True
            self.reply(b"query-ok")
        elif self.path == "/refused":
            self.reply(b"Fixture access denied", 403)
        elif self.path == "/large":
            self.reply(b"x" * 512)
        elif self.path == "/not-api/health":
            self.reply(b"<html>not the notes API</html>")
        else:
            if self.path == "/must-not-receive-note":
                self.server.redirect_targets += 1
            self.reply(b"Fixture route not found", 404)

    def do_POST(self):
        if self.path == "/must-not-receive-note":
            self.server.redirect_targets += 1
        size = self.headers.get("Content-Length", "")
        if not size.isdecimal() or not 0 < int(size) <= 1024:
            self.reply(b"Invalid fixture size", 400)
            return
        body = self.rfile.read(int(size))
        key = self.headers.get("X-Agent-Note-Key", "")
        if (body != FIXTURE_BODY or key != FIXTURE_KEY or
                self.headers.get("Content-Type") != "text/plain; charset=utf-8"):
            self.reply(b"Invalid fixture payload or headers", 400)
            return
        if self.path == "/redirect-note":
            self.reply(b"", 307, {"Location": "/must-not-receive-note"})
        elif self.path == "/html-note":
            self.reply(b'<html>{"state":"saved","receipt_id":"r_0123456789abcdef01234567"}</html>')
        elif self.path == "/rate-note":
            self.reply(b"Fixture rate limit", 429)
        elif self.path == "/note":
            self.server.note_posts += 1
            self.server.notes[key] = body
            self.reply(json.dumps({"state": "saved", "receipt_id": FIXTURE_RECEIPT}).encode("ascii"))
        else:
            self.reply(b"Fixture route not found", 404)

    def log_message(self, *args):
        pass  # Never log HTTP bodies, keys, paths or arbitrary response text.


def validate_fixture_result(data, returncode):
    if type(returncode) is not int or returncode != 0 or not isinstance(data, dict):
        raise ValueError("Native Notes fixture process failed; not a pass")
    if data.get("schema") != "tests.agent-notes-windows.v1":
        raise ValueError("Wrong Notes fixture schema")
    if any(data.get(field) is not True for field in FIXTURE_FIELDS):
        raise ValueError("Missing/failed native Notes fixture")
    count = data.get("checks")
    if type(count) is not int or not 25 <= count <= 10000 or data.get("owner_acceptance") is not False:
        raise ValueError("Invalid native Notes fixture count/acceptance boundary")
    return data


def validate_probe_result(data, returncode):
    if (not isinstance(data, dict) or data.get("schema") != "tests.agent-notes-public-probe.v1" or
            any(data.get(field) is not True for field in ("native_windows", "read_only")) or
            data.get("owner_acceptance") is not False):
        raise ValueError("Wrong public Notes probe identity/boundary")
    for field in ("discovery_verified", "status_verified"):
        if type(data.get(field)) is not bool:
            raise ValueError("Probe status must be an explicit boolean")
    for field, maximum in (("stage", 6), ("kind", 6), ("code", 0xffffffff)):
        value = data.get(field)
        if type(value) is not int or not 0 <= value <= maximum:
            raise ValueError("Invalid public Notes probe code")
    if data["status_verified"] and not data["discovery_verified"]:
        raise ValueError("Status cannot be verified without the discovered receiver")
    passed = data["discovery_verified"] and data["status_verified"]
    if (type(returncode) is not int or returncode != (0 if passed else 2) or
            (passed and (data["stage"] != 4 or data["kind"] != 0 or data["code"] != 0)) or
            (not passed and data["kind"] == 0)):
        raise ValueError("Probe result/exit code mismatch; not a pass")
    return data


def validate_hosted_probe_result(data, returncode):
    if not isinstance(data, dict) or data.get("schema") != "tests.agent-notes-hosted-probe.v1":
        raise ValueError("Wrong hosted Notes probe identity")
    ported = dict(data, schema="tests.agent-notes-public-probe.v1", discovery_verified=data.get("health_verified"))
    validate_probe_result(ported, returncode)
    return data


def hosted_notice(data):
    passed = data.get("health_verified") is True and data.get("status_verified") is True
    validate_hosted_probe_result(data, 0 if passed else 2)
    # These booleans/enums/numbers are the ONLY API annotation payload. No
    # bodies, origins, device credentials, pairing codes or opaque IDs.
    safe = {k: data[k] for k in ("health_verified", "status_verified", "stage", "kind", "code")}
    return "::notice title=Notes hosted route::" + json.dumps(safe, sort_keys=True)


def validate_output(output):
    path = Path(output)
    if not path.is_absolute() or str(path).startswith(("\\\\", "//")):
        raise ValueError("Use a NEW absolute local output directory")
    for ancestor in (path, *path.parents):
        if ancestor.is_symlink():
            raise ValueError("Output path must not traverse a symlink")
        if os.name == "nt" and ancestor.exists():
            import ctypes
            attributes = ctypes.windll.kernel32.GetFileAttributesW(str(ancestor))
            if attributes != -1 and attributes & 0x400:
                raise ValueError("Output path must not traverse a reparse point")
    path = path.resolve()
    if path == ROOT or ROOT in path.parents or path.exists():
        raise ValueError("Output must be NEW and outside the checkout")
    return path


def profile_snapshot(profile):
    return {str(p.relative_to(profile)): hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else "directory"
            for p in sorted(profile.rglob("*"))}


def create_fixture_profile(directory):
    profile = directory / "fixture-profile"
    (profile / "ProjectHub").mkdir(parents=True)
    (profile / "AgentNotes" / "outbox").mkdir(parents=True)
    # Byte I/O avoids doubling CRs through Windows text newline translation.
    (profile / "ProjectHub" / "config.ini").write_bytes(
        "[Other]\r\nBranch=wrong-section\r\n[Update]\r\nBranch=arena/fixture-tests\r\n".encode("utf-16"))
    (profile / "AgentNotes" / "outbox" / "n-sentinel-00000001.txt").write_bytes(b"Untouched synthetic outbox sentinel")
    return profile


def run_command(command, env, log, timeout):
    process = subprocess.Popen(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        stdout, stderr = process.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], capture_output=True, timeout=10)
        if process.poll() is None:
            process.kill()
        stdout, stderr = process.communicate()
        log.write_bytes((stdout or b"") + (stderr or b"") + b"\nTIMEOUT: not a pass\n")
        raise ValueError("Native Notes process timed out; not a pass") from None
    log.write_bytes((stdout or b"") + (stderr or b""))
    return process.returncode, stdout


def one_json(stdout):
    lines = stdout.decode("utf-8", errors="strict").splitlines()
    if len(lines) != 1:
        raise ValueError("Expected one complete native Notes JSON result")
    return json.loads(lines[0])


def run_review(output, probe_branch=None, probe_hosted=False):
    if os.name != "nt":
        raise ValueError("Real Windows required; cross-compilation is not native execution")
    if importlib.metadata.version("ziglang") != ZIG_VERSION:
        raise ValueError(f"Preinstall ziglang=={ZIG_VERSION}; this runner installs nothing")
    if probe_branch is not None and not re.fullmatch(r"[A-Za-z0-9_./-]{1,63}", probe_branch):
        raise ValueError("Invalid public branch; no arbitrary probe URL is accepted")
    directory = validate_output(output)
    directory.mkdir(parents=True)
    profile = create_fixture_profile(directory)
    before = profile_snapshot(profile)
    env = dict(os.environ, LOCALAPPDATA=str(profile), NOTES_WINDOWS_FIXTURE_PROFILE=str(profile),
               ZIG_GLOBAL_CACHE_DIR=str(directory / "compiler-cache"), ZIG_LOCAL_CACHE_DIR=str(directory / "local-cache"))
    executable = directory / "notes-windows.exe"
    command = [sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-Os", "-s",
               "-Wall", "-Wextra", "-Werror", "-municode", str(ROOT / "tests/native/agent_notes_windows_transport.c"),
               "-luser32", "-lgdi32", "-lshell32", "-ladvapi32", "-lcomctl32", "-lwinhttp", "-lbcrypt", "-o", str(executable)]
    returncode, _ = run_command(command, env, directory / "compile.log", 240)
    if returncode:
        raise ValueError("Native Notes fixture compile failed; see compile.log")
    server = NotesTransportFixture()
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        base = f"http://127.0.0.1:{server.server_port}"
        returncode, stdout = run_command([str(executable), "--fixture", base], env, directory / "fixture.log", 120)
        result = validate_fixture_result(one_json(stdout), returncode)
        if (not server.query_seen or server.redirect_targets != 0 or server.note_posts != 2 or
                server.notes != {FIXTURE_KEY: FIXTURE_BODY}):
            raise ValueError("Independent fixture HTTP assertions failed")
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=5)
    if profile_snapshot(profile) != before:
        raise ValueError("Isolated fixture profile changed; not a pass")
    sources = list((ROOT / "agent-notes/src").rglob("*")) + [ROOT / "tests/native/agent_notes_windows_transport.c",
              ROOT / "shared/win32/suite_emblem.c", ROOT / "shared/win32/hub_tray_host.h", Path(__file__).resolve()]
    payload = {"schema": "tests.agent-notes-windows-report.v1", "owner_acceptance": False,
               "boundary": "Native WinHTTP/INI on isolated synthetic fixtures; not installed-app, owner-device or real inbox delivery acceptance",
               "fixture": result, "fixture_profile_unchanged": True,
               "fixture_exe_sha256": hashlib.sha256(executable.read_bytes()).hexdigest(),
               "source_sha256": {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                                 for p in sorted(sources) if p.is_file()}}
    probe_failed = False
    if probe_branch is not None:
        returncode, stdout = run_command([str(executable), "--probe", probe_branch], env, directory / "public-probe.log", 120)
        payload["public_probe"] = validate_probe_result(one_json(stdout), returncode)
        probe_failed = returncode != 0
        if profile_snapshot(profile) != before:
            raise ValueError("Public probe changed fixture profile; not a pass")
    if probe_hosted:
        returncode, stdout = run_command([str(executable), "--hosted-probe"], env, directory / "hosted-probe.log", 120)
        payload["hosted_public_probe"] = validate_hosted_probe_result(one_json(stdout), returncode)
        probe_failed = probe_failed or returncode != 0
        if profile_snapshot(profile) != before:
            raise ValueError("Hosted probe changed fixture profile; not a pass")
    (directory / "notes-windows.json").write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    return payload, 2 if probe_failed else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, help="NEW absolute local directory outside the checkout")
    parser.add_argument("--probe-branch", help="EXPLICIT read-only public discovery/health/status probe of this repo branch")
    parser.add_argument("--probe-hosted", action="store_true", help="EXPLICIT GET-only pinned hosted health/status probe; no enrollment or note POST")
    args = parser.parse_args(argv)
    try:
        result, code = run_review(args.output, args.probe_branch, args.probe_hosted)
    except (OSError, ValueError, importlib.metadata.PackageNotFoundError) as exc:
        print(f"Notes native transport: {type(exc).__name__}: {exc}", file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2))
    if os.environ.get("GITHUB_ACTIONS") == "true" and "hosted_public_probe" in result:
        print(hosted_notice(result["hosted_public_probe"]))
    return code


if __name__ == "__main__":
    raise SystemExit(main())
