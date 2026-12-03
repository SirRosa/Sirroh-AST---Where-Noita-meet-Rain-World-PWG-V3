# GP030-DEC024-A — F6 R02-MIN byte and metric review
**FINAL_DELIVERY / VERIFIED_OFFLINE_SCOPED / R02 NOT_READY_FOR_RUNTIME.** 2026-12-03. Data-only size/readiness analysis completed; R02 native measurement NOT_RUN. DEC024-A `45b9e26de85492b4ad37dbed4701a381023193ea` decision blob a8dce60d4ac52202d0f6c9e09b1144fc260370d9, base `f90ecc2e4df4d58c613505edb3b3d9b366874f02` F6-RuntimeDelivery.md a753024e34b171970032e052c97af2a8d89735d0. Early checkpoint `bab9ce14591537c2f967a932088d526b63259aed`. Common reviewed `abed75cb0eb78367bd1d0430630c96c9b5ddea76`, read-only; no D10 assignment, no runtime admission, no change to limits. R01 DEC019 B015/B016 ACCEPTED_RUNTIME_VISUAL_SCOPED/PERF_PARTIAL unchanged. No native build/UE/Tester/R01 replay/queue/common write.

## 1. Exact pinned input and validation boundary
Module-relative paths under Plugins/AST_PWGv3/Source/AST_PWGv3, read at common SHA above. All six primary pins independently verified by GitHub Actions on both OS.
| Source | Blob |
|---|---|
| Public/WorldField/J3FieldWireA.h | 88173be8dbb111eedabe81ca1ebbb930755b5597 |
| Private/Physics2D/GP020Terrain/J3FieldFraming32.h | f024f41f001e7eefe8952897341bcd514d79da0f |
| Private/Physics2D/GP020Terrain/J3RemovalAuthority32.h | f417d0ce3bf1d5feb044100011630c5aa0ceb0c3 |
| Public/Integration/GP020GP030J1.h | 085b842ca8afb7b21d02111c5122e3bcc13d0e59 |
| Public/WorldField/JointFixtureA.h | 7b1e1c89f08a8c6dc7026c8f41bdd770be9e70e8 |
| Tools/GP-030/J3FieldTests.cpp (repo-relative) | ff285f102631ad59ff4a85268e45b84f34e609ed |
Supplementary read-only trace source pins: raw common Private/Physics2D/GP020Terrain/J3AuthorityUE.h e42644fd5960fa69549aec3d0f7b1e304d5dac8b and J3ReplicaUE.h 69ac76989b2004ba9ceaa7514469b292c2b13a7e. These are base source capabilities, not proof of effective generated legacy candidate or runtime data. The previous f90ecc2e R07 analysis and future D10 confirmation requirement remain in force. No generated source or archived host command line materialized in this review.

## 2. Derive canonical J3 v1 application bytes, no C++ ABI assumptions
Writer::u writes n bytes explicitly little-endian. key=8+8=16; stamp=key+8 epoch+8 revision=32. Digest=32 from GP020GP030J1.h; each owner manifest has one owner stamp and array<Stamp,9> halo, not eight; FeatureKey also has nine halo stamps. Metadata writes owner stamp, not the OwnerManifest.key separately. No struct padding or capacity included.
| Field as written | Exact bytes |
|---|---:|
| Magic/version/kind/reserved | 4+2+1+1=8 |
| Activation: 8 u64 request/tx/job/revision, origin key/rev/radius, digest, completed/activation/native ticks | 64+16+8+4+32+24=148 |
| Identity digest, prior tick, prior root hash | 32+8+32=72 |
| Header subtotal | 228 |
| Snapshot-only prior count and 12 exact ordered chunks, each stamp/side/128² uint16 cells | 1+12*(32+2+32768)=393625 |
| Removal count | 4 |
| Each removal (owner ordinal/cell index/original material) | 1+2+2=5 |
| Owner count + two owner manifests (owner plus nine stamps) | 1+2*(10*32)=641 |
| TotalCells/TotalRuns/sink count/invalidation count | 4+2+2+2=10 |
| Each sink (material ID, removed count) | 2+8=10 |
| Each invalidated FeatureKey (field epoch, owner key, nine halo stamps, start x/z, direction, origin revision) | 8+16+288+4+4+1+8=329 |
Fixed metadata=651. Delta fixed=228+4+651=883. Let R=removal count, S=sink entries, I=invalidated keys. **D=883+5R+10S+329I**. **Snapshot=D+393625**. Current totalRuns is a count (2B), not an array of runs; current geometry/render/physics shapes derived independently, not extra serialized entries. No separately serialized key besides the specified fields. A FeatureKey is not a full geometric Run endpoint serialization; the complete *transmitted invalidation descriptor* above includes owner, epoch, nine dependencies, start/direction and origin. Actual codec independently regenerates canonical metadata and digest and compares every byte; arithmetic never proves validity, authorization or digest.

