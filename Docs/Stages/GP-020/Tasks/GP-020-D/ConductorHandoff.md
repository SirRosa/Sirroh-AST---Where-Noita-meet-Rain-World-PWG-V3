# GP-020-D — Conductor decision handoff
2026-11-30 | PARTIAL / BLOCKED_DECISION | RELEASE_SLOT
Not a GP-020 acceptance or a backend ADR. Operator explicitly delegated choice to continue or report; executor elects decision handoff, not further speculative implementation.

## Evidence and preservation
- C immutable baseline: 5bb9e29cd2536147b6c60fb45d2f609ce5fb6ea6; D branch originates there.
- D WIP: 7dc9150856f9579d7c1affecbd2ad28d7f1febda (Checkpoint.md). Finite traction, reciprocal support impulses and planar derivative fixtures are staged source only; not compiled, deployed or scored. Do not merge this source as verified.
- Research: cec270cade8f0a131111e5607654050d78cb8714 (PhysicsBackendResearch.md). Verified read-back.
- Actual C candidate preflight 66/66, protected production saves 3/3. Native MP01 completed with cleanup; exact observed trapped-wall ejection was NOT reproduced. Host/client native pendulum path uses independent payload replication and rod interpolation; that is not ChaosMover physical backend. Static evidence does not establish exact root cause. Native pendulum starts with inadequate swing clearance and has no verified planar backend opt-out seam.
- Live project remains C candidate, D source not deployed. Local UE/build/input slot released. No shared AST/engine/v2/production changes, no main merge. No tests run during research.

## Blocking architectural choice
D1 explicitly restricts Chaos to native reference and prefers pinned Box2D; D3 requires real AST pendulum integration or explicit decision on missing seam. A shared pendulum adapter and a decision probe for a different backend/version need conductor authorization. Continuing the derivative fixture alone cannot close D3 and risks rework. User also explicitly raised existing Ragdoll Mover and 2D gameplay as non-negotiable considerations. Do not assume ChaosMover is drop-in compatible with existing ragdoll transitions or that axis locking is native 2D.

## Proposed decision sequence (bounded; not instructions to other agents)
1. Keep true 2D X/Z gameplay (Y visual only) and preserve Ragdoll/Active Ragdoll, gait, traversal, multiplayer, destructive terrain as architecture gates. Do not select axis-locked Chaos as final by default. Ragdoll implementation remains deferred under D4; inspect compatibility and identify required adapter seams, not a new ragdoll subsystem.
2. Prioritize a small offline feasibility probe of Box2D 3.2 snapshot/restore and dynamic character controller, using a pinned official source and verified API/version, without updating live 3.1.1 dependency. Confirm restore/replay correctness, bounded drive, reverse impact and constraints. Existing WIP may be salvageable, but no assumption. Avoid repeating A/B.
3. Only if conductor authorizes comparison, isolated true ChaosMover physical pawn + resimulation probe (not current kinematic Mover + Chaos payload), constrain all relevant bodies in X/Z and measure Y drift, contact stability and cost. Inspect actual AST Ragdoll Mover lifecycle and PhysicsControl integration, including entering/exiting ragdoll and ownership; do not claim compatibility without evidence. If true native 2D is a hard exclusion for primary gameplay, Chaos remains a reference rather than a candidate. 
4. Coordinate E's PPT analysis where useful; do not duplicate or assume its findings. Use a single shared scored MP fixture after backend decision, actual AST input, mass ratios, pinned/constrained wall, real pendulum clearance, reverse impact, walk/run/sprint/jump. Gate transient and settled error separately; existing settled <=5cm within 1s, other gates fixed before scoring. Include CPU/memory, coherent frame-indexed terrain/contact mutation, no dual solver for same interacting bodies. No redundant SP startup or full prior stage retests.
5. Conductor decides whether to amend D assignment (dependency/adapter scope) or delegate independent focused probe. Keep current C and D evidence, AUTO independence, no GP-030 and no final PASS.

## Decision requested
Authorize the bounded backend comparison (or explicitly retain pinned Box2D and authorize the actual AST pendulum adapter seam). Until then D is PARTIAL / BLOCKED_DECISION, not PASS. No exact native root cause, no D runtime result, no proven Ragdoll compatibility and no benchmark of new variants. The local descriptor and enabled plugins are static evidence only.
