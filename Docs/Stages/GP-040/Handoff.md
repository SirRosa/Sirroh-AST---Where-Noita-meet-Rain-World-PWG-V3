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
