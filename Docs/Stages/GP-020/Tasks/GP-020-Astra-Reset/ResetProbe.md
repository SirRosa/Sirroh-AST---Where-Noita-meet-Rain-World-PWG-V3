# GP-021 reset probe — D3 handoff
2026-12-01. Base: `6be6e9509689503255457e8617e3198c31116d1c`.
Assignment: [surgical task](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/9d07cc042a3593d1879bf614bcbf51a0f0aafac1/Docs/Stages/GP-020/Coordination/GP021-Astra-Reset-Surgical.md).

## Delivery and limitation
Diagnostic candidate, **not a claimed reset fix**. Existing adapter hold is excluded by a populated Cached state in MP04, but removing that check would copy a pose without repairing NP frame mapping. Exact installed UE5.8.1 NetRecv/ConfigureInstance/initialization implementation was not available at the checked standard installation path; no broader engine search or guessed engine patch. Adapter observations cannot prove which internal ring index NP chose.

Two source files changed: PWGv3PlanarMode.cpp/.h. Explicit opt-in `-PWGv3D32ResetProbe`; independent of the existing D32Diagnostics flag. Only Dynamic autonomous proxies log. No solver, output state, root, seed, global offset, original bootstrap guard or shared AST/engine change. New fields are observational only, nonreplicated, per wrapper. Existing main/work-gp-020-d unchanged by Astra. D head checked before editing:29f7e0d5399d857bfcf8333f593e9a398c1be9f3; its only change since baseline was D3-LifecycleProbe.py, no overlapping adapter fix.

## Probe
GP021_RESET_PROBE records install (after the existing native receipt attempt), GenerateMove entry, SimulationTick entry **before admission/authority early returns**, failed resolve and selected legacy hold. uid identifies the Pawn within the process; captured epochs/liaison/updated-component identity distinguish replacement from stale receipt. wrapper_mode is the diagnostic holder (Walking), not necessarily the executing movement mode. Initial twelve records plus changed mask/offset, at most64 ordinary records per wrapper; terminal failure/hold still logs. This is not a full packet trace. Pair phases by uid/frame/resim bit and compare install epochs; do not compare unrelated Pawns/process UIDs.

Mask bits (set=true):
0 native receipt default state exists; 1 current epochs+liaison+updated identity match install observation;
2 cached default exists; 3 pending read succeeded; 4 pending contains default;
5 Start default exists; 6 Start/native position+velocity match within0.1; 7 cached/native match; 8 pending/native match;
9 Start position+velocity near zero; 10 native position matches updated component;
11 world offset0 and confirmed>pending; 12 Start has D32 seed; 13 dynamic world active;
14 resimulation; 15 successful native tick already seen; 16 legacy bootstrap already used;
17 fixture ready; 18 PawnEpoch>1.
Identity observed with missing PS/GS is unknown/nonmatching, not proof of stale state. Position/velocity equality is **not** equality of full FMoverSyncState. pending_read=false differs from successful read without default data (bit3 vs4).

## Minimal D3 tests — all build/runtime NOT_RUN by Astra
1. Build normal candidate, PWGV3_WITH_BOX2D32 enabled; verify disabled configuration still preprocesses without new dependencies. No engine/shared patch. D3 reviews diff against its current branch before integration.
2. Fresh actual host/client, activate existing P1/P2 path, then reset while active with probe flag. Collect client lines from replacement install through failure/first seeded ticks, existing NP ahead-of-pending log and host epoch/activation markers. Do not mask expected failure or use a teleport. Repeat reset only as needed to resolve the observation, preserving existing protections.
3. Control: fresh startup without reset, then probe-disabled equivalent run. Expect no new marker with flag absent; same physics/hold behavior. Reset need not PASS for diagnostic acceptance.
4. If subsequent fix is made: actual active reset, second reset, same-frame host/AP convergence, no stale epoch, no forced root/offset, no duplicate solver step; targeted P1/P2 contact regression. D3's disconnect/late-join remains a separate result.

## Decision table
- Install has native receipt; identities match; generate_enter already has zero Start while native/updated remain valid: corruption/mapping precedes native GenerateMove and contact solve. Investigate NP instance initialization/configuration/remapping; do not retune Box2D or K.
- GenerateMove has correct Start but tick_enter same uid/frame/resim has default Start: investigate native GenerateMove/simulation handoff and concurrent NP state selection. This falsifies “already default on entry to movement generation”.
- Install native receipt missing: existing capture predicates did not succeed. Inspect cached/pending_read/pending_pose separately. Current bootstrap has no legitimate captured source; do not fabricate one.
- Identity/epochs differ: native receipt belongs to a different observed lifecycle context or capture happened before identity was available. Resolve ordering before using the receipt.
- tick_enter bits0,2,9,10,11,18 set and bit12 clear: reproduces populated-cache/default-Start contradiction; !Cached is excluded, but this alone does not establish a safe production correction.
- bit13 set and bit12 clear: pending-admission path can return before the failed hold. Probe is deliberately placed before this branch, so absence of hold is no longer ambiguous.
- Correct Start and identity but resolver fails: current evidence is not the default-ring hypothesis; use existing resolve validity/overlap/limit output rather than changing bootstrap.

If the first case holds, D3 needs only matching UE source excerpts for TFixedTickReplicator_AP::NetRecv (including LastConsumedInputFrame), ConfigureInstance initial frame selection and Mover liaison InitializeSimulationState/registration ordering. Associate server frame, last-consumed input and local pending for the replacement instance before proposing any NP write. This candidate intentionally cannot attribute an offset reset to a particular received packet, and does not claim that part of the causal chain is resolved.

Verification performed by Astra: source-only diff/invariant checks and committed-file readback. No UE, compile, CI or runtime. Commit uses [skip ci]. Diagnostic status is DELIVERED / RUNTIME NOT_RUN; reset remains OPEN.
