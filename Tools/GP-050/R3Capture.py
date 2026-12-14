"""R3 passive passage capture. Reads existing bridge/log files only.
No launch, input, ACL, save, WAL, or process operation; never emits runtime PASS.
Use the CP37 observer from the pinned CP12 folder.
"""
import argparse
import datetime as dt
import hashlib
import importlib
import json
import os
import re
from pathlib import Path
import sys
import threading
import time

ROLES = ("host", "client")
SOURCE = "37562a5d2be832c6cfdcde8cc1e2f34f8d70b19f"
BUILD = "aefdd0ec06152143caba1552717b454631aeacc81fbb10746276e9fddcf12266"
PINS = {
    "R3NativeEvidence.py": "f86f6088b71285027fc5d3eaf9d3c0f354c884091c9b3e61f89a7c31055a676c",
    "R3MixedWalOracle.py": "b0f4f1bfd8d6d12d2badb65caebd58f4a24b7bc4c2f7337352ee85db986af8d5",
}
UTC = dt.timezone.utc

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def dump(path, value):
    with path.open("x", encoding="utf-8") as f:
        json.dump(value, f, indent=2, allow_nan=False)
        f.write("\n")

def fresh(state, now, stamp):
    age = (now - stamp(state["utc"])).total_seconds()
    return -0.5 <= age <= 2

def shared_open(path):
    # Read-only sharing permits the native atomic state publisher to replace
    # its file while the observer is sampling. No write or privilege change.
    if sys.platform != "win32":
        return path.open("rb")
    import ctypes as c
    from ctypes import wintypes as w
    import msvcrt
    import os
    k = c.WinDLL("kernel32", use_last_error=True)
    k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID,
                              w.DWORD, w.DWORD, w.HANDLE]
    k.CreateFileW.restype = w.HANDLE
    k.CloseHandle.argtypes = [w.HANDLE]
    k.CloseHandle.restype = w.BOOL
    handle = k.CreateFileW(str(path), 0x80000000, 7, None, 3, 0, None)
    if handle == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    try:
        fd = msvcrt.open_osfhandle(handle, os.O_RDONLY | os.O_BINARY)
    except BaseException:
        k.CloseHandle(handle)
        raise
    return os.fdopen(fd, "rb")

def shared_bytes(path):
    with shared_open(path) as f:
        return f.read()

def read_state(path):
    try:
        return json.loads(shared_bytes(path))
    except (FileNotFoundError, json.JSONDecodeError):
        return None

def observer(path):
    path = path.resolve(strict=True)
    for name, pin in PINS.items():
        require(sha(path / name) == pin, "observer pin mismatch: " + name)
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(path))
    return importlib.import_module("R3NativeEvidence")

def markers(e, path, name, **scope):
    try:
        raw = shared_bytes(path)
        # Exclude an incomplete final log line while UE is still writing it.
        complete = raw[:raw.rfind(b"\n") + 1]
        return e.marked(complete.decode("utf-8-sig", errors="replace"), name, **scope)
    except FileNotFoundError:
        return []

class MarkerCursor:
    """Incremental, read-only log marker observation using the original CP37 parser.

    Do not repeatedly rescan tens of megabytes on the same thread that samples
    native bridge states. Preserve complete raw lines, marker multiplicity and
    original UTC; fail on observed file replacement/truncation/tail rewriting.
    The final CP37 audit still consumes the complete native evidence.
    """
    def __init__(self, path, evidence, queries):
        self.path = path
        self.evidence = evidence
        self.queries = dict(queries)
        self.rows = {name: [] for name in self.queries}
        self.offset = 0
        self.anchor = b""
        self.tail = b""
        self.identity = None

    def poll(self):
        try:
            stream = shared_open(self.path)
        except FileNotFoundError:
            require(self.identity is None, "native marker log disappeared")
            return self.rows
        with stream:
            st = os.fstat(stream.fileno())
            identity = (st.st_dev, st.st_ino)
            if self.identity is None:
                self.identity = identity
            require(identity == self.identity and st.st_size >= self.offset,
                    "native marker log replaced or truncated")
            if self.anchor:
                stream.seek(self.offset - len(self.anchor))
                require(stream.read(len(self.anchor)) == self.anchor,
                        "native marker log tail rewritten")
            stream.seek(self.offset)
            remaining = st.st_size - self.offset
            while remaining:
                raw = stream.read(min(remaining, 256 * 1024))
                require(bool(raw), "native marker log shortened during read")
                remaining -= len(raw)
                self.offset += len(raw)
                self.anchor = (self.anchor + raw)[-128:]
                buf = self.tail + raw
                end = buf.rfind(b"\n") + 1
                self.tail = buf[end:]
                require(len(self.tail) <= 2 * 1024 * 1024,
                        "native marker log contains unbounded incomplete line")
                if not end:
                    continue
                complete = buf[:end]
                names = [name for name in self.queries
                         if (name + " ").encode("ascii") in complete]
                if not names:
                    continue
                log = complete.decode("utf-8-sig", errors="replace")
                for name in names:
                    self.rows[name].extend(
                        self.evidence.marked(log, name, **self.queries[name]))
        return self.rows

