# GP-020-B — native test results

**PASS_SCOPED offline:** final native CI [run 46342525410](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46342525410), attempt 1, tested commit `033023d7a5da841554c62039ad84e4616be98f54`. Win64 job 141597259233 (MSVC 19.44.35230.0, x64); Linux job 141597259457 (GCC 13.3.0). Both configure, pin verification, native build and CTest completed success, 31/31 individual checks per platform, 62/62 total. CTest wraps one executable per platform; not 31 distinct CTest entries. Prior run 46342307048 also succeeded but is not final proof. No Unreal, AST, MP or K comparison performed.

## Functional

All checks listed verbatim in Evidence/Win64-checks.txt and Evidence/Linux-checks.txt. Includes C ABI, gravity, native contact and explicit ground, correction pose, 60s rest, jump/landing, friction, ray/category filtering, fast capsule sweep + bullet CCD, overlap yes/no, narrow passage sweep and physical pass/block, slope normal and physical support, kinematic moving platform and moving anchor, dynamic momentum transfer, segment support, stale revision, unchanged neighbor, no old ray wall, replacement and removal fall. Both platforms report rested vertical range 0.000000 m, friction end speed 0.000000 m/s, CCD x=2.651607m (wall begins at 2.95m), platform carry 0.917191m after 1s. Zero drift includes normal solver sleep; not evidence of full active-contact stability under all loads. Shape sweep/contact tests use normalized fixture, not real pawn. Correction test is isolated pose reset, not network reconciliation.

## Measured CPU cost (microseconds)

Each workload uses 100/1,000/10,000 static segments (64 segments per chunk body), 1/16/64 moving dynamic capsules; 9 profiles, 120 warmup steps then three samples of 240 ticks each; one ray, sweep, overlap and local segment replacement per tick, deterministic locations/velocity alternation. All 27 windows per OS, 5 operation types, 135 rows per OS (270 total); 240 timed calls per row. CSV files are exact per-window emitted percentiles and counters extracted from actual job logs, no generated results. All rows use nearest-rank percentiles. Individual timer samples are not persisted; the retained raw benchmark output is the per-window summaries. CTest artifacts contain stdout; digest values from GitHub artifact metadata (not independently rehashed). 

Selected profiles: **maximum p95 across three samples**, not pooled percentile; exact p50/p95/p99 per window in CSV. `step` includes bridge pre-step position snapshots + native 60Hz step, excludes external intent, query consumers, rendering, network and UE. `replace` times native proxy update using equal-length same-coordinate segment (functional fixture separately changes/removes geometry and tests actual contacts). `solver_bytes` Box2D counters, excludes wrapper STL metadata, allocator/process/UE memory. Timing below microsecond resolution on Win64 should be treated as approximate; different machines/runs not a solver-vs-solver comparison.

| Runner | Segments | Moving | Step p95 us | Ray p95 us | Sweep p95 us | Overlap p95 us | Replace p95 us | Solver bytes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Win64 | 100 | 1 | 2.700 | 0.400 | 0.500 | 0.300 | 0.400 | 121760 |
| Win64 | 1000 | 16 | 10.500 | 0.700 | 0.700 | 0.400 | 1.100 | 1142328 |
| Win64 | 10000 | 64 | 47.200 | 1.400 | 0.700 | 0.400 | 1.500 | 10558480 |
| Linux | 100 | 1 | 2.712 | 0.336 | 0.468 | 0.266 | 0.331 | 121760 |
| Linux | 1000 | 16 | 8.814 | 0.456 | 0.513 | 0.310 | 0.534 | 1142328 |
| Linux | 10000 | 64 | 39.919 | 0.787 | 0.569 | 0.342 | 0.776 | 10558480 |

Largest observed step p95 across all profiles: Win64 47.2us (0.047200000000000006ms), Linux 39.919us. Small and largest workloads are below the provisional 2ms *offline step* comparison target on these hosted runners, not proof of the actual game frame budget. 10k/64 solver bytes 10,558,480; no process RSS or real gameplay measurement. Query profiles predominantly local short casts, no dense long ray or pathological contour benchmark. Fixed step 60Hz with 4 substeps; render 30/60/120FPS and achieved frame rates not measured by B. Actual 60s resting interval is simulated duration (3,600 steps), not 60s wall-clock soak. A owns FPS, MP, matched K/S load, actual AST input, Y, authority, correction and runtime profiling.

## Evidence

- [Win64 raw job](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46342525410/job/141597259233), artifact 15342414185.
- [Linux raw job](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46342525410/job/141597259457), artifact 15342119019.
- Evidence/*.csv and Evidence/*-checks.txt plus Manifest.json retain compact evidence even after hosted artifact expiry. Exact tested source blobs recorded; no code changes after tested commit.
