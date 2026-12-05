# CP80 — real listen host/client RIG PASS_SCOPED; post-recovery crouch incident OPEN

## Candidate and scope
CP79 real ordinary MP ran normally but rig entry refused TRANSFER66_OUTPUT_FENCE. CP80 corrects the SP-only output fence with an explicit confirmed two-writer boundary, without granting the SP atomic history cut to MP. Patch ab91666f6a9b3061cb40012125dd79b71cc41395, SHA256 1a5c04f824c3714dd79a68f50267bb8374e97b83a39b5ad34dc30ac2b159c4b6, Runtime32.inl pre d1854b05112249651d6be6345d0450e385c318d34ef39f5532370f57cf29b6e8 post 15862c54333281c0c990b4032065f1016d6873e6a1b23c645501d1e368b3405a. Forward/reverse staging PASS, 116/116 source pins and 5 original anchors PASS. Actual UE5.8.1 UBT PID31396 exit0, 4/4 actions, 61.51s, log SHA256 31274b225122d35761694f6e69dab03a831d2204969d806dd66eda0b31f6f865. Plugin DLL 2e85377efb1bb3d778f8c0c486ec6f67c6697d1df8d90ebbb760e04c51643516, game DLL 8134ba3a2ae7be9dc49c9cd2f5a8a724cdfb376881171362c42b2e5ace1f3e03. Manual runner commit 410385d3b0f6415ddfa725fc5cbfbd9232dec958, SHA256 5c99e54d3694b9a6cecedce8bd29e1c8b5e125c5b3c2dd1521f8cc9f5b35ca12.

## Actual runtime
Run 20261205-RIG5-CP80-MP-9ecc8568, host PID32940, client PID27964, actual writer readiness on both, user launched, assistant focused exact host window and sent F9 once via ReMCP keyboard (successful), then focused exact client and sent D. User completed gameplay and normal client closure. No synthetic gameplay events or second solver. Real two-role host rig and remote capsule, not proof of client-owned rig or general 2..8 player coverage.
```text
GP020_RIG_MP77_BARRIER native=10835 app=2 prior=0 events=7
GP020_RIG_SP66_ENTRY committed=1 restored=0 fatal=0 bodies=23 joints=22 gap=DESIGNED_RIG_ACTIVE index=-1 prior_confirmed=2 confirmed=2 app=2 chaos_roster_frame=15410 mass=79.999999 admission=1
GP020_RIG_MP78_RX app=9 rev=61 player=256 generation=2 role=1 bones=23 max_error_cm=0.000000 collision=0
GP020_RIG_MP77_PEER app=2625 native=13457 player=257 missing=0 input=66.180038 x=-662.452820 z=85.993126
GP020_RIG_MP77_PEER app=2805 native=13637 player=257 missing=0 input=194.078156 x=-451.889099 z=85.993088
GP020_RIG_SP73_ARM app=3092 native=13924 action=3 impulse=0.0213936698 work_j=0.0398657828 residual=-1.95180419e-09 angle_before=-1.09358472 angle_after=-1.08746785 relative_speed=4.00000012
GP020_RIG_SP73_COST app=3182 samples=3180 mean_us=232.129842 max_us=683.199614 active_actions=27
GP020_RIG_SP72_RECOVER app=3185 native=14018 committed=1 restored=0 fatal=0 gap=DESIGNED_CAPSULE_RECOVERED mass=79.999999 angular=0.938053 momentum_x=-0.529010 momentum_z=-2.458835
GP020_RIG_MP78_RX_RELEASE app=3186 rev=107 player=256
```
528 client pose reception rows; 212 authority peer rows; 27 actual arm impulses; 3180 sampled steps (mean 0.23213 ms, maximum 0.68320 ms, solver path only). 646 post-recovery capsule rows. Ordinary host/client movement resumes, two capsules enabled with collision on and ordinary 6-body correction seed. Both authority roles still commit at common frame 8037. Runtime runner reports ACTIVE_PEER_AND_RECOVERY_OBSERVED, but its fault filter misses GP020D32_RESOLVE_DENY and GP020_DENY; do not treat exit0 or empty faults as proof of clean shutdown. No role saves, persistence or remaining readiness receipts; census clear. Visual appearance not independently inspected from pixels. Actual bandwidth not measured. No active-rig disconnect/reset or client-owned rig validation.

## Open incident: C (crouch) after recovery
User report: "gra chyba scrashowała gdy kliknąłem C aby kucnąć". Actual raw host log confirms intentional engine shutdown at 2026-12-05 12:24:59.333 UTC (13:24:59.333 local), about 81 seconds after successful recovery. Not a verified Unreal exception/crash; both process exit codes recorded as 0, but authority requested status 43:
```text
GP020D32_RESOLVE_DENY reason=owner_identity_or_shape pawn=BP_SirrohCharacter_C_2 native_frame=18870 step_ms=16.000 app_frame=8038 resim=0
GP020_DENY dynamic_resolve_failed
FPlatformMisc::RequestExitWithStatus(0, 43, GP020Physics2D)
```
Client subsequently closes with UGameEngine::Tick.ViewportClosed at 12:25:15.520 UTC. No fatal/ensure/unhandled exception strings in either log. Runtime32.inl line 2236 in this exact CP80 candidate rejects if PlayerState missing/mismatched, pawn epoch mismatch, or registered Slot HX/HZ differs from actual scaled capsule radius/half-height by >0.01. Crouch changes capsule dimensions in many movement implementations; likely shape mismatch, not proven which predicate failed. No measured before/after dimensions or direct C input trace in CP80. Do not waive identity or shape guards. Recommend ordinary D32 crouch SP/MP isolated reproduction, actual capsule dimensions and member identity before/after input, then scoped shape-change transaction if confirmed. Do not attribute this to rig without baseline. User expressly permits leaving repair to appropriate owner; no code change for crouch in this report. Record as open ordinary movement integration incident, not overall clean session PASS. GASP get-up animation remains deferred per user.

## Evidence pins
D:/PWGT/R5CP64/CP80/20261205-RIG5-CP80-MP-9ecc8568/runtime-result.json SHA256 7a8a3f6a0a10db29529c1c648cda0e0a3757b48a745009cfad8f07a49c18da19; host-UE.log SHA256 1e462ba5dce5b5b6bef25a6337a1cf24d74de467ebf1c77e8f6c70605f59009b; client-UE.log SHA256 4081d463528479d5bd79eeda295742581d230cc24eee72ae6395cff3ab9d17fa. Both actual raw log hashes independently verified. CP80 compiled candidate retained, CP75/CP79 preimages preserved, slot released. RIG core host/client scoped gameplay accepted from actual witnesses; general gameplay closure remains pending ordinary crouch incident and conductor integration/acceptance. No Work/Codex.