class MarkerPoller:
    """Keep passive marker I/O off the bridge-state sampling thread.

    Only completed marker scans are published. Failure propagates to capture;
    the worker is bounded to the lifetime of this observer, never an action
    on a native game or authority. CP37 marker parsing is unchanged.
    """
    def __init__(self, host, client):
        self.cursors = {"host": host, "client": client}
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.error = None
        self.max_poll_ms = 0.
        self.result = {r: {k: list(v) for k, v in c.rows.items()}
                       for r, c in self.cursors.items()}
        self.thread = threading.Thread(target=self._run, daemon=True)

    def start(self):
        self.thread.start()

    def _run(self):
        try:
            while not self.stop.is_set():
                start = time.perf_counter()
                result = {r: {k: list(v) for k, v in c.poll().items()}
                          for r, c in self.cursors.items()}
                elapsed = (time.perf_counter() - start) * 1000.
                with self.lock:
                    self.result = result
                    self.max_poll_ms = max(self.max_poll_ms, elapsed)
                self.stop.wait(.2)
        except Exception as error:
            with self.lock:
                self.error = error
            self.stop.set()

    def snapshot(self):
        with self.lock:
            if self.error is not None:
                raise RuntimeError("passive native marker observer failed") from self.error
            return {r: {k: list(v) for k, v in rows.items()}
                    for r, rows in self.result.items()}

    def close(self):
        self.stop.set()
        if self.thread.ident is not None:
            self.thread.join(5.)
            require(not self.thread.is_alive(), "passive marker observer failed to close")
        with self.lock:
            if self.error is not None:
                raise RuntimeError("passive native marker observer failed") from self.error


def retain_witnesses(rows, section, aperture):
    """Bound memory, not operator time. Preserve real proof witnesses and
    newest raw states; never interpolate, alter, or invent an observation."""
    if len(rows) < 1024:
        return rows
    lo, hi = aperture["apertureCm"]
    safe_lo, safe_hi = aperture["safeCenterCm"]
    keep = {0, 1, *range(len(rows)-256, len(rows))}
    above = set()
    crossed = set()
    for i, s in enumerate(rows):
        v = s["state"]
        x, z = v["position_cm"]["x"], v["position_cm"]["z"]
        if "local" not in above and v["grounded"] and abs(v["capsule_half_height_cm"]-86)<.1 and z>115:
            above.add("local")
            keep.add(i)
        elif "local" in above and "local" not in crossed and abs(v["capsule_half_height_cm"]-86)<.1 and -260<z<20 and v["velocity_cm_s"]["z"]<0:
            q = section(x,z,lo,hi)
            if (q and q["clearanceCm"]>=1) or (z+86<=20 and safe_lo<=x<=safe_hi):
                crossed.add("local")
                keep.add(i)
        for root in v["dynamic2d"]["actual_roots"]:
            k = root["player_id"]
            if k not in above and root["z"]>115:
                above.add(k)
                keep.add(i)
            elif k in above and k not in crossed and root["vz"]<0:
                q = section(root["x"],root["z"],lo,hi)
                if q and q["clearanceCm"]>=1:
                    crossed.add(k)
                    keep.add(i)
    return [rows[i] for i in sorted(keep)]

