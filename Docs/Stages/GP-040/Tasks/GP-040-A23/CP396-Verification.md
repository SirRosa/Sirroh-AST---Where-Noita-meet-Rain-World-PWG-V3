# CP396 — full native motor preparation cost, sparse/dense
Same physical area and four bodies, 71 vs 199 real terrain segments, both cell profiles. Production-sized +-300cm coverage; 100 repeated synchronous current-frame queries per case (p95 rank 95), portable MSVC optimized build. Existing full cutover/correction fixture extended instead of a duplicate test source.
| Profile | Terrain segments | field + inventory p95 us | field + full motor prepare p95 us | speculative history 3 frames bytes | tx2 history 1 frame bytes |
|---|---:|---:|---:|---:|---:|
|128/10 sparse|71|75.8|122.5|163335|55549|
|128/10 dense|199|184.2|371.4|422775|142029|
|256/5 sparse|71|113.2|161.7|163335|56829|
|256/5 dense|199|235.5|408.9|422775|143309|
Exact terrain signature comparisons 1074/3618 rather than quadratic scan. Four actual Box2D/ClientDomain fixtures, correction/replay and tx2 history retirement PASS. 1360 checks including 800 timed query checks. Initial benchmark fixture C4456 shadowed local name corrected; PID45556 exit0.
Executable sha256 712753f80c818bff33524baa2eb688a3be8af8ee0f126b3a6eea7606cc200e51  D:\0 Sirro\Reports\GP-040-A\CP395\NativePredictionCostTests.exe (1026560 bytes)
Measurement scoped to portable hostField + movingFrame or NativeFrontStep::prepare, no UE/AST root evaluator, RPC, rendering, actor/component count, or live frame-time/p95. Snapshot memory measured at 3 and 1 retained frames, not a full long-session memory result. C19 remains partial. D:/PWG unchanged; no refused operation retried.
