# GP030-DEC024-C — NativeResolverWitness / final checkpoint
2026-12-03 | FINAL_DELIVERY / DELIVERED_DATA_ONLY_SCOPED. Recommendation for independent acceptance of data-only checker, not a native resolver result. Decision 45b9e26de85492b4ad37dbed4701a381023193ea; base 1bedcebc5d49f4de718ce94908c8a4d5dba24265; early checkpoint 623ae1401cefb17e7aa7b853c5f9d92208e5095e; tested 483fb02058615dbc5adfadbe3d9356761f49b1bf. D10 sole integration owner. No native admission or new task to D10.
## Exact inputs and preserved scope
- DEC-023 474183920253c571d961d7e4aba1db6651a44fe5, accepted C report blob 1aa6693f4efc998061308ae04798c8b6f9f435dd; CP114 delivery a561f7686ade60a55fd52deddb908f9d8222eecb, tested source 3136c283ac63b0ed12db99a541fb6e2b769f8c8c, manifest 9d8a69e097227303eff87fb601989c2820a80af9. Generated ClientDomain 3a6c05a9ec03635343364645560b7de80fb79770; ReplicaDomain fa80aa5c03f547bf63a8515b8feeef4f488ffd2b; ReplicaUE f7ec46a323c5cd603e8944723694d632779d2d45. Accepted Query.h 941770ae0bf7aec5f451c94a5d976351bf3e4fd7 unchanged. These are source identity pins from accepted CP114 evidence, NOT a new generated native binary. No existing witness checker on C base. All 391 prior blobs identical to base; DEC-020 support loss + geometry/NP, DEC-021 CP112, DEC-022 generated CP114 and DEC-023 independent attached consumer 4/4 acceptance unchanged. No old suite run, no re-generation/build.
- Only new paths: Tools/GP-030/NativeResolverWitness/review.py blob 1b2ec7a5bb5e0e8ed62ffbc6ee975a2bb9de0d9d; test_review.py blob 32b55711776c8b7b0f13f9893b2ef4fa96dfe2aa; .github/workflows/gp-030-c-native-resolver-witness.yml blob 1ea4d2a0b646e450bd53978d6aea7c6796c6f579; this report (initial checkpoint then final evidence). No shared source/resolver/UE/C++ changes.
## Data-only schema and dispositions
Python 3.12 stdlib; run `python Tools/GP-030/NativeResolverWitness/review.py evidence.json`; strict JSON schema NativeResolverWitness/v1 in review.py. CLI accepts bounded 1 MiB JSON, rejects duplicate field names and nonstandard constants, performs no external artifact access. No persistent service, wire schema, native instrumentation, resolver or state/identity authority. Source IDs, root/lease/session/module load tokens are opaque evidence correlation labels, not pointers, native handles to dereference or new network identity. The synthetic pair() in test_review.py is an illustrative schema example only; do not rename synthetic data as real proof.
- Required top-level candidate and per-observation module: exact CP114 source/manifest/three generated header pins and unchanged Query, fixed attached tx1 profile, actual build ID, engine build, module and binary SHA256, claimed successful UHT/UBT and loaded module identity, source references. Native build/DLL identity is not yet available. Different candidate must be reviewed separately, never silently substituted.
- before/after: identical loaded module, client role/local world/session/player/generation/field+domain epoch, exact committed tx/root/lease/job/geometry revision/activation tick/origin/digest, full FeatureKey including 9 halo stamps and full Run including ghost endpoints and direction. Authority receipt world/epoch/recipient/pawn and lease geometry fields match; authenticated source required. Thread and clock references required; same local forward stream and producer, sequence strictly increases, comparable domain frame nondecreasing (same frame with ordered calls is allowed), no resim/rollback, no authority/latest regression. Identity or descriptor change rejects; no inference from canonical-equal foreign lease.
- Before: actual current healthy NP-required lease, presentation or NP pending, Interactive false and explicit null Support. Latest may be explicitly absent (tx/frame0, null receipt); preparation/cutover receipt alone is not latest native NP. After: exact same lease, presentation ready with matching transfer/presented serial, native NP ready and exact authenticated receipt/frame/tx matches LatestTx; Interactive true, returned local key nonzero and domain epoch agrees. Changed state cannot reuse the same source event/locator; no synthetic presentation/NP can be labelled a valid native observation. The minimal chosen schema requires after aligned receipt == observed latest receipt and comparable authority/domain frames; if a real trace does not expose those exact fields or only a less constrained rolling-latest case, mark missing observations UNKNOWN / INCOMPLETE, not acceptance. It is not a general model of every native scheduling path.
- Separate current local binding witness: same local identity/lease/feature/full Run/authority receipt/current seed token, same post-call sequence and domain frame, separately attributed producer and event locator, unique matching full shape, one-sided, friction marker "0.7", current binding valid and exact returned key/epoch. This is a supplied observation of matching shape/binding, NOT a geometric/physics resolver reimplementation. Producer labels and artifact hashes/locators are claims, not cryptographic or independent proof; reviewer must check artifact contents, source provenance and actual independence. No host key shortcut or lookup by guessed coordinate.
- Sources: at most 64 named entries, explicit kind, origin (SYNTHETIC/NATIVE_TRACE/PORTABLE_MOCK), SHA256 of evidence artifact, producer and locator. All required references resolve and origins match record mode. NATIVE_CLAIM means claimed real source, not authenticated. No real trace is supplied by this assignment. Unknown/missing mandatory field or unresolved source -> INCOMPLETE. Explicit contradictions, malformed field, mock substitution or missing expected Support after coherent alignment -> INVALID. Structural incompleteness prevents semantic correlation (structural invalid takes precedence; complete records with unresolved references still receive semantic checks). Complete internally consistent pair -> REVIEW_REQUIRED, native_pass=false, source_authentication=NOT_PERFORMED, native_acceptance=NOT_DETERMINED, even if a fabricated input claims NATIVE_CLAIM. CLI exit0 only indicates reviewable structure, not acceptance. Never emit native PASS, admission, or issue authority receipt.
## Source-backed mapping / missing real observations
Raw code and literal CP114 patch inputs read from exact CP114 tested commit. CP114 generated hashes above are pinned from accepted manifest; no regeneration or native compilation in this lane. Existing code paths identify where future observations must be sourced, NOT proof they are traced. All actual native witness observations below are **UNKNOWN/NOT_RUN**; no native log/trace or build was acquired. Missing fields are not derived from prior portable CI.
| Required observation | Existing source boundary | Availability |
|---|---|---|
| Actual admitted build and loaded module | CP114 generated header/source manifest; actual UHT/UBT and module load proof must separately bind built binary SHA256 | UNKNOWN; no built candidate or load proof inspected |
| Role, local world/session, game thread, forward call order | J3ReplicaUE.h raw 69ac76989b2004ba9ceaa7514469b292c2b13a7e constructor requires NM_Client/game thread; CP112 literal patch dc546a7edb96b3479c15b8e941705f93fa26c67a reused by CP114 prepare.py ec25028659788c3b6031d7f6ebabc9a59f08bf4f adds FReplica::Support IsInGameThread + Interactive + exact Bound; same stream/phase/sequence must be independently observed | UNKNOWN; guards are not executed-call traces; no complete call stream asserted |
| Local exact lease and full FeatureKey/Run | J3ReplicaDomain32.h raw 85ec2e0dc1cbe60a0efa49f9aa8fdc6bb5e567cf committedRoot/committedBound, support checks current lease/root and field_->resolveFeature; J3ReplicaOwnerA.h e3449a183ad4411b7e37828051a929cd616fcafb delegates owner check; Integration/GP020GP030J1.h 085b842ca8afb7b21d02111c5122e3bcc13d0e59 declares FeatureKey + Content/Activation IDs; full descriptor from Run | UNKNOWN; opaque correlated tokens, halo/ghost fields and returned key not established by existing portable records |
| Authority receipt / LatestTx, real presentation and NP gate | J3ReplicaUE.h raw shows Latest/LatestTx/LatestFrame, PresentedSerial == Transfer.serial, PresentationReady and Interactive; raw markers J3_NP_RECEIPT_TX, J3_CUTOVER_PRESENTED, J3_CUTOVER_NP_ALIGNED provide possible partial sources (not proof of complete identity, actual wrapper invocation, or available traces). Cutover-preparation receipt is not native NP alignment. J3ReplicaDomain32.h alignAuthority/npAuthorized; J3CutoverReceipt32.h 74a49f121d1135d9d2a2a9eeb52f74be0d5e079f NPResumeBarrier | UNKNOWN; requires real authority/authentication, matching exact lease/display/NP/current latest and frame; no mock substitution |
| Actual unique current local native support | CP114 adapted GeometryClosure::exactSegment uses immutable features_/descriptors_/runs_ and full shape match; literal ClientDomain::support checks checkLocal, pending, exact lease, world_->binding and current local seed shape; independent native witness must link same current seed, shape count, key, epoch, call/frame | UNKNOWN; portable proof and guard code are not independent real native binding evidence |
Private post-admission corruption remains NOT_EXERCISED. No need to manufacture unavailable source fields; report UNKNOWN or unresolved source explicitly. Exact future source-backed mappings and trust/actual producer artifacts remain under separate admitted candidate review by D10/owners; no instrumentation proposed or implemented here.
## CI evidence
First new checker iteration 57e28e21b8a5beab0038d40c3dd4947106378a27 CI47171357744: 35/35 both OS. Independent inspection identified same-clock and changed-source event reuse edge; added five cases, no previous suite replay. Final tested 483fb02058615dbc5adfadbe3d9356761f49b1bf CI 47171674515: Windows 144486409680 and Ubuntu 144486410046; 40/40 PASS each (Python-only). Original logs verify exact checkout, review.py and test_review.py blob hashes, matching 40 unique named cases, explicit SYNTHETIC_ONLY / native PASS NOT_DETERMINED marker. No CPP or UE build or previous suite.
Case names (both OS):
- test_01_complete_pair_review_only — PASS
- test_02_presentation_ready_but_np_pending — PASS
- test_03_missing_build_identity — PASS
- test_04_missing_role — PASS
- test_05_wrong_epoch — PASS
- test_06_wrong_world — PASS
- test_07_mismatched_local_lease — PASS
- test_08_full_descriptor_ghost_changed — PASS
- test_09_ambiguous_shape — PASS
- test_10_missing_source — PASS
- test_11_nonforward_sequence — PASS
- test_12_resim_only — PASS
- test_13_wrong_latest_tx — PASS
- test_14_cutover_is_not_native_np — PASS
- test_15_wrong_presentation_serial — PASS
- test_16_wrong_native_binding_id — PASS
- test_17_wrong_native_key_epoch — PASS
- test_18_missing_binding_id — PASS
- test_19_missing_thread_provenance — PASS
- test_20_mock_cannot_substitute_native — PASS
- test_21_native_claim_still_review_required — PASS
- test_22_stale_binding_sequence — PASS
- test_23_no_independent_binding_witness — PASS
- test_24_wrong_candidate_hash — PASS
- test_25_wrong_loaded_binary — PASS
- test_26_no_support_before_required — PASS
- test_27_invalid_binding_claim — PASS
- test_28_no_attached_successor — PASS
- test_29_non_game_thread — PASS
- test_30_missing_provenance_origin — PASS
- test_31_untrusted_authority — PASS
- test_32_explicit_missing_resolved_support — PASS
- test_33_unknown_provenance_is_not_false — PASS
- test_34_stale_domain_frame — PASS
- test_35_opaque_pointer_not_a_lease — PASS
- test_36_different_clock_stream — PASS
- test_37_different_clock_producer — PASS
- test_38_changed_presentation_reuses_event — PASS
- test_39_np_aliases_same_event_locator — PASS
- test_40_same_frame_forward_order_is_possible — PASS
## Handoff / stop
Data-only checker and synthetic tests delivered, no native eligibility. Fixed attached R07 tx1 cannot authorize destruction; DEC-020 legacy support loss stays separate. Native UHT/UBT/build identity, actual game-thread Support sequence, real presentation/NP/LatestTx and independent local binding witness, AST action/profile/chooser/montage/IK/abort, multiplayer gameplay and destruction cancellation remain NOT_RUN/UNKNOWN. F2/F3 PARTIAL. No Tester, queue, UE, host, shared branch, D10 change or new task. FINAL_DELIVERY — requested data-only scope completed and verified; no further user decision.
