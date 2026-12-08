# CP264 — Vertical Run C09 integration, 2026-12-08 Warsaw
Resume CP259 430a668cb476c688188b89fa327ece9473d2abeb. User returned UE/BUILD/D:/PWG. No repeated CP258/CP237 or NP:131 diagnostics. No main merge, protected Mover/GASP/NP or gameplay asset modifications.

## CP260 1bb52d77399102b366a321ecdb8172c8e9a7e78a
Implemented strict native reader for original start CHT_ParkourVerticalJumpMontages and success CHT_ParkouVerticalJumpSuccessMontages, actual PoseSearch selection API through same historical interaction seam, not activated in gameplay. Exact authored Distance2D >100 cm Far; start FrontLedge XY impact and Z actor center - capsule half-height +60 (BPC 489C3E20, 77BBD5AC, 5A937B78), only planar horizontal wall. Wrong table, invalid start/success input, nonplanar wall rejected.
Deployed PID45924 exit0, exact preimages CP260-preimage. UE build PID45112 8/8 exit0 82.86s, DLL EB0FACB13EFA5C5271CB641517F72EC33A7A118CD844F9D63E604CF285C9F610, build log 30286348C43C6B2C16A444C67F114DAC25DA68C522ACEDCF86E8280B07354170.
Actual UE test PWGv3.GP040.VerticalChooser PID22036 exit0, explicit Success 18:49:13. Log 84C9EB38F39E87D86F456782CBBA72DCC1272CC2E42E3F795F3C25B2C6840668.
|row|phase|style|in/out|duration|warp window|check ledge event|
|---|---|---|---|---|---|---|
|85|Near start|Braced|2/0|1.466667|0.218482–0.573630|0.689664|
|84|Far start|Braced|2/0|1.600000|0.236620–0.632696|0.817765|
|86|success|Braced|4/3|1.666667|0.631158–0.885364|none|
|87|success|FreeHang|4/3|1.500000|0.604003–0.858209|none|
All actual montage paths in VerticalWallRunUp, single FrontLedge/attach, rate1, compatible CaptureWarpProfile. Authored root-to-attach lateral offsets respectively -1.742619,+0.181506,-3.034820,-1.300606 cm. Authored start rows also have descending tails (raw whole root Z -372.279724/-390.989044), not an unconditional upward velocity. Success rows +110.084202/+111.254212. Notify crossing must permit success query only once; no successful grip without geometry and ACK. Actual BPC graph 087E9800 -> CE878D71 -> 5D03ABEB -> 58BB67F5 establishes conditional success path.

## CP261 0c7f5fd157f3745a9f86710ff250274912b60271 and CP262 5497bb5d212e983f491ee47087e1288660066bdd
Implemented VerticalWallProbe.h exact horizontal capsule sweep R25 HH90 elevated +50, first contact across ALL actual contours; qualify exact canonical face and explicit material capability only after first hit; no skipping nearer non-Parkour blocker, no fabricated corner normal, fail closed initial overlap/unknown coverage/budget/stale profile. Forward distance from caller; no independent movement permission. Actual native J1/Box2D portable fixture, two resolutions, both sides, 99/100/101 threshold, nearest unqualified blocker, wrong side, corner, unknown and incomplete. Corrected fixture backend signature CP262 before running. MSVC /W4 /WX /O2 PID35020 exit0, 136/136 PASS, log DAF2692B6267587B0C583E91940A085FA56D46CAEA62719B72E86C3C91A12D3F. This is terrain geometry only; no real user input, full moving obstacle witness or runtime admission.

## CP263 44abb6bcad022618aac821cc3cf3a099acec2aa9
Implemented exact montage identity, immutable actual PoseSearchBranchIn / AN_WallRunCheckLedge / traversal blendout timing and deterministic interval-crossing API for original 84/85 only. Reuses existing native root evaluator with explicit X/Z projection gated to 84..87, measured attach lateral limit 3.2 cm (conservative policy, not an AST constant); no new motor, no injected Blueprint events. Added actual asset root/replay automation PWGv3.GP040.VerticalRoot. CP263 deployed PID41480 exit0; previous sources and CP260 DLL in CP263-preimage; new header absent preimage verified. UBT PID43896 exit0, 8/8 108.96s. Single test launched at 18:55:12 approximately, ReMCP session 15200, log cp263-vertical-root.log. **At checkpoint launch recorded, result pending; inspect session and formal Test Completed before claiming PASS.** Never interrupt ongoing UE test or launch overlapping build. 
Live pin CP264-pin.py PID40520:
- Private/Traversal/NativeAstAirSelection.cpp 533c579bf676ce3005e309b8f6c3ac57349a5e4a
- Public/Traversal/NativeAstAirSelection.h c8d3a8f1b820e3eff9c5cc7ee391c020a4c5ed80
- Private/Traversal/NativeRootMotion.cpp d3b3ec3b9fb1089d654051e98833b147f78439a5
- Public/Traversal/VerticalWallProbe.h c6bd698004d547e0e96135d9e2d1813e38f59f4c
All relative Plugins/AST_PWGv3/Source/AST_PWGv3. DLL 75faf474763f5b0252c849b2dfd3a955210725f11a377be84438ec95cdb08993, build log 80eb4fc79ecd11355a0c5c15cd7544a1c22cdab8de34f2c61dc91d680966d980. Game DLL 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000 unchanged. Both protected saves unchanged at 18:55:38.

## Next
C09 actual physical wall start/return or higher ledge; source wall witness and warp target must be exact (canonical face point vs authored foot+60 Z; retain trusted offset/identity, never forge anchor). Need actual owner/ACK/rollback and body inventory clearance, full real input MP and visual. CP263 root test not physical acceptance. C10 NarrowStart tag nodes 896FFC03/305D7293 and Push Center For Spline 0C89C5C6; BeamMovement tag 4285B174 and Push Center For Spline D63F35CA: requires existing authored spline semantics, not generic narrow horizontal geometry. No C10 implementation claim. C11–C22 and prior open acceptance remain. UE/BUILD retained A16; session 15200 may still be active; read before next build.
