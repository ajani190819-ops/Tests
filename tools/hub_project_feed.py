#!/usr/bin/env python3
"""Validate/compile reviewed PUBLIC project metadata. Never reads chat or Drive.

python3 tools/hub_project_feed.py                         # generate transport
python3 tools/hub_project_feed.py --check                 # drift/schema only
python3 tools/hub_project_feed.py --checkpoint testing --last '...' --next '...'

Checkpoint updates require an explicit UTC publication time (--at) so a wrong
sandbox clock cannot silently publish future status. This tool never invokes
Git, changes RELEASED, posts a request or starts an Arena turn. Privacy review
is still required; lint cannot prove a summary contains no private information.
"""
from __future__ import annotations
import argparse
import datetime as dt
import json
from pathlib import Path
import re
import sys
import unicodedata

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "project-hub/data/project-feed.json"
TRANSPORT = ROOT / "project-hub/data/project-feed.tsv"
STAGES = {"planned": 0, "design": 10, "implementation": 35, "testing": 70,
          "verification": 85, "publishing": 95, "complete": 100}
TASK_STATES = {"active", "queued", "verification", "owner-good", "done", "paused", "parked", "deferred", "blocked"}
STABLE_IDS = {*(f"APP-{i:02}" for i in range(1, 6)), "OPS-01", "BT-01", "KBL-01",
              *(f"WX-{i:02}" for i in range(1, 4)), "HUD-01",
              *(f"ORCA-{i:02}" for i in range(1, 6)), "NAME-01", "PLAN-01", "PLAN-02"}
MAX_BYTES = 262144


def keys(value, required):
    if not isinstance(value, dict) or set(value) != set(required.split()):
        raise ValueError(f"Expected exactly these fields: {required}")


def text(value, cap=768):
    if not isinstance(value, str) or not value or len(value.encode("utf-8")) >= cap:
        raise ValueError(f"Text must occupy 1..{cap-1} UTF-8 bytes")
    if any(ord(c) < 32 or ord(c) == 127 or 0x80 <= ord(c) <= 0x9f or
           0x202a <= ord(c) <= 0x202e or 0x2066 <= ord(c) <= 0x2069 or
           unicodedata.category(c) == "Cs" for c in value):
        raise ValueError("Control, surrogate and direction-override characters are forbidden")
    if re.search(r"(?i)([a-z]:\\|/home/|/tmp/|gh[pousr]_|github_pat_|bearer\s|-----BEGIN .*PRIVATE|password\s*=|api[_-]?key\s*=)", value):
        raise ValueError("Possible private path/credential; publish a reviewed summary instead")
    return value


def ident(value):
    text(value, 64)
    if not re.fullmatch(r"[A-Za-z0-9._-]+", value) or value.startswith("local-"):
        raise ValueError("Invalid/reserved public ID")
    return value


def number(value, minimum, maximum):
    if type(value) is not int or not minimum <= value <= maximum:
        raise ValueError(f"Integer outside {minimum}..{maximum}")
    return value


def timestamp(value):
    text(value, 32)
    if not re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", value):
        raise ValueError("Use an explicit UTC timestamp: YYYY-MM-DDTHH:MM:SSZ")
    result = int(dt.datetime.strptime(value, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=dt.timezone.utc).timestamp())
    return number(result, 1577836800, 4102444800)


def sequence(value, maximum):
    if not isinstance(value, list) or not 1 <= len(value) <= maximum:
        raise ValueError(f"Expected 1..{maximum} entries")
    return value