Framing: for positive P<=1048576 application bytes, N=ceil(P/16384) <=64, first N-1 slices16384, final P-(N-1)*16384. Zero and oversize rejected. Current v1 owner/cardinality bounds 2 owners, 12 resident chunks (196608 cells), 128 side/10cm, <=128 runs and invalidated keys, <=2 sinks. Codec MaxRemovals=2*128²=32768, independent of **RemovalAuthority MaxCells=512**. Numerically fitting codec cap never permits a larger authoritative cut. R02-MIN stays T1/H6 with R=12 (6/owner), ordinary legacy NP3; no attached NP5 removal, no alternate workload.
- Application bytes are canonical field payload, not network bytes. Raw ordinary tx1 and ordinary delta use uncompressed payload under existing R07 packing policy (attached initial and repair snapshot separate; no claim about their sizes). The 96B sum of logical PartHeader field widths (7 u64 transfer ID + u32 total + 2 u16 index/count + 32 digest) is not an observed serialized RPC header. Actual native FPWGv3J3Part carries field slice, identity, digest and separate Cutover on first part; J3_CUTOVER_SENT counts cutover bytes separately (cap8192, not actual MIN bytes). Do not add a guessed 96B/part to claim wire size. UE serialization/packet framing, per-part ACK, installed ACK, NP, cutover, retransmits, connection overhead and unrelated traffic are distinct; total network remains NOT_MEASURED. No IP/UDP/TCP/RPC size assumptions.

## 3. Historical calibration and R02-MIN new budget
Historical exact CI [46592734921](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46592734921) SUCCESS, tested `66a129c45363342f0e5e15543d284a193ddb9efb`; read original Linux142454312055 and Windows142454311604 logs: both J3_FIELD_WIRE_BYTES snapshot=394508 delta=2299 resync=398556. No rerun. J3FieldTests.cpp at historical tested SHA matches ff285f102631ad59ff4a85268e45b84f34e609ed. Its fixture b1 has zero edit; b2 authority loops two owners * four z rows * two x columns=16 and explicitly checks two sink entries8+8; historical log does not print I. Thus I=(2299-883-80-20)/329=4 with no remainder (conditional count derivation from actual bytes and source R/S, not independent log of I). b1 predicted 883+393625=394508, matches archived measurement, 25 parts with last1292B. This calibration is historical portable J3, not R02 or native MP. R07 B042 actual ordinary startup independently reports same394508/25, digest15eabe90a84f127b8fa0cd7af779824fa16a54c5c2404bd405f84a6160a8fe67, not new MIN digest. D5 old native delta2619 not the 16-cell portable case; do not relabel.
| Scenario | Application payload B | Parts | Status |
|---|---:|---:|---|
| Historical initial snapshot (R=S=I=0) | 394508 | 25 | Archived portable and ordinary R07 startup |
| Historical 16-cell delta S2 I4 | 2299 | 1 | Archived portable bytes, I derived |
| R02-MIN R12 | 943+10S+329I | ceil(D/16384) | Analytical only |
| R02-MIN if S2 (6 each material7/42), I4 | 2279 | 1 | Conditional, 4 old runs not observed R02 |
| R02-MIN S2 I0..128 | 963..43075 | 1..3 | Arithmetic envelope, not achievable-state guarantee |
The theoretical lower value does not assert zero invalidation is geometrically valid. With S2: D=963+329I. First-part capacity threshold I<=46 (I46=16097, I47=16426); two-part threshold I<=96 (I96=32547, I97=32876). All possible bounded count sizes fit message cap, upper3/64 parts; no cap change or guarantee of valid canonical metadata. For exactly S2/I4 conditional data, 2279/16384=13.91% of one payload part. Difference vs historical delta20B is arithmetic four fewer cells only, not a measured latency/traffic improvement. No MAX investigation or alternate mask.

