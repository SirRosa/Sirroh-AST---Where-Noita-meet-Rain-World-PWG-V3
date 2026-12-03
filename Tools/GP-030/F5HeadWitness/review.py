"""DEC024-B: pure comparison of independently supplied evidence, not recovery.

Trust and chain verification are external prerequisites, not performed here.
Do not pass claims from an unverified file/client as verified evidence.
No disk, network, journal, signing, receipt, admission or CAS operations.
"""
from dataclasses import dataclass
from enum import Enum
import re

MAX_TX = 8  # pinned F5 fixture cap, not a production limit
MAX_U64 = (1 << 64) - 1
ZERO = "0" * 64


def uint(value, low=0, high=MAX_U64):
    return type(value) is int and low <= value <= high


def digest(value):
    return isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def token(value):
    return isinstance(value, str) and 0 < len(value) <= 256 and bool(value.strip())


@dataclass(frozen=True)
class Identity:
    world: int
    # Actual J3 identityHash combines exact config and registry, not two invented hashes.
    config_registry_hash: str
    field_epoch: int
    domain_epoch: int

    def valid(self):
        return (uint(self.world, 1) and digest(self.config_registry_hash)
                and uint(self.field_epoch, 1) and uint(self.domain_epoch, 1))


@dataclass(frozen=True)
class Head:
    tx: int
    tick: int
    record_hash: str
    root_hash: str
    ledger: tuple[int, int]  # material IDs 7, 42, in that exact order

    def valid(self):
        if not (uint(self.tx, 0, MAX_TX) and uint(self.tick)
                and digest(self.record_hash) and digest(self.root_hash)
                and type(self.ledger) is tuple and len(self.ledger) == 2
                and all(uint(n) for n in self.ledger)):
            return False
        if self.tx == 0:
            return self.tick == 0 and self.record_hash == ZERO and self.ledger == (0, 0)
        if self.tx == 1:
            return self.tick == 1 and self.ledger == (0, 0)
        return self.tick >= self.tx


@dataclass(frozen=True)
class Provenance:
    # IDs of the externally established source and evidence; not signatures.
    source: str
    evidence_ref: str

    def valid(self):
        return token(self.source) and token(self.evidence_ref)


class Trust(Enum):
    CURRENT_TRUSTED = "CURRENT_TRUSTED"
    UNTRUSTED = "UNTRUSTED"
    STALE = "STALE"
    CONFLICTING = "CONFLICTING"


@dataclass(frozen=True)
class Witness:
    identity: Identity
    head: Head
    provenance: Provenance
    trust: Trust  # supplied by independent trusted verifier, never derived from data


class RecoveryState(Enum):
    VERIFIED = "VERIFIED"
    CORRUPT = "CORRUPT"
    INCOMPLETE = "INCOMPLETE"


@dataclass(frozen=True)
class Recovered:
    state: RecoveryState
    identity: Identity | None
    head: Head | None
    provenance: Provenance | None
    tail: bool = False  # uncommitted attempt; committed head remains as reported
    needs_manifest: bool = False  # valid terminal commit, manifest missing
    # Optional complete committed prefix from the trusted recovery verifier.
    # Must contain tx 1..head.tx, not pending transactions. Existing C++ Recovery
    # exposes only the head: exporting this proof is a future contract.
    verified_prefix: tuple[Head, ...] | None = None


class Verdict(Enum):
    MATCH_ACKNOWLEDGED = "MATCH_ACKNOWLEDGED"
    ACKNOWLEDGED_HEAD_LOST = "ACKNOWLEDGED_HEAD_LOST"
    FORK = "FORK"
    FOREIGN_IDENTITY = "FOREIGN_IDENTITY"
    TRUST_UNAVAILABLE = "TRUST_UNAVAILABLE"
    NEWER_RECONCILIATION_REQUIRED = "NEWER_RECONCILIATION_REQUIRED"
    RECOVERY_CORRUPT = "RECOVERY_CORRUPT"
    RECOVERY_INCOMPLETE = "RECOVERY_INCOMPLETE"
    MANIFEST_REVIEW_REQUIRED = "MANIFEST_REVIEW_REQUIRED"
    ANCESTRY_UNAVAILABLE = "ANCESTRY_UNAVAILABLE"