def passage_cutoff(marker_snapshot, after, now):
    """Passage-only cutoff from both actual native completion markers.
    No tool mutation is accepted in this scope. Never grants full R3 PASS.
    """
    accept=marker_snapshot["host"]["GP050_D1_ACCEPT"]
    require(not accept,"unexpected tool acceptance in passage-only trial")
    rows={r:marker_snapshot[r]["GP050_R3_AUTO_PASSAGE"] for r in ROLES}
    require(all(len(v)<=1 for v in rows.values()),"duplicate native passage completion")
    if after is None or any(len(v)!=1 for v in rows.values()):
        return None
    stamps=[v[0][0] for v in rows.values()]
    require(all(t>after for t in stamps),"passage completion predates live grant")
    require(all(t<=now for t in stamps),"future native passage completion")
    # Keep observing real fresh states after both drivers have stopped so
    # the existing strict local/authority landing proof can compare them.
    return now if (now-max(stamps)).total_seconds()>=3 else None

def capture(args):
    require(re.fullmatch(r"[0-9a-f]{40}", args.source) and re.fullmatch(r"[0-9a-f]{64}", args.build), "invalid external build/source pin")
    e = observer(args.observer)
    dirs = dict(host=args.host, client=args.client)
    require(dirs["host"].resolve() != dirs["client"].resolve(), "same role directory")
    for p in dirs.values():
        require(p.is_absolute(), "absolute role directory required")
    require(args.out.is_absolute(), "absolute evidence directory required")
    require(all(args.out.resolve() not in (p.resolve(), *p.resolve().parents)
                and p.resolve() not in args.out.resolve().parents
                for p in dirs.values()), "output must be separate from game role paths")
    args.out.mkdir(parents=False, exist_ok=False)
    deadline = time.monotonic() + args.seconds if args.seconds else None
    ready = expected = binding = session = world = after = before = None
    samples = {r: [] for r in ROLES}
    last = {r: None for r in ROLES}
    pending = {}
    cutoff = dt.datetime.max.replace(tzinfo=UTC)
    section_module = e.proof_helper("I1-capsule-section-proof.py")
    proof, section = section_module["proof"], section_module["section"]
    identity = e.proof_helper("I1-native-identity.py")["bind"]
    aperture = {"apertureCm": [-60, 20], "safeCenterCm": [-29, -11]}
    logs = {r: dirs[r] / "UE.log" for r in ROLES}
    passage_only = bool(getattr(args,"passage_only",False))
    host_markers = MarkerCursor(logs["host"], e, {
        "GP050_R3_PAIR_ACTIVE": {"epoch": 2, "tx": 4},
        "GP050_D1_ACCEPT": {},
        **({"GP050_R3_AUTO_PASSAGE":{"complete":1,"tx":4}} if passage_only else {}),
    })
    client_markers = MarkerCursor(logs["client"], e, {
        "GP050_R3_AP_ACTIVE": {"epoch": 2, "tx": 4},
        **({"GP050_R3_AUTO_PASSAGE":{"complete":1,"tx":4}} if passage_only else {}),
    })
    poller = MarkerPoller(host_markers, client_markers)
    reason = "timeout"
    try:
        poller.start()
        while deadline is None or time.monotonic() < deadline:
            marker_snapshot = poller.snapshot()
            h = marker_snapshot["host"]["GP050_R3_PAIR_ACTIVE"]
            c = marker_snapshot["client"]["GP050_R3_AP_ACTIVE"]
            acc = marker_snapshot["host"]["GP050_D1_ACCEPT"]
            require(len(h) <= 1 and len(c) <= 1 and len(acc) <= 1, "duplicate native marker")
            if acc and not passage_only:
                before = acc[0][0]
                reason = "first native tool acceptance"
                break
            if h and c:
                require(h[0][0] <= c[0][0], "grant chronology")
                after = c[0][0]
            if passage_only:
                candidate_cutoff=passage_cutoff(marker_snapshot,after,dt.datetime.now(UTC))
                if candidate_cutoff is not None and ready is not None and all(samples.values()):
                    before=candidate_cutoff
                    reason="both native passage completions"
                    break
            if after is None:
                time.sleep(.025)
                continue
            now = dt.datetime.now(UTC)
            for role in ROLES:
                s = read_state(dirs[role] / "bridge" / "state.json")
                if s is not None and fresh(s, now, e.stamp):
                    require(s["run_id"] == args.run and s["role"] == role
                            and s["commit"] == args.source and s["build_id"] == args.build,
                            "unexpected run/source/build/role")
                    if e.stamp(s["utc"]) > after:
                        pending[role] = s
            if len(pending) != 2:
                time.sleep(.025)
                continue
            if ready is None:
                if not all(fresh(s, now, e.stamp) for s in pending.values()):
                    continue
                try:
                    candidate = dict(pending)
                    se = candidate["host"]["state"]["session_id"]
                    wo = candidate["host"]["state"]["world_id"]
                    roles = {r: {"pid": candidate[r]["pid"]} for r in ROLES}
                    ex = e.scope(candidate, roles, args.run, args.source, args.build, se, wo)
                    bi = identity({r: e.compact(candidate[r], r) for r in ROLES},
                                  candidate["host"], candidate["client"])
                    for r in ROLES:
                        e.checked_state(candidate[r], r, ex, bi, se, wo, after, cutoff)
                except (KeyError, ValueError, RuntimeError, AssertionError, e.InvalidEvidence):
                    time.sleep(.025)
                    continue
                ready, expected, binding, session, world = candidate, ex, bi, se, wo
                for r in ROLES:
                    dump(args.out / (r + "-ready.json"), {"state": ready[r]})
                print("READY: both actual native grants and identities observed; begin passages", flush=True)
            for r in ROLES:
                s = pending[r]
                if not fresh(s, now, e.stamp) or (last[r] and s["seq"] == last[r][0]):
                    continue
                when, _ = e.checked_state(s, r, expected, binding, session, world, after, cutoff)
                require(not last[r] or (s["seq"] > last[r][0] and when > last[r][1]), "nonmonotonic state")
                samples[r].append(s)
                samples[r] = retain_witnesses(samples[r], section, aperture)
                last[r] = (s["seq"], when)
            time.sleep(.025)
    finally:
        try:
            poller.close()
        finally:
            for r in ROLES:
                with (args.out / (r + "-passage-states.jsonl")).open("x", encoding="utf-8") as f:
                    for s in samples[r]:
                        if before is None or e.stamp(s["utc"]) < before:
                            f.write(json.dumps(s, separators=(",", ":"), allow_nan=False) + "\n")
    require(ready is not None and before is not None, "no complete live capture: " + reason)
    streams = {r: e.trace((args.out / (r + "-passage-states.jsonl")).read_bytes(),
                         r, expected, binding, session, world, after, before) for r in ROLES}
    passages = {r: e.crossing(streams[r], streams["host"], r, binding, aperture, proof)
                for r in ROLES}
    hashes = {p.name: sha(p) for p in args.out.iterdir() if p.suffix in (".json", ".jsonl")}
    dump(args.out / "passage-capture.json", dict(status="PASSAGE_CAPTURE_ONLY",
         run=args.run, commit=args.source, build=args.build, nativeBindings=binding,
         r3EvidenceSHA256=hashes, passages=passages,
         **({"nativePassageCutoffUTC":before.isoformat(),"scope":"NATIVE_PASSAGE_ONLY"}
            if passage_only else {"firstToolAcceptUTC":before.isoformat()}),
         note="No Tx5, exit, WAL or runtime verdict. CP37 final audit remains required."))
    print("PASSAGE_CAPTURE_ONLY; Tx5 and terminal evidence NOT verified", flush=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host", type=Path, required=True, help="existing host role/attempt directory")
    p.add_argument("--client", type=Path, required=True, help="existing client role/attempt directory")
    p.add_argument("--observer", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True, help="new separate evidence directory")
    p.add_argument("--run", required=True)
    p.add_argument("--source", default=SOURCE)
    p.add_argument("--build", default=BUILD)
    p.add_argument("--seconds", type=int, default=500, choices=range(0,501), metavar="0..500", help="0 waits for actual tool acceptance without a time limit")
    p.add_argument("--passage-only",action="store_true",help="observe both native Tx4 passage completions; no tool mutation or full R3 verdict")
    args=p.parse_args()
    if args.passage_only and args.seconds==0:
        p.error("--passage-only requires a bounded observation")
    capture(args)