## 4. Current R02 readiness sheet
Actual R02 count metadata not supplied. Model accepts only expected ordinary legacy profile, fixed owners/order, twelve cells distributed6+6, side128/residents12, T1/H6, tx1->2, positive floor bottom with valid top, two sinks, bounded totalRuns and invalidations. It rejects contradictory values, returns UNKNOWN for missing refs/counts, REVIEW_REQUIRED for complete internally consistent *synthetic* record. References are opaque labels requiring independent verification, never evidence authentication. No real codec reimplementation, no packet generation, no proof of receipt or authority. A conditional payload number may be calculated from count inputs even if evidence is missing, never actual payload measurement.
| Required for real MIN | Current |
|---|---|
| Exact compatible ordinary generated integration source/manifest/DLL | UNKNOWN; R07 startup candidate not approved MIN |
| Actual host/client ordinary argv (same world/seed/epoch/B/T/H/profile), preserved verified top and admitted starts/capsule/radius/identity | UNKNOWN; B016 SP and attached defaults do not prove this |
| Correct grounded actual native owner, tx1/tx2 activation, canonical prior/current digest and content receipt, exact peer install/NP alignment | UNKNOWN; old receipts not MIN |
| Actual S/I/run counts and exact stamps/material ledger | UNKNOWN; S2/I4 is conditional only |
| Actual delta P/N, separate cutover size, network attribution | NOT_RUN/NOT_MEASURED |
Do not infer top from historical pawn Z or attached NP5 floor defaults, nor accept fake metadata from model. A later agreed D10 integration review must supply actual evidence and compatible configuration; no task/interrupt now. No R02 request generated.

