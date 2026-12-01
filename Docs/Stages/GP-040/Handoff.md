# GP-040 handoff — T1 partial
Read root GP-040-DetailedPlan.md and GP-040-Progress.md; no broad audit.
Base f2a00c667570369f1deb2d7e55e7e0f51e50c54e; branch work/gp-040-astra. Plan ea3c2788e469cfe720128e4fe7172de177a4e9e3 verified before implementation. New GP-040 source/test paths only; docs snapshots retained in Git.
## Implemented
Traversal/TargetTicket.h is pure validity policy, not an AST movement controller. State is copyable for NP history; begin/advance return decisions, never move a Pawn or invoke animation/RPC. Role masks are versioned action data. Provider pins one coherent historical view, resolves all required targets, then validates clearance. No usable partial anchors on failure. Confirmed removal beats unavailable independent of role iteration order.
AwaitView is a request to D5 recovery, NOT a pose hold or permission to continue traversal motor/joint. desired phase is an intent; AST advances only after Proceed. Gaps do not advance state; missing sequential view consumes tick with old phase and no targets. Retry same tick by restoring prior NP State, not by calling twice on already-advanced State.
Release events have stable action/scope/tick/kind identity; existing D5 confirmation/dispatch must deduplicate them. Core intentionally does not create another event network.
Refs are opaque provider keys requiring mapping to full canonical identities/leases. Not a wire protocol, not authorization by hash. Server must authenticate/validate request ownership before begin. No trusted data comes directly from client structs.
Targets currently invalidate conservatively across revision changes; ContinuationProof/rebind not implemented. Held role masks are bookkeeping, not a physical constraint. No automatic nearest-edge search.
## Verification
Tested code: `09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7`. [CI 46593496896](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46593496896) Windows/MSVC and Linux/GCC ASan+UBSan: **45 checks each PASS**, warnings-as-errors, no compiler warnings/reported sanitizer error. Actual job logs read:142456834247 /142456834558. This is portable contract proof, not AST/MP runtime.
UE/build, native consumer signatures, montage/IK/NP integration and gameplay/MP all NOT_RUN. No local processes or slots.
## Next
1. Preserve the verified portable T1 result; rerun only for source changes. No runtime/process awaiting cleanup. Next work is T2 below, not another audit or repeat of unchanged CI.
2. T2: read only current active functions from plan §6; map real signatures/owners and current AST mode/warp paths. Confirm one native hang→release (or mantle) via opt-in adapter and original input/animation. Coordinate any shared BP changes and runtime slot; do not touch J3 ownership.
3. Bind Provider to accepted A/D5 coherent history leases, with full bundle identity; no duplicated field codec. Only then add bounded spatial query and actual gameplay tests.
4. Add targeted invalidation at exact geometry commit tick, owned warp cleanup and replay presentation mapping; expand other mechanics after native feasibility proof.
No architecture reversal, production save changes or accepted GP-040 claim. Portable tests need no game/new world/restart; later runtime uses fresh isolated Sandbox.

Checkpoint: phase-I plan ea3c2788e469cfe720128e4fe7172de177a4e9e3 and phase-II code 09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7 are durable and read back. Final evidence commit changes only this handoff/progress. All7 delivered files were read back at code checkpoint. Separate backup/gp040-before-ticket preserves plan; backup/gp040-before-evidence preserves tested source. No unsaved local edits. No new architecture decision pending from the user; native integration needs current call-site confirmation and coordinated resource/ownership grant.
