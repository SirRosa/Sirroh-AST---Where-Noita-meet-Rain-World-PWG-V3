"""Eight new data-only scenario groups; no journal files are accessed."""
from dataclasses import replace
import hashlib
import unittest

from review import (
    Head, Identity, Provenance, Recovered, RecoveryState, Trust, Verdict,
    Witness, ZERO, review,
)


def sha(label):
    return hashlib.sha256(label.encode("ascii")).hexdigest()


IDENTITY = Identity(17, sha("config-registry"), 1, 9)
RECOVERY = Provenance("recovery-verifier", "synthetic-chain-evidence")
INDEPENDENT = Provenance("independent-witness", "synthetic-ack-evidence")
ANCHOR = Head(0, 0, ZERO, sha("anchor"), (0, 0))
FIRST = Head(1, 1, sha("record1"), sha("root1"), (0, 0))
ACK = Head(2, 11, sha("record2"), sha("root2"), (8, 8))
NEWER = Head(3, 21, sha("record3"), sha("root3"), (16, 16))
WITNESS = Witness(IDENTITY, ACK, INDEPENDENT, Trust.CURRENT_TRUSTED)


def recovered(head=ACK, **changes):
    return replace(Recovered(RecoveryState.VERIFIED, IDENTITY, head, RECOVERY), **changes)


class HeadWitnessTests(unittest.TestCase):
    def assert_verdict(self, expected, state, witness=WITNESS):
        result = review(state, witness)
        self.assertIs(result.verdict, expected)
        return result

    def test_01_matching_complete_head(self):
        self.assert_verdict(Verdict.MATCH_ACKNOWLEDGED,
                            recovered(verified_prefix=(FIRST, ACK)))
        r = self.assert_verdict(Verdict.MATCH_ACKNOWLEDGED, recovered(tail=True))
        self.assertTrue(r.tail)  # prepared tail is not a committed head

    def test_02_whole_acknowledged_generation_missing(self):
        for head in (FIRST, ANCHOR):
            with self.subTest(tx=head.tx):
                self.assert_verdict(Verdict.ACKNOWLEDGED_HEAD_LOST, recovered(head))

    def test_03_same_tx_record_root_or_tick_fork(self):
        for name, value in (("record_hash", sha("other-record")),
                            ("root_hash", sha("other-root")), ("tick", 12)):
            with self.subTest(field=name):
                self.assert_verdict(Verdict.FORK, recovered(replace(ACK, **{name: value})))

    def test_04_cumulative_ledger_mismatch(self):
        for ledger in ((7, 8), (8, 7), (9, 8)):
            with self.subTest(ledger=ledger):
                self.assert_verdict(Verdict.FORK, recovered(replace(ACK, ledger=ledger)))

    def test_05_foreign_world_config_registry_or_epoch(self):
        for field, value in (("world", 18), ("config_registry_hash", sha("other-config")),
                             ("config_registry_hash", sha("other-registry")),
                             ("field_epoch", 2), ("domain_epoch", 10)):
            with self.subTest(field=field, value=value):
                self.assert_verdict(Verdict.FOREIGN_IDENTITY,
                                    recovered(identity=replace(IDENTITY, **{field: value})))

    def test_06_absent_untrusted_stale_conflicting_or_nonindependent(self):
        variants = (None, replace(WITNESS, trust=Trust.UNTRUSTED),
                    replace(WITNESS, trust=Trust.STALE),
                    replace(WITNESS, trust=Trust.CONFLICTING),
                    replace(WITNESS, provenance=Provenance("", "proof")),
                    replace(WITNESS, provenance=RECOVERY),
                    replace(WITNESS, head=ANCHOR))
        for witness in variants:
            with self.subTest(witness=witness):
                self.assert_verdict(Verdict.TRUST_UNAVAILABLE, recovered(), witness)

    def test_07_newer_verified_descendant_requires_reconciliation(self):
        chain = (FIRST, ACK, NEWER)
        for missing_manifest in (False, True):
            with self.subTest(needs_manifest=missing_manifest):
                r = self.assert_verdict(
                    Verdict.NEWER_RECONCILIATION_REQUIRED,
                    recovered(NEWER, verified_prefix=chain, needs_manifest=missing_manifest))
                self.assertEqual(r.needs_manifest, missing_manifest)
        self.assert_verdict(Verdict.ANCESTRY_UNAVAILABLE, recovered(NEWER))
        alternate = replace(ACK, record_hash=sha("fork-at-ack"))
        self.assert_verdict(Verdict.FORK,
                            recovered(NEWER, verified_prefix=(FIRST, alternate, NEWER)))

    def test_08_corrupt_incomplete_vs_repairable_manifest(self):
        self.assert_verdict(Verdict.RECOVERY_CORRUPT,
                            recovered(None, state=RecoveryState.CORRUPT))
        variants = (recovered(state=RecoveryState.INCOMPLETE), recovered(None),
                    recovered(provenance=None), recovered(verified_prefix=(ACK,)),
                    recovered(NEWER, verified_prefix=(FIRST, ACK, replace(NEWER, tick=20))),
                    recovered(replace(ACK, tx=9)),
                    recovered(replace(ACK, ledger=(-1, 8))),
                    recovered(tail=True, needs_manifest=True))
        for state in variants:
            with self.subTest(state=state):
                self.assert_verdict(Verdict.RECOVERY_INCOMPLETE, state)
        r = self.assert_verdict(Verdict.MANIFEST_REVIEW_REQUIRED,
                                recovered(needs_manifest=True))
        self.assertTrue(r.needs_manifest)


if __name__ == "__main__":
    unittest.main(verbosity=2)
