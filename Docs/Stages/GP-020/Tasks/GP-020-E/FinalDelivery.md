# GP-020-E — Final delivery (2026-11-30)
**DELIVERED / STATIC_VERIFIED_SCOPED.** Research assignment completed within read-only scope. Gameplay/MP/UE5.8.1 compatibility NOT_RUN. No final backend ADR, no code implementation, no GP-030.

## Provenance and result
Branch work/gp-020-e, delegation base a64652cf2c5829891bcd0febe00df551750ec377. ResearchReport.md, EvidenceIndex.md and two committed D alerts. Actual offline graph extraction: SideScroller 911 exports, 2382 owning pin records, 740 reciprocal cross-node references; validated tagged properties and StateTree compiled condition bindings; selected secondary constraint mechanisms traced. Existing tolerant parser rejected; bespoke scoped reader used. Nineteen asset hashes reread and unchanged. Raw diagnostic outputs remain private. All source access was read-only. UE/build/desktop/input slot never acquired. No AST or PPT changes, no assets or proprietary full graphs published, no main merge.

## Findings and recommendation
- PPT SideScroller (UE5.5) is a Pawn with 40kg simulated root capsule and 45kg simulated FeetSphere linked by angular velocity drive joint; high-friction sphere / low-friction capsule, internal contact disabled. Walk target uses input * angular factor, stand uses zero target. GetVelocity returns actor velocity; root is physically simulated. Authored plane Y/Z, not AST X/Z.
- InForceLimit literal zero in both Walk/Stand, stand damping strength 1e9. No evidence of finite positive torque cap, stable pinned contact, or measured actual movement. Local UE5.8 source zero disables force clamp; do not infer 5.5 runtime validation. Do not copy tuning or replace Mover.
- Explicit Ctrl-driven StateTree grab lifecycle confirmed; PC_Grab soft 15cm limits with angular limits, independent of passive contacts. AttemptToGrab completion and PushPulling success/failure/tick/exit decoded, including compiled input guards.
- Physical chain, suspended payload, rope bridge, hanging platform variants, prismatic/angular springs, grapple joint with separate visual cable all have useful transferable designs. No force-triggered break mechanism established; explicit constraint release confirmed. Rigged skeletal rope not audited.
- No explicit RPC/authority/prediction path found in scoped character and movement tasks; inherited flags do not prove multiplayer. No drop-in reuse recommendation.
- C already implemented bounded linear drive; D inspected WIP at 49de9141bc8c5724eb7a79def5625ffc8c53fe56 uses support-load-limited tangent impulse, reciprocal support impulse and bounded air drive. PPT is not a reason to interrupt that work. Preserve one authoritative Box2D world and AST/Mover intent/lifecycle; evaluate authorized 3.2 dynamic mover/snapshot probe independently. Optional finite-torque wheel comparison only if justified later. No known E finding undermines current GP-020 direction.

## Prioritized adaptation
1. Independent compliant grab, target lifetime and attachment ownership.
2. Constraint-based physical rope/grapple with separate visuals, planar joint chains, spring mechanisms.
3. Friction/material separation and torque-limited rolling motor as optional architectural experiment, not mandatory.
4. Reject exact PPT uncapped drive tuning, full Pawn import and axis-locked Chaos as primary 2D solver.

## Limitations
No gameplay or MP test, no actual UE5.8.1 migration, no verified license entitlement or automatic break thresholds, incomplete native defaults/joint frames and runtime role/tick details. Static evidence is not runtime PASS. See ResearchReport for exact guards, secondary mechanism configurations, classification, source comparisons and proposed minimal tests. No additional urgent D alert because subsequent findings do not contradict D's current direction. D continues independently.

D-alert commits: 7668d1f2169ca6f6ae3cfea4116da4ac10d9ff45 and 42df456b7c0bf7183b4374895eadfc178a538c33. Research report commit 99e71cd46f8bea0edd2c5e3a7a2e41685dd11e71. Final branch head to be verified after writing this file/checkpoint. Conductor decides acceptance and integration, E does not merge.
