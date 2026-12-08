# GP-040-A23 — CP380 source checkpoint

Base: CP377 70c33a3fb01afb592d649016b394d024f9d73d30. Branch work/gp-040-a.
Decision DEC-040-033 fa190b8b110474b970bc5e56e8cbce4956fe8d6a.

## Changes committed
- CP378 92d3c1aa8c99eee18293319927991f35dd7868a1: version 4 typed native front dependency (Body/POI), explicit NP10 mode only, existing terrain wire formats unchanged; exact receipt inbox requires and validates pinned object admission for NP10.
- CP379 bb7c8943f32fddb58a7c379ac3f171e4085a0beb: historicalNativeTarget checks local frame, exact activation, scope/profile, immutable object contract, binding capability, revision and local anchor. PrepareLocalCatch is called for NP10, validates the restored seed against the contract, selects the other capsule by membership rather than arbitrary non-pawn body. Active NP10 actions are still explicitly denied; no ordinary input fallback.
- CP380 c27d970a03b11707d04ce802d67406963b28839b: native dependency transaction identity for existing ACK tag, focused NativeDependencyWireTests.cpp source.

## Verification and limits
GitHub branch confirmed at CP380. Source changes only; no successful compiler or runtime result in this turn. No push workflow runs observed for CP378. New wire regression not executed; do not mark PASS. No formal UE/BUILD/D:/PWG handoff in this turn; no local edits or build, no repeat of prior refused PS1, no changes to K8C, Mover/GASP, GP-050 or security. Local DLL last known CP348.

## Next implementation
1. After formal handoff/preflight, synchronize candidate and compile immediately using already approved mechanism. Run new focused regression, not historical suites.
2. In Runtime32 construct independent ObjectAdmission from actual authored spawn ledger on authority and independent content on replica before peer creation; never reconstruct from received receipt. Joint Init still does not create owner-bearing props. Do not remove gate until contract and actual topology match.
3. historicalNativeTarget is a shared proof seam, not connected to a live native motor yet. Extend the existing dependency admission/index and ACK scheduling with independently proven native target and clearance; keep NP9 and legacy unchanged. Native-front payload is currently intentionally not accepted by legacy Dependencies::admit. Native ACK tag supports identity, but native queue/admission remains closed.
4. Implement authority/AP moving-support motor using exact historical inventory, proper moving obstacle bounds and body-local contact, then verify runtime. PrepareLocalCatch still rejects active NP10 and the terrain-only path requires two bodies. Do not claim WORLD, GROUND, LEDGE or FINAL complete.

Status: PARTIAL_SOURCE / NOT_BUILT / NOT_RUNTIME_VERIFIED.