## 5. Bounded measurement coverage ledger
Retained B016 immutable [result](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/a64956cc3e43dc5b821f8ff28e0c26c5bb4d5e23/Docs/Testing/Queue/GP-030/GP-030-A2-F6RENDER-8a89d14e08f3-R01.result.md) blob22906442b1d1f8ce98b092dd3777ef3464870de6: B015 build16/16, B016 24/24 SP, 48 PNG/600 checks, rejection+cleanup PASS, prior R01 accepted. Actual instrumented n=5 per case plus warmup. No local raw rehash. Retained R07 [result](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/4392fa865b77d20b953d0efbbdf04eb70e522231/Docs/Testing/Queue/GP-020/GP-020-D9-CP105INITIALPACK-2643baa7c19a-R07.result.md) blob448a60f3a4d873cd18646f0666f59b60a937dc23: B042 exact R07 DLL f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7, ordinary tx1, 75 NP3 656B deserializations, alignment474, host1100/client82 forward; no changed-geometry tx2. D5 final delivery at common SHA blobed159f7736fe71127f244b6e7b6899f33958c148 older actual native seam/viewport/ACK/fall, not MIN.
| Stage | Retained evidence / scope | MIN coverage now / required later |
|---|---|---|
| Field request/derive | B016 isolated SP thin128 p50/max1.8699/2.1209ms (not MIN) | NOT_RUN; actual request/derive samples with provenance |
| Edit prepare+commit | B016 thin128 p50/max1.9481/3.2803ms COMBINED | NOT_RUN; if only combined available, report COMBINED, not split |
| Separate prepare/CAS and actual worker queue | B016 NOT_MEASURED | NOT_MEASURED; no subtraction or assumed zero; source-backed distinct timing required |
| Canonical encode bytes/parts | Historical J3 measured; MIN conditional formula | ANALYTICAL_CONDITIONAL; actual tx2 S/I/P/N and serial/digest |
| Actual encode/transfer | raw source J3_FIELD_ENCODE includes Codec::encode + capture/topology encode + packing/hash/window; J3_FIELD_ACK_ALL elapsed transfer start to all parts ACK, not RTT | NOT_RUN; label encode interval COMBINED if observed, separate cutover bytes and ACK; no synthesized latency |
| Client decode/stage/install | raw source J3_FIELD_DECODE times invocation, not queue wait; J3_CUTOVER_STAGED logs decode-to-stage and stage duration; presentation gate and installed ACK distinct | NOT_RUN; actual same serial/tx and clocks; preserve separate decode, stage, presentation and installed ACK, not GPU/network |
| Viewport/pixels | B016 native SP 48 PNG/600 checks, thin128 apply p50/max1.010802/1.929898ms; capture request/file57.0364/59.734799ms | NOT_RUN; actual role tx2 viewport, digest/receipt, frame/pixel evidence. D5 historical 158ms difference in host/client observed viewports NOT RTT; do not transfer |
| NP/physics | B042 ordinary tx1 deserializations/alignment/forward; D5 old actual fall support | NOT_RUN; actual receipt/align/forward common matched samples, old support rejection, affected loss and unaffected peer; step CPU time NOT_MEASURED, not derived from tick counts |
| Memory | B016 thin128 peak observed working/private bytes3379179520/4771303424, 445 samples, zero misses | NOT_RUN; per-role actual sampled working/private peaks, count, sampling gaps; logical field bytes distinct from process memory |
| Total network | No attributed MIN network capture | NOT_MEASURED; payload/part counts alone insufficient |
| GPU/RHI fence/scanout | B016 NOT_MEASURED | NOT_MEASURED; no frame observation promoted to GPU time |
No actual R02 metric is measured. Future missing instrumentation stays NOT_MEASURED, no production SLA, no p95 from small sample, no forced repeat. The Python timing helper rejects negative/nonfinite values, records supplied combined value only as combined, never synthesizes split; no timing benchmark executed. All synthetic values are examples, not observations.

## 6. Verified delivery
New code commit `44931ff0573058b59b11849f5e0dd3aaff7a43d3` [skip ci] so broad inherited gp-030-foundation path matcher cannot rerun C++ or old tests; separate workflow-only commit **tested SHA `2ad56d4643947b0a6daaaf697d9be8f6e72f0f59`**. Code:
- Tools/GP-030/F6R02Budget/review.py blob55117ea7edea8008a8ed505f5d5c1357a21e2e5a (formula, fragments, independent authority cap, completeness sheet, coverage, timing classification).
- Tools/GP-030/F6R02Budget/test_review.py blob5b64e8a9c8f3da48a8d383694d70ca867616615d.
- .github/workflows/gp030-f6-r02-budget.yml blob33551f5d6f8b61a623d99f4bdc36c08eba0a860d, unique workflow-only path trigger, two OS read-only immutable source checkout, Python3.11 standard library, no C++/CMake/native build or prior test.
[CI47171237959](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/47171237959) completed SUCCESS exact tested SHA, only one workflow for source push, original Linux144484862207 and Windows144484862760 logs independently read. Both exact checkout, six immutable pins6/6 PASS, 19/19 new tests PASS (19 distinct named cases each OS; no claim 38 independent cases). Coverage: writer widths, initial and historical delta calibration, MIN conditional and variable invalidations/sinks, snapshot transition overhead, zero/type rejection, exact fragment/message boundary and oversize, authority cap independent from codec, metadata caps, wrong profile/owner/distribution, missing counts/receipt/ordinary args, complete synthetic REVIEW_REQUIRED not PASS, missing split/nonfinite timing and ledger nonpromotion. Actual raw logs 19 tests 0.001s Linux and 0.002s Windows (test execution time, not gameplay). Report-only final delta; no new CI requested for report.
**Stop: FINAL_DELIVERY**, DEC024-A offline assignment complete. R02 remains NOT_READY_FOR_RUNTIME, no queue or common mutation, no new D10 task. Unknowns recorded above are future integration/measurement dependencies, not grounds for fake PASS or repeated R01. No limits changed, no UE/Tester/C++ use.
