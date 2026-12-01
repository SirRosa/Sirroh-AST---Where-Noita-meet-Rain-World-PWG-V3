# GP-040 handoff — T2 native contracts verified, gameplay pending
Branch work/gp-040-astra. Read GP-040-DetailedPlan.md, NativeBoundary.md, NativeVerification.md; no broad audit.
Current tested source2b8c9b5adb04f42f486dc3892bee4a505cbc27a6: native MotionWarping ownership bridge, exact historical evaluator seam and three real UE tests PASS (UBT7/7, automation3/3). Full air grab/hang/destruction/MP integration NOT_RUN. T1 portable09ff23c1c0ad1b5a414b8cb69c73518e186bd9b7 unchanged, Windows/Linux45 eachPASS.
## Next
Preserve original AST chooser/animation; split one native action before Set Parkour Result/PerformTraversalAction. Do not replay Find Air Montage (local effects+RPC) or Check Parkour Drop (timer+stateful query). Keep selection descriptor and root-motion lifecycle in D5 history; native presentation is separate. Route engine root-motion evaluation through HistoricalWarp with D5 clock proof, action-specific required names and historical visual-relative transform. Non-Evaluated means no previous/stale movement reuse and D5 recovery. New helper is not yet attached to Pawn.
Owned warp leases/serials are presentation lifecycle only; physics always uses historical view, never current SceneComponent. Existing platform base/detach velocity must have one writer.
## Resources / recovery
User directly authorizes native Codex tools and local work; no15min stop, no conductor permission required absent real conflict. Check actual processes and file hashes before touching shared files.
Native02 fully restored C66/save3/shared6/meta705/dirs16/3/73, no live test/build. Baseline DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690. Evidence path and hashes in NativeVerification.md. Never rerun finished wrapper directory; create fresh run with correct current source manifest and baseline. No main/J3 branch changes.
Backups backup/gp040-before-native-boundary, backup/gp040-native-build01, backup/gp040-before-historical-warp retain prior versions.


## Quota checkpoint — current user directions
Read only the new **ASTRA — profil pracy w Codexie** at the start of current main AGENTS.md; it supersedes older operational procedures. Native Codex tools first; no ReMCP discovery for native operations. No15min stop or conductor/TestER approval. Protect actual shared processes/files. User requested securing progress with reported13% quota remaining; no reliable quota API was used.
Additional source: MontageTimeline.h + MontageTimelineTests.cpp, portable correction policy, source bcb99a100b4d4f8137dade4bce278515c8fa5864. CI run [46650241843](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46650241843) completed SUCCESS: Windows job142652147649 and Ubuntu job142652148238 both logged PASS45checks + PASS35timeline checks; Linux sanitizer workflow passed. Logs inspected, no failure/sanitizer diagnostics. Treat it as policy only: not wired to engine/pawn. Native UE tested source remains2b8c9b5adb04f42f486dc3892bee4a505cbc27a6.
The policy separates action identity from montage asset, copied previous position from next position, correction seeks from forward cosmetic ranges, and replacement generations from stale callbacks. No gameplay notifies/RPC authorized by it. Next implementation must consume commands through one owned FAnimMontageInstance and provide deterministic AST state/IK independently of visual callbacks.
Installed MoverComponent.cpp ApplyMontageEntry was read at lines3075+: Previous points into DrivenMontageStateMap then that entry is assigned Entry before Previous->CurrentPosition is used for SetNextPositionWithEvents. This is a static aliasing concern in the inspected async path, not a measured gameplay defect. Map key is montage asset, not action. Do not patch installed engine blindly or assume the current NP path uses async flush; use the tested policy as contract for an opt-in adapter. No new montage player has been implemented.

## Integration finding and next implementation boundary (2026-12-01)
Pinned read-only dependency: work/gp-030-gp020-f23 at ae4436d8bbc5233af616e599ed76ca94599eb45f, `Private/Physics2D/GP020D32/Runtime32.inl` under the plugin module. Branch-read content compared byte-for-byte with this commit.
Lines482–491: horizontal ProposedMove velocity is zeroed without bHasDirIntent and nonzero DirectionIntent.X; vertical velocity becomes a jump only when grounded and Z>50. Prediction lines741–743 mirror this mapping. This is a locomotion command interface, not a general two-axis traversal drive. It cannot represent sustained vertical climbing/holding solely by passing an arbitrary root-motion velocity. This is direct code evidence of a boundary limitation, not evidence that J3 locomotion is broken or a measured gameplay failure.

**Next change before native action activation:** define a versioned traversal drive command at the existing physics owner boundary. Carry action identity, domain tick, geometry receipt, drive mode and desired support-relative XZ velocity; use solver-owned bounded impulse/force limits. Keep ordinary locomotion/jump semantics unchanged. A hanging action requires an explicit validated anchor/constraint mode rather than synthesizing repeated jumps. D5 must store/replay the same command and serialize pending commands consistently with its existing next-output-frame convention; no parallel solver or actor transform writer. This is an integration requirement; exact shared struct/API must be aligned with the then-current D5 branch before editing it. GP040 generates the intent, D5 applies physical limits and owns resulting pose. Do not fake DirectionIntent to bypass the gate, add support velocity twice, or mark the current native seam as an end-to-end solution.

Minimum boundary tests for its implementer:
1. Root-motion request with no directional input retains intentional XZ drive; ordinary zero-input locomotion stays unchanged.
2. Midair vertical traversal is distinct from a grounded jump; force limits and collision prevent teleport through an obstacle.
3. Identical pending command on authority/prediction/replay yields the same frame association; correction drops stale action/geometry commands.
4. Lost support/destruction/unknown historical view clears the traversal command and follows explicit recovery, never reuses prior root motion.
5. Moving support carry/detach velocity is applied once; ownership stays in D5.
Then wire one original AST action through the split documented in NativeBoundary.md, consume MontageTimeline through one owned visual instance, and verify native action + correction + destruction. No new UE test or proprietary asset mutation was performed for this read-only finding. No D5/J3 implementation was changed.

## Resume in this order
1. Read this handoff and only the relevant NativeBoundary/plan sections; T1 and the three native helper tests are complete.
2. Resolve the above traversal-drive contract against current D5; independently implement the owned montage presentation consumer without replaying gameplay notifies.
3. Wire one AST action, then run targeted native/gameplay/multiplayer acceptance. Full T2 remains incomplete.
The tested code and evidence are already committed. This documentation checkpoint closes the reported low-quota work without claiming stage completion.
