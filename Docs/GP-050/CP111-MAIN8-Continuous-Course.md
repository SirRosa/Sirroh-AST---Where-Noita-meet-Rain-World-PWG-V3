# CP111 MAIN8 — physical continuity on canonical course
CP110 failure: native SP x=-788.283386, stopped before 20 cm rise at x=-760.
Trace on canonical Box2D: completed descent at x=-807.632, vx=145, support=7; remaining approach only 47.6 cm, below 55 cm minimum ordinary ascent. No new plan, collision arrest.
Changes: actual static load + riser contact can admit swept bounded recovery; proactive short ascent starts from loaded floor and verifies native support ID, <=40 cm rise, full capsule sweep and reachable anchors. Dense consecutive ascent/bridge landings slow before the next riser; native traction uses static contour survey for close down/up transitions, retaining existing impulse limits. No transform correction or Mover/GASP changes. Existing wire fields unchanged. Changes remain experimental continuousSteps opt-in.
- CP110 exact course corrected test 0/4 (all complete criteria). Intermediate recovery crossed 4/4 but jolts remained; short ascent 1/4 smooth; chained landing braking 2/4; down/up envelope 3/4; bridge exit braking 4/4.
- Final portable canonical course (actual 44 native chain segments), exit 0:
  - phase1 145 cm/s left: x=-1100.68, centers 2/2, max dz=1.427 cm, dvx=14.583 cm/s.
  - phase2 145 right: x=1101.86, centers 4/4, dz=2.409, dvx=14.583.
  - phase3 300 left: x=-1102.93, centers 4/4, dz=2.411, dvx=14.583.
  - phase4 300 right: x=1104.49, centers 4/4, dz=3.444, dvx=14.583.
  - Zero native teleport corrections, all stopped, no jump. This is native scoped acceptance only, not animation or MP.
- Existing terrain regression matrix 36/36, exit 0; ContinuousWalkOwnerTests exit 0 including 32 ascents, 80 cm wall, blocked ceiling, exact replay hash 8704974303172091229 cold delta=0, 5 abort cases, deep drop and jump.
- Source fe60296f78e74c9e1612a0db806839ba5dc6994a; first UBT failed on C4456/C4458 shadowing. Renaming only, commit 56be07d28a9307e1d410c6cabce61ecc3e598c49.
- Launcher CP111 checks 19 source blobs and original save hashes. Analysis adds adjacent native-frame velocity/position delta metrics, CP110 negative-control result 1/2 jolts above 16 cm/s (max 113.6823/186.2377). Native pose corrections are still open; actual SP test required.
