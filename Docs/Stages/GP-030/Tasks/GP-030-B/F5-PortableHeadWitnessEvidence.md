# GP-030-B — DEC025-B portable acknowledged-head evidence
2026-12-03 | COMPLETE_OFFLINE_SCOPED / FINAL_DELIVERY | review by GP-030 pending.
Decision 56e4822ca52bd6227074bef098a0297b9daf7056; user activated only B practical step. Branch work/gp-030-b-f5, base 74372a72776e19c4c4ab189053843b74e19bf671. Early checkpoint/tested ae64f8c45ab016e16df18ac4909fb80071aee3f6. [CI 47176472004](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/47176472004) SUCCESS, job 144503589641 Ubuntu, actual build and comparison step success, log PASS 2/2 DEC025 portable actual-output comparisons. No rerun of previous 8 Python scenarios or old F5 subprocess matrix. No Windows claim for this new probe. No UE, native restart, production data, Tester, queue, D10 branch, native receipt permit, common changes or integration.

## Exact source and method
New paths only (tested blobs):
- Tools/GP-030/F5HeadWitnessPortable/Export.cpp 89424e3e014ac567d595bd870db236f81e0c747a
- Tools/GP-030/F5HeadWitnessPortable/run.py 5fa2d18192b7d83a2b5848717677aff6a262a06e
- .github/workflows/gp-030-f5-portable-head-witness.yml 5eecfaf32c801972184787ddf72a76b8d04caff7
Four dependency pins independently checked in CI via git hash-object: F5Journal.h cf72867b70d662b0dcb64ff34d4fd3af33da7bb8; F5/Tests.cpp 88cda46222fa26d1adb6c4d10ff5cd92e5b7dbdd; F5HeadWitness/review.py c8fa61498ee203d95dea08d6ef0422af920f3cbc; J3FieldWireA.h 88173be8dbb111eedabe81ca1ebbb930755b5597. None edited. Existing F5 DEC019 and comparator DEC025 acceptance preserved.
Fresh runner-private directory; actual fixture creates tx1 and tx2 via Journal::append, actual returned Receipt fields, tick/config from bound live root, independent counts and portable CAS. Exporter reuses accepted fixture by including Tests.cpp with renamed old main (never invoked); compiler emitted one warning for old renamed main falling off non-void function, not executed; new exporter main explicitly returns 0. No production code change. Python test controller independently parses actual record/commit/manifest bytes, verifies SHA256/seals, marker identity, exact ledger, world/epochs and tick, predecessor/successor root hashes and receipt equality. It saves producer stdout and witness with exclusive create, flush+fsync and readback before creating the prefix. Copies only exact pinned 1.record, 1.commit, 1.manifest to a new sibling directory using exclusive writes; does not delete or edit any existing file. Two fresh read-only C++ processes invoke Journal::recover independently on intact original and tx1 copy, with trusted fixture anchor, check conservation, export actual root/tx/tick/digest/ledger and flags. Independent controller verifies actual outputs against receipts and compares with unchanged DEC024 comparator. Both directories byte-identical before/after, original still six files, prefix exactly three. No artificial tuple, no synthetic recovery status; no newer/fork cases or other scenarios executed. This is a deliberately constructed older valid copy, not observed physical storage loss.

## Actual receipts and recover results (from CI stdout)
Shared exact identity: world 17, field epoch 1, domain epoch 9, config_registry_hash 6b246ccd91beb5bd658bd53e41fc98a9503f16f35c9eef1139e69a70dc8699e4.
Ledger order material IDs 7,42.

| Field | Receipt tx2 / intact recover | Receipt tx1 / prefix recover |
|---|---|---|
| Journal status | Ok / Ok | Ok / Ok |
| tx | 2 | 1 |
| tick | 11 | 1 |
| record SHA256 | 423de62f23cfbc93570951129746694732045be8f0098a6176c255843fe8f5da | 142dfb84645e72a1ad05a17806ac24cfd0e5d4731695db5c50366e20a37f58ee |
| root SHA256 | 9e75dbaa0696911705de62949a7160b153a9c2df553d0e7c5ac2e68495e5549f | b74f170b5790406dc9be46e5878a5d5ec00193f41d8330ce920a48c158366f2b |
| cumulative ledger | [8,8] | [0,0] |
| recover tail / needsManifest | false / false | false / false |
| recover highestRequest | 1 | 0 |
| verdict against independently captured tx2 | MATCH_ACKNOWLEDGED | ACKNOWLEDGED_HEAD_LOST |

Original and prefix file manifest from run:
| file | bytes | SHA256 |
|---|---:|---|
| 1.record | 394688 | 142dfb84645e72a1ad05a17806ac24cfd0e5d4731695db5c50366e20a37f58ee |
| 1.commit | 126 | 5f880c24d0934f937f516989e5a6cfd293a76944e977b4ad3a39f656dc64ccbd |
| 1.manifest | 126 | 2e47b9e2185f8c7cb1bba29aa394e23ccc069ceb447bc87b9f13cd4307291e2f |
| 2.record | 2479 | 423de62f23cfbc93570951129746694732045be8f0098a6176c255843fe8f5da |
| 2.commit | 126 | eb3e5247d7422dca9fcb6d5d2dcf7f8281aacc0cb7adbffa35ccdfc592ef9611 |
| 2.manifest | 126 | ddd296309990102f1c145ead18f71e8866a2b3c5204807243487a27fa35a5016 |

Independent producer stdout SHA256 d57ab21b0944ae8367531b0fca0842ec97a9b3a212e10e00a088b0abf867189d; captured witness JSON SHA256 e167b0660bfb693437dbb7e273722103451f015a7b7173ded926f77c501006e7. [Artifact 15759578315](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/47176472004/artifacts/15759578315), uploaded SUCCESS, size 7871 bytes, server-reported archive SHA256 dc5f5346722ba4a2f41deca1d87dcf29b715e81370425ca3a1f92fb73b9c0438, metadata expires 2027-03-03. Contains original-tx2/, new-prefix-tx1/, independent-evidence/producer.jsonl, witness.json, recover-control.jsonl, recover-prefix.jsonl, result.json. Job stdout and artifact metadata independently read; archive not independently downloaded/rehashed here. Actual tuple and all file digests pinned in this report even after artifact expiry.

## Trust boundary and remaining gate
CURRENT_TRUSTED in this run is explicitly scoped to the CI controller's actual separately captured receipt, successful producer process and independently verified record/marker bytes before copy, with readback unchanged after fresh recovery. It does not derive trust merely from a label or local recovered prefix; the witness is outside both journal directories and not copied from the recovered prefix. All reside in same disposable runner failure domain: no authenticated production witness service, durable monotonic external publication, anti-rollback/freshness or hardware failure proof. No native server ACK, restart/rejoin or admission. No real data lost/deleted. Existing C++ head export sufficient for these two comparisons; no per-tx prefix exporter needed for an older-head/equal-head comparison. Future integrated trust/receipt/CAS and native cold restart remain DEC025 gates, not this assignment. No automatic repair/rollback/admission. 
Reason FINAL_DELIVERY: actual portable outputs connected to accepted comparator, both requested verdicts confirmed, original and prefix unchanged, evidence pinned; no remaining missing export for the two scoped checks.
