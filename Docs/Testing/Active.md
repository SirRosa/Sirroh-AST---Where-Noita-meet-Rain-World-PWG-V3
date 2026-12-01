# Tester — active batch / handoff
Tester: PWG v3 — Tester 01
State: B005_COMPLETE_FAIL_COMPILE / IDLE_QUEUE_EMPTY_AT_CHECK
Batch: TESTER01-B005
Decision: DEC-012, DEC-013; user explicitly instructed immediately start ready tests when checking queue, no repeated routine consent, fresh exclusive actual guard required. D7 sole code writer. Scope NG-A and ordinary NG-B only, no reconnect, forced identity or desktop.
- [D7 NATIVEGUARD R01](Queue/GP-020/GP-020-D7-NATIVEGUARD-309cebb4bc3d-R01.result.md) terminal report commit4c25d7ee99838848422c4634230935b4747e02bc. Exact source309cebb4bc3d6f3482a9cfdd32da92afe4ee0ee3 and 64/64 source+baseline pins, CI195/195 each verified. Actual UBT exit6 after69.55s, primary C3535 J3NativeRegistryUE.h:28 auto* Pawn=PC.GetPawn(); installed Controller.h:233 returns TObjectPtr<APawn>, dependent errors31,33,35. Suggested owner explicit APawn* via .Get() or typed getter (not applied/compiled). NG-A FAIL, NG-B NOT_RUN per immutable request, no gameplay or candidate DLL. No automatic retry.
- Build supervisor4944 and build9344 exited; independent verification2348 exit0, actual C66/shared6/saves3/meta705/dirs16/3/73, 64 source preimages, 57 new files absent, Box2D and temporary material absent, A3 protected54, retained material exact, restored C DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690. Fresh actual census12780 exit0 EMPTY. Evidence local Saved/ChatGPT/PWGv3/GP-020/20261201-TESTER01-B005-NativeGuardBuild, build.log SHA2561d586ed3ed291ea3919b988d78a98f5a4a453aec75809d1cb98533daa5b78083, restoration fa4f03b311eda3471b3aeb9631e74ecf72d568a3a4baead78a9c892739e366c6. Scoped MP runner prepared offline, not runtime validated.
Resources: UE/BUILD RELEASED; HOST_MUTATION RELEASED; HEAVY_IO RELEASED; DESKTOP UNUSED.
Queue: all current GP directories checked after terminal publication; unresolved none.
Next: D7 fixes source, new immutable exact candidate/manifest request; no repeat unchanged R01 or accepted CUTOVER. On queue check, begin authorized ready test immediately after fresh resource/coordination preflight.
Checkpoint: B005 terminal compile failure and complete restore; no active test processes.
