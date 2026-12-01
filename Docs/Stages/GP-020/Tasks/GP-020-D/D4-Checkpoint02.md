# GP-020-D4 — checkpoint 02

2026-12-01, local 02:17. Executor only; GP-022 conductor. No changes to main, GP-030, engine installation, or production saves. No physical input/focus takeover.

## Lifecycle — PASS_SCOPED on retained diagnostic candidate

Run: 20261201-GP020D4-Lifecycle01, runner commit 001a3d0724486bfcdfaddba9abd01bfd23fc83f9, source b3e80ac68de0292d347fa726b48b990c90a2bf0c, DLL SHA256 9bfcc5272b447ee996d0d924e0c8f1a754dee42cb5e2081ae3ad135dde6c120e, candidate84 manifest 27dedca7104fd13bc8278f3b7d8d963e625403e0c281f0e7ececdb56f2b8657c. Probe disabled; 3/3 isolated preprobes, 2206 bytes each. Background F9 succeeded, foreground unchanged. Host16544, original client17616, replacement client824.

- Active disconnect/retirement PASS: epoch1 revision15 sequence313, pawns 256/body14 and 257/body15; after exit0 epoch1 rev16 seq557 only host256/body14, props10..13 unchanged.
- Host continues PASS: epoch1 rev16 seq620.
- Late join same epoch/new identity/seed PASS: player258/body16, rev17, 79/79 coherent observations, final host seq5970/client5972.
- Latejoin targeted D movement PASS: 355.1598 cm; key release observed.
- Latejoin settled convergence PASS: 12/12 within 5 cm, final host error .005748 cm and client 0.
- Three UE processes exited0, failure null; no held input, readiness markers or role saves; protected84 and production save match. No independent visual acceptance, no contact-specific latejoin score, no CPU/wire conclusion. Minimum physical 1907703808 B, commit headroom 9683591168 B: telemetry only.

ReMCP disconnected during supervision; terminal session18508 unavailable. Child completed, but transaction automatic restoration did not execute. Verified processes gone and transaction.started present / restoration.json and Retained absent before explicitly running original protected build_restore.py restore (PID16688 exit0). Restored C66/save3/shared6/metadata705. Evidence in run directory: mp.stdout SHA256 cc7763e415b1fea78719e6ee9b8ac7613b44bf0ecdf5a57fa4afc5ce5f84b336; restoration.json 52986b4733f9cc7e277c349999ec6f6ce5ee3c742ffb31be55fc57aa5e6fe7b4; run.py c5351a4ec2402b737724e10c8ad16592a6f8484bf322812c7824077bcfafd758; preprobes.stdout 4c5724b39e5674451f16efe022a9e26c49bfa749215a6e79cdb7fdacc3828099.

## Reset diagnosis and opt-in candidate

Previous Reset02 remains FAIL. Observed valid same-pawn native initialization at (-890,0,115), then empty/zero Start at GenerateMove/Tick before solver. Installed UE5.8.1 CL56057345 source shows NP ConfigureInstance uses server-frame view index in local ring copy on nonnew reconfiguration (view frame5146, local475, capacity64 => slots26 vs27), a source-level defect; the exact runtime writer is not independently proven. Pending state during tick is output, not input. LocalInputService runs before the pending advance; Mover ProduceInput invokes public InputProducers. Supported Read/WritePendingSyncState allows a bounded repair before input consumption.

Backup branch backup/gp-020-d4-preinput-bootstrap at be5a2089d8bdb49b7c3952fc69ac16b0e1c46bd2. Candidate commit 430f83bcb037c96b8b2eff25913ea9e81fb5173e changes only PWGv3PlanarMode h/cpp (blobs 37a084ab212e7109cdf1759769d45d8dac8279f7, 7ce5918362928a2762db6b449077c5dc640c40c4). Explicit flag -PWGv3D4NPPreInputBootstrap. One-shot same-pawn native receipt, weak liaison/updated identity, captured local frame, exact epoch increments, inactive world, offset0, confirmed ahead, view==local, empty sync shape, receipt/cache/root pose guards. Writes captured native sync via public API, verifies readback; aux untouched (native initialization default empty). Input command unchanged; no global offset, root write or fabricated D32 seed. Existing downstream hold disabled only under experimental flag. No universal repair claim; inspect GP020D4_PREINPUT result=restored_native_input and rejection diagnostics, and confirm matching replacement UID, no legacy hold. Do not weaken guards without evidence.

## Build and next test

Build wrapper commit 691aebaeb669db201aa33b6a67d61e8834be5b04. Exact 11 pins validated, build PID3240 exit0, BUILD_EXIT0 RESOURCE_ABORT False, 81s session. Retained build 20261201-GP020D4-BootstrapBuild01. DLL f4731b95eeac59186dde84d47235e71cc062415022428c6912fd963536b2ed73; manifest d1883e7f51042d7d58f3d07f3638c9dd1d0f18e74591c0a84a29d5600a66ef20. Restoration verified C66/save3/shared6/metadata705, restoration.json 6ed7e6857abf609e1de4fc25c611835aad6f0b515de49745e5def250a1490323. Independent live DLL SHA b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690, no UnrealEditor/UnrealBuildTool active at 02:17:39. UE/BUILD released.

Pinned runner Tools/GP-020/D/Runtime/D4-BootstrapResetProbe.py commit fa567317ff48d149cc51c76c7ba4b871af60c384, blob 402f2ec4c33865de74261acd5c4562ee5693fd53, transferred locally. Dry-run with py -3.10, Pillow12.3.0, exit0; generated supervisor SHA e05c6604fd487b18c018011882d3f4b6cee7ce385df5ecd8557692dcb787077d. Runtime NOT_RUN to respect checkpoint limit. Next after admission: py -3.10 -B -u D4-BootstrapResetProbe.py --root [GP-020 evidence parent] --reset-probe --execute. Fresh default run 20261201-GP020D4-BootstrapReset01. Two isolated preprobes, both ready, post-reset new epoch/membership/seed gate; review exact preinput diagnostic and solver logs separately before claiming reset PASS. Do not repeat accepted disconnect/latejoin unless candidate-specific regression requires it. On connection loss independently inspect process ownership and transaction status; ensure restore before releasing slot.
