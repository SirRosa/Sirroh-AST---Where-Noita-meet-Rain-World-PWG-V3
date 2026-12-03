"""One portable experiment, actual receipts and fresh Journal::recover results.

Test controller establishes scoped trust from direct successful producer output
AND independent parsing/hash checks of all original committed bytes, before the
prefix copy exists. No production trust, signatures or anti-rollback service.
"""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "F5HeadWitness"))
from review import Head, Identity, Provenance, Recovered, RecoveryState, Trust, Verdict, Witness, review

ROOT = Path(__file__).resolve().parents[3]
PINS = {
    "Tools/GP-030/F5/Tests.cpp": "88cda46222fa26d1adb6c4d10ff5cd92e5b7dbdd",
    "Tools/GP-030/F5HeadWitness/review.py": "c8fa61498ee203d95dea08d6ef0422af920f3cbc",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Persistence/F5Journal.h": "cf72867b70d662b0dcb64ff34d4fd3af33da7bb8",
    "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/J3FieldWireA.h": "88173be8dbb111eedabe81ca1ebbb930755b5597",
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args], text=True).strip()


def save_new(path, data):
    # Exclusive creation; no existing data overwritten or removed.
    with path.open("xb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    assert path.read_bytes() == data


def json_bytes(value):
    return (json.dumps(value, sort_keys=True, indent=2) + "\n").encode()


def snapshot(path):
    assert all(f.is_file() and not f.is_symlink() for f in path.iterdir())
    return {f.name: f.read_bytes() for f in sorted(path.iterdir())}


def manifest(files):
    return {name: {"sha256": sha(data), "bytes": len(data)} for name, data in files.items()}


def u(data, offset, fmt):
    return struct.unpack_from("<" + fmt, data, offset)[0]


def check_receipt(receipt, files, tx, prior_root=None):
    """Independent byte-format check against pinned F5Journal/J3 writer."""
    assert receipt["kind"] == "receipt" and receipt["status"] == "Ok"
    assert receipt["tx"] == tx
    assert receipt["ledger"] == ([0, 0] if tx == 1 else [8, 8])
    record = files[f"{tx}.record"]
    assert len(record) >= 180 and sha(record[:-32]) == record[-32:].hex()
    assert sha(record) == receipt["record_hash"]
    assert (u(record, 0, "I"), u(record, 4, "H"), u(record, 6, "H")) == (0x35465750, 1, 1)
    assert record[8:40].hex() == receipt["config_registry_hash"]
    assert (u(record, 40, "Q"), u(record, 48, "Q")) == (receipt["field_epoch"], receipt["domain_epoch"])
    assert (u(record, 56, "Q"), u(record, 64, "Q"), u(record, 72, "Q")) == (tx-1, tx, receipt["tick"])
    assert record[112:144].hex() == receipt["root_hash"]
    if prior_root is not None:
        assert record[80:112].hex() == prior_root
    size = u(record, 144, "I")
    assert len(record) == 148 + size + 32
    payload = record[148:148+size]
    assert (u(payload, 0, "I"), u(payload, 4, "H"), u(payload, 6, "B")) == (0x33465750, 1, tx)
    assert (u(payload, 8, "Q"), u(payload, 16, "Q"), u(payload, 24, "Q")) == (
        receipt["world"], receipt["field_epoch"], receipt["domain_epoch"])
    for suffix, magic in (("commit", 0x35434d50), ("manifest", 0x35464d50)):
        marker = files[f"{tx}.{suffix}"]
        assert len(marker) == 126 and sha(marker[:-32]) == marker[-32:].hex()
        assert (u(marker, 0, "I"), u(marker, 4, "H"), u(marker, 6, "Q")) == (magic, 1, tx)
        assert marker[14:46].hex() == receipt["record_hash"]
        assert marker[46:78].hex() == receipt["root_hash"]
        assert [u(marker, 78, "Q"), u(marker, 86, "Q")] == receipt["ledger"]


def identity(row):
    return Identity(row["world"], row["config_registry_hash"], row["field_epoch"], row["domain_epoch"])


def head(row):
    return Head(row["tx"], row["tick"], row["record_hash"], row["root_hash"], tuple(row["ledger"]))


def run(exe, mode, directory, evidence):
    process = subprocess.run([str(exe), mode, str(directory)], capture_output=True, timeout=60, check=False)
    save_new(evidence, process.stdout)
    print(process.stdout.decode(), end="")
    if process.stderr:
        print(process.stderr.decode(), end="")
    assert process.returncode == 0, (mode, process.returncode)
    return [json.loads(line) for line in process.stdout.splitlines()]


def main():
    exe, workspace = (Path(arg).resolve() for arg in sys.argv[1:])
    for name, expected in PINS.items():
        assert git("hash-object", name) == expected, name
    # Fresh CI-only workspace; original and prefix are sibling directories.
    workspace.mkdir()
    original = workspace / "original-tx2"
    evidence = workspace / "independent-evidence"
    original.mkdir()
    evidence.mkdir()
    receipt_path = evidence / "producer.jsonl"
    rows = run(exe, "produce", original, receipt_path)
    assert len(rows) == 2
    first, ack = rows
    source = snapshot(original)
    expected_names = {f"{tx}.{ext}" for tx in (1, 2) for ext in ("record", "commit", "manifest")}
    assert source.keys() == expected_names
    check_receipt(first, source, 1)
    check_receipt(ack, source, 2, first["root_hash"])
    assert identity(first) == identity(ack) and head(first).valid() and head(ack).valid()
    # Persist independent scoped witness before making recovery copy; trust is
    # established by checks above, not by accepting an enum in an input file.
    capture = {
        "scope": "PORTABLE_CI_FIXTURE_ONLY",
        "source": "direct-producer-exit-zero+independent-marker-and-record-verification",
        "checkout": git("rev-parse", "HEAD"),
        "run_id": os.environ.get("GITHUB_RUN_ID", "LOCAL_UNATTESTED"),
        "producer_stdout_sha256": sha(receipt_path.read_bytes()),
        "pinned_sources": PINS,
        "original_files": manifest(source),
        "receipt_tx2": ack,
        "receipt_tx1": first,
    }
    witness_path = evidence / "witness.json"
    capture_bytes = json_bytes(capture)
    save_new(witness_path, capture_bytes)
    print("INDEPENDENT_WITNESS_SHA256", sha(capture_bytes))
    print("WITNESS", json.dumps(capture, sort_keys=True))
    prefix = workspace / "new-prefix-tx1"
    prefix.mkdir()
    prefix_source = {name: data for name, data in source.items() if name.startswith("1.")}
    assert len(prefix_source) == 3
    for name, data in prefix_source.items():
        save_new(prefix / name, data)
    assert snapshot(prefix) == prefix_source and snapshot(original) == source
    # Separate fresh read-only C++ processes. Original tx2 is the intact control.
    control, = run(exe, "recover", original, evidence / "recover-control.jsonl")
    older, = run(exe, "recover", prefix, evidence / "recover-prefix.jsonl")
    assert witness_path.read_bytes() == capture_bytes
    assert receipt_path.read_bytes() and sha(receipt_path.read_bytes()) == capture["producer_stdout_sha256"]
    assert snapshot(original) == source and snapshot(prefix) == prefix_source
    for actual, expected in ((control, ack), (older, first)):
        assert actual["kind"] == "recover" and actual["status"] == "Ok"
        assert identity(actual) == identity(expected) and head(actual) == head(expected)
        assert actual["tail"] is False and actual["needs_manifest"] is False
        assert actual["highest_request"] == actual["tx"] - 1
    # Use the accepted comparator unchanged, with the captured actual tuple.
    # This CURRENT_TRUSTED is valid solely within the controlled CI fixture:
    # independent snapshot of real stdout and checked committed bytes; no claim
    # about surviving hardware failure, authenticated production trust or ACK.
    observed = json.loads(witness_path.read_bytes())["receipt_tx2"]
    witness = Witness(identity(observed), head(observed),
                      Provenance("ci-independent-capture", sha(capture_bytes)), Trust.CURRENT_TRUSTED)
    def compare(row, filename):
        return review(Recovered(RecoveryState.VERIFIED, identity(row), head(row),
                                Provenance("fresh-journal-recover-process", sha((evidence / filename).read_bytes())),
                                row["tail"], row["needs_manifest"]), witness)
    match = compare(control, "recover-control.jsonl")
    lost = compare(older, "recover-prefix.jsonl")
    assert match.verdict is Verdict.MATCH_ACKNOWLEDGED
    assert lost.verdict is Verdict.ACKNOWLEDGED_HEAD_LOST
    result = {
        "scope": "PORTABLE_CI_FIXTURE_ONLY",
        "witness_sha256": sha(capture_bytes),
        "control": {"verdict": match.verdict.value, "actual_recovery": control},
        "prefix": {"verdict": lost.verdict.value, "actual_recovery": older},
        "original_before_after_identical": True,
        "prefix_before_after_identical": True,
        "prefix_files": manifest(prefix_source),
        "original_files": manifest(source),
        "production_trust": "NOT_ESTABLISHED",
        "native_restart": "NOT_RUN",
    }
    save_new(evidence / "result.json", json_bytes(result))
    print("RESULT", json.dumps(result, sort_keys=True))
    print("PASS 2/2 DEC025 portable actual-output comparisons")


if __name__ == "__main__":
    main()