def compile_feed(data):
    keys(data, "schema branch revision published request steps tasks releases")
    if type(data["schema"]) is not int or data["schema"] != 1:
        raise ValueError("Unsupported schema")
    branch = text(data["branch"], 64)
    if not re.fullmatch(r"[A-Za-z0-9._/-]+", branch) or ".." in branch or "//" in branch or branch.startswith("/") or branch.endswith("/"):
        raise ValueError("Invalid branch")
    revision = number(data["revision"], 1, 0xffffffff)
    published = timestamp(data["published"])
    rows = [["HUB-PROJECT", "1", branch, revision, published]]
    r = data["request"]
    keys(r, "id title stage state percent updated last next")
    ident(r["id"]); text(r["title"], 192)
    if r["stage"] not in STAGES or r["state"] not in {"active", "waiting", "blocked", "complete"}:
        raise ValueError("Unknown request checkpoint/state")
    if type(r["percent"]) is not int or r["percent"] != STAGES[r["stage"]] or (r["state"] == "complete") != (r["stage"] == "complete"):
        raise ValueError("Progress must describe the explicit checkpoint, not elapsed time")
    updated = timestamp(r["updated"])
    if updated > published:
        raise ValueError("Request update is newer than its snapshot")
    text(r["last"]); text(r["next"])
    rows.append(["REQUEST", r["id"], r["title"], r["stage"], r["state"], r["percent"], updated, r["last"], r["next"], "checkpoint"])
    for step in sequence(data["steps"], 12):
        keys(step, "label state"); text(step["label"], 192)
        if step["state"] not in {"queued", "active", "done", "blocked"}:
            raise ValueError("Unknown step state")
        rows.append(["STEP", step["label"], step["state"]])
    task_ids = set()
    for t in sequence(data["tasks"], 96):
        keys(t, "id category state stage percent order title last next")
        ident(t["id"])
        if t["id"] in task_ids or t["state"] not in TASK_STATES:
            raise ValueError("Duplicate task or unknown task state")
        task_ids.add(t["id"])
        text(t["category"], 64); text(t["stage"], 96); text(t["title"], 192); text(t["last"]); text(t["next"])
        number(t["percent"], -1, 100); number(t["order"], 0, 100000)
        if t["state"] == "done" and t["percent"] != 100:
            raise ValueError("Done task requires 100%; unknown effort uses -1, never an invented fraction")
        rows.append(["TASK", *(t[k] for k in ("id", "category", "state", "stage", "percent", "order", "title", "last", "next")), "published"])
    if not STABLE_IDS <= task_ids:
        raise ValueError("The 20 retained task IDs must not disappear")
    release_ids = set()
    for release in sequence(data["releases"], 64):
        keys(release, "id date version title state changes")
        ident(release["id"])
        if release["id"] in release_ids:
            raise ValueError("Duplicate release")
        release_ids.add(release["id"])
        if not re.fullmatch(r"\d{4}-\d\d-\d\d", release["date"]):
            raise ValueError("Release date must be YYYY-MM-DD")
        day = dt.date.fromisoformat(release["date"])
        if not 2020 <= day.year <= 2100:
            raise ValueError("Release date outside supported range")
        text(release["version"], 40); text(release["title"], 192)
        if release["state"] not in {"released", "planned", "source-only"}:
            raise ValueError("Unknown delivery state")
        rows.append(["RELEASE", release["id"], release["date"], release["version"], release["title"], release["state"], "curated"])
        for change in sequence(release["changes"], 384):
            keys(change, "app kind text"); text(change["app"], 64); text(change["text"])
            if change["kind"] not in {"added", "changed", "fixed"}:
                raise ValueError("Unknown change category")
            rows.append(["CHANGE", release["id"], change["app"], change["kind"], change["text"]])
    if sum(row[0] == "CHANGE" for row in rows) > 384:
        raise ValueError("Too many total changes")
    rows.append(["END", len(rows)])
    result = ("\n".join("\t".join(map(str, row)) for row in rows) + "\n").encode("utf-8")
    if len(result) > MAX_BYTES:
        raise ValueError("Feed exceeds transport limit")
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--checkpoint", choices=STAGES)
    parser.add_argument("--state", choices=("active", "waiting", "blocked", "complete"))
    parser.add_argument("--last")
    parser.add_argument("--next", dest="next_action")
    parser.add_argument("--request-id", help="New owner-message ID; requires --title")
    parser.add_argument("--title", help="Reviewed public title for the new message")
    parser.add_argument("--at", help="Explicit UTC publication timestamp")
    args = parser.parse_args(argv)
    if args.check and args.checkpoint:
        parser.error("--check cannot change a checkpoint")
    if not args.checkpoint and any((args.state, args.last, args.next_action, args.at, args.request_id, args.title)):
        parser.error("Checkpoint fields require --checkpoint")
    try:
        data = json.loads(SOURCE.read_text(encoding="utf-8"))
        compile_feed(data)  # never repair/overwrite an invalid authoring source
        if args.checkpoint:
            if not all((args.last, args.next_action, args.at)):
                raise ValueError("Checkpoint requires --last, --next and --at")
            if bool(args.request_id) != bool(args.title):
                raise ValueError("A new request requires both --request-id and --title")
            if args.request_id:
                ident(args.request_id); text(args.title, 192)
                if args.request_id == data["request"]["id"]:
                    raise ValueError("A new message must get a new request ID")
                data["request"].update(id=args.request_id, title=args.title)
            if timestamp(args.at) < timestamp(data["published"]):
                raise ValueError("Refusing a backdated checkpoint")
            state = args.state or ("complete" if args.checkpoint == "complete" else "active")
            data["request"].update(stage=args.checkpoint, state=state, percent=STAGES[args.checkpoint],
                                   updated=args.at, last=args.last, next=args.next_action)
            if len(data["steps"]) != 5:
                raise ValueError("Checkpoint helper expects the five documented work phases")
            index = {"planned": 0, "design": 0, "implementation": 1, "testing": 2, "verification": 3, "publishing": 4, "complete": 5}[args.checkpoint]
            for i, step in enumerate(data["steps"]):
                step["state"] = "done" if i < index else ("blocked" if state == "blocked" else "active") if i == index else "queued"
            data["revision"] += 1; data["published"] = args.at
        compiled = compile_feed(data)
        if args.check:
            if not TRANSPORT.exists() or TRANSPORT.read_bytes() != compiled:
                raise ValueError("Public feed transport drift; run tools/hub_project_feed.py")
            print("Public project feed: schema, 20 IDs and transport are consistent")
            return 0
        # Both outputs are generated from the same validated in-memory snapshot.
        # A crash between renames is caught by --check; Hub reads only the TSV.
        if args.checkpoint:
            temp = SOURCE.with_suffix(".json.tmp")
            temp.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            temp.replace(SOURCE)
        temp = TRANSPORT.with_suffix(".tsv.tmp")
        temp.write_bytes(compiled); temp.replace(TRANSPORT)
        print(f"Public project feed compiled ({len(compiled)} bytes); not committed or published")
        return 0
    except (OSError, ValueError, KeyError, TypeError, UnicodeError) as error:
        print(f"Project feed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
