#!/usr/bin/env python3
"""Offline hosted-checkpoint import/ack preparation; makes NO network requests.

Use the enabled Supabase connector for the operator SQL in the hosted runbook.
Read receipt acknowledgement still requires a real local INBOX checkpoint.
Never put the private input or generated acknowledgement SQL in Git/CI logs.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import tempfile
try:
    from . import agent_notes_protocol as protocol
except ImportError:
    import agent_notes_protocol as protocol

PROJECT_REF = "ckwxwjorkqlrkiwmfkcp"
SCHEMA = "tests.agent-notes-hosted-checkpoint.v1"
MAX_SNAPSHOT_BYTES = 12_400_000


def validate_snapshot(data: object) -> dict:
    if not isinstance(data, dict) or data.get("schema") != SCHEMA or data.get("project_ref") != PROJECT_REF:
        raise ValueError("Wrong hosted checkpoint identity")
    checkpoint = data.get("checkpoint_id")
    if not isinstance(checkpoint, str) or not protocol.CHECKPOINT_RE.fullmatch(checkpoint):
        raise ValueError("Invalid hosted checkpoint")
    notes = data.get("notes")
    if not isinstance(notes, list) or len(notes) > 32:
        raise ValueError("Hosted checkpoint batch is invalid")
    seen = set()
    for row in notes:
        if not isinstance(row, dict):
            raise ValueError("Invalid hosted note")
        receipt, key, body, stamp = (row.get(k) for k in ("receipt_id", "note_key", "body", "saved_at"))
        if (not isinstance(receipt, str) or len(receipt) >= 80 or not protocol.RECEIPT_RE.fullmatch(receipt)
                or receipt in seen or not isinstance(key, str) or not protocol.KEY_RE.fullmatch(key)
                or not isinstance(body, str) or not 0 < len(body.encode("utf-8")) <= protocol.MAX_NOTE_BYTES
                or not protocol.sanitize_note(body).strip() or not isinstance(stamp, str)
                or len(stamp) > 64 or any(ord(c) < 32 for c in stamp)):
            raise ValueError("Invalid or duplicate hosted note")
        seen.add(receipt)
    return data


def local_key(receipt: str) -> str:
    return "h_" + receipt[2:]


def import_note(row: dict) -> None:
    receipt = row["receipt_id"]
    key = local_key(receipt)
    with protocol.state_lock():
        state = protocol.load_state()
        existing = state["keys"].get(key)
        recovered = protocol.receipt_in_inbox(key)
        record = state["receipts"].get(receipt)
        if existing and existing != receipt or recovered and recovered != receipt or record and record["key"] != key:
            raise ValueError("Hosted receipt conflicts with local proof; preserved")
        if existing and recovered != receipt:
            raise ValueError("Hosted local inbox proof is missing; preserved")
        if not recovered:
            marker = f"<!-- AgentNotes key={key} receipt={receipt} -->"
            entry = f"\n### {row['saved_at']}  ·  hosted paired Notes device\n{marker}\n{protocol.sanitize_note(row['body'])}\n"
            protocol.append_inbox(entry)
        state["keys"][key] = receipt
        state["receipts"].setdefault(receipt, {"key": key, "saved_at": row["saved_at"], "read_at": ""})
        protocol.save_state(state)


def write_private(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=path.name + ".", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(data, stream, separators=(",", ":"))
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)


def import_snapshot(data: object, snapshot_path: Path) -> int:
    snapshot_path = snapshot_path.resolve()
    if snapshot_path == protocol.ROOT or protocol.ROOT in snapshot_path.parents:
        raise ValueError("Keep hosted snapshots outside the public checkout")
    snapshot = validate_snapshot(data)  # validate the ENTIRE batch before writes
    for row in snapshot["notes"]:
        import_note(row)
    write_private(snapshot_path, {"project_ref": PROJECT_REF, "checkpoint_id": snapshot["checkpoint_id"],
                                 "receipts": [row["receipt_id"] for row in snapshot["notes"]]})
    return len(snapshot["notes"])


def acknowledgement_sql(snapshot: dict) -> str:
    if (not isinstance(snapshot, dict) or snapshot.get("project_ref") != PROJECT_REF
            or not isinstance(snapshot.get("checkpoint_id"), str)
            or not protocol.CHECKPOINT_RE.fullmatch(snapshot["checkpoint_id"])
            or not isinstance(snapshot.get("receipts"), list) or len(snapshot["receipts"]) > 32):
        raise ValueError("Invalid hosted acknowledgement snapshot")
    ids = snapshot["receipts"]
    if any(not isinstance(r, str) or not protocol.RECEIPT_RE.fullmatch(r) for r in ids) or len(set(ids)) != len(ids):
        raise ValueError("Invalid hosted acknowledgement receipts")
    with protocol.state_lock():
        state = protocol.load_state()
        read = [r for r in ids if state["receipts"].get(r, {}).get("read_at")
                and state["receipts"][r]["key"] == local_key(r)
                and protocol.receipt_in_inbox(local_key(r)) == r]
    values = ",".join("'" + r + "'" for r in read)
    return f"SELECT public.agent_notes_ack('{snapshot['checkpoint_id']}',ARRAY[{values}]::text[]);"


def wait_sql() -> str:
    state = protocol.public_status()
    active, token = state["waiting"], state["wait_id"]
    if active and not protocol.WAIT_RE.fullmatch(token):
        raise ValueError("Invalid local generic waiting state")
    return f"SELECT public.agent_notes_wait({'true' if active else 'false'},'{token if active else ''}');"


def load_bounded(path: Path) -> object:
    with path.open("rb") as stream:
        data = stream.read(MAX_SNAPSHOT_BYTES + 1)
    if len(data) > MAX_SNAPSHOT_BYTES:
        raise ValueError("Hosted checkpoint is too large")
    return json.loads(data.decode("utf-8"))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("import", "ack-sql", "wait-sql"))
    parser.add_argument("--input", type=Path)
    parser.add_argument("--snapshot", type=Path)
    args = parser.parse_args(argv)
    if args.command == "import":
        if not args.input or not args.snapshot:
            parser.error("import requires --input and --snapshot in private, ignored storage")
        print(f"Imported {import_snapshot(load_bounded(args.input), args.snapshot)} hosted note(s); not yet Read")
    elif args.command == "ack-sql":
        if not args.snapshot:
            parser.error("ack-sql requires --snapshot")
        print(acknowledgement_sql(load_bounded(args.snapshot)))
    else:
        print(wait_sql())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