@dataclass(frozen=True)
class Review:
    verdict: Verdict
    detail: str
    tail: bool = False
    needs_manifest: bool = False


def valid_prefix(prefix, head):
    """Check evidence shape/order only, never reverify the actual journal."""
    if type(prefix) is not tuple or len(prefix) != head.tx:
        return False
    previous = None
    for tx, entry in enumerate(prefix, 1):
        if not isinstance(entry, Head) or not entry.valid() or entry.tx != tx:
            return False
        if previous is not None:
            if entry.tick <= previous.tick or any(
                n < p for n, p in zip(entry.ledger, previous.ledger)
            ):
                return False
        previous = entry
    return head.tx == 0 or previous == head


def review(recovered: Recovered, witness: Witness | None) -> Review:
    """Compare evidence; even MATCH is not a receipt or admission permission."""
    def result(verdict, detail):
        return Review(verdict, detail, recovered.tail is True,
                      recovered.needs_manifest is True)

    if recovered.state is RecoveryState.CORRUPT:
        return result(Verdict.RECOVERY_CORRUPT, "journal verification failed")
    if recovered.state is not RecoveryState.VERIFIED:
        return result(Verdict.RECOVERY_INCOMPLETE, "verified recovery unavailable")
    h, identity, provenance = recovered.head, recovered.identity, recovered.provenance
    if not (isinstance(h, Head) and h.valid()
            and isinstance(identity, Identity) and identity.valid()
            and isinstance(provenance, Provenance) and provenance.valid()
            and type(recovered.tail) is bool and type(recovered.needs_manifest) is bool
            and not (recovered.tail and recovered.needs_manifest)
            and not (h.tx == 0 and recovered.needs_manifest)):
        return result(Verdict.RECOVERY_INCOMPLETE, "invalid or missing recovery evidence")
    prefix = recovered.verified_prefix
    if prefix is not None and not valid_prefix(prefix, h):
        return result(Verdict.RECOVERY_INCOMPLETE, "invalid committed prefix evidence")
    if not (isinstance(witness, Witness) and witness.trust is Trust.CURRENT_TRUSTED
            and isinstance(witness.identity, Identity) and witness.identity.valid()
            and isinstance(witness.head, Head) and witness.head.valid()
            and witness.head.tx > 0
            and isinstance(witness.provenance, Provenance) and witness.provenance.valid()
            and witness.provenance.source != provenance.source):
        return result(Verdict.TRUST_UNAVAILABLE,
                      "independent current acknowledged-head proof unavailable")
    if identity != witness.identity:
        return result(Verdict.FOREIGN_IDENTITY, "world/config/registry/epoch mismatch")
    w = witness.head
    if h.tx < w.tx:
        return result(Verdict.ACKNOWLEDGED_HEAD_LOST,
                      "verified recovered head is behind acknowledged head; cause unknown")
    if h.tx == w.tx:
        if h != w:
            return result(Verdict.FORK, "same tx with different tick/record/root/ledger")
        if recovered.needs_manifest:
            return result(Verdict.MANIFEST_REVIEW_REQUIRED,
                          "acknowledged content matches; terminal manifest missing")
        return result(Verdict.MATCH_ACKNOWLEDGED,
                      "exact acknowledged committed head matches; no admission implied")
    # Newer locally valid data need not descend from the acknowledged head.
    if prefix is None:
        return result(Verdict.ANCESTRY_UNAVAILABLE,
                      "newer head without verified acknowledged-prefix evidence")
    if prefix[w.tx - 1] != w:
        return result(Verdict.FORK, "newer chain differs at acknowledged transaction")
    return result(Verdict.NEWER_RECONCILIATION_REQUIRED,
                  "verified descendant beyond witness; acknowledgement unresolved")
