# CP110 MAIN8 — autonomous native SP course
DEC-050-015; Paweł authorized independent game testing. No manual operator gate.
- Native input via scoped standalone PlayerController PreProcessInput and FInputKeyEventArgs::CreateSimulated, ordinary EnhancedInput mapping and existing F9 gate. No desktop automation, save modification or Mover edits.
- Source 89b050f629b0385bd6fac6e31b306929a679842b; Win64 Development Editor UBT exit 0, 15 actions, 100.18 s. Plugin SHA256 0bdaf52595ec8222fc2ef7f4212244b7a0a83c3f17d557784fedb439f832db3f; game SHA256 9b0a700fca977a0533d9112348563ffeca915e3342536d1df84d33f4c6a2503d.
- Launcher and analyser df2eba9555bf2bbcc139a142b1677e7617481854; 16 source pins, build receipt and original saves checked. Actual launcher --auto accepted empty conflicts at 19:13:38 local, child PID 41392; evidence D:/PWG/Saved/ChatGPT/PWGv3/GP-010/20261213-GP050-SP-CP110-de6f8bff0dcf/GP-010-B/roles/standalone/1.
- K2CI conflict previously confirmed by 2–3 active processes and insufficient available physical RAM for simultaneous Unreal. Did not interrupt K2CI.

## New independent negative regression
StepCourseRouteTests.cpp uses the exact canonical 44 contour runs reconstructed in the native Box2D owner. First compile attempt failed due /MT versus library CRT, corrected /MD. Actual run exit 1:
```
GP050_CANONICAL_ROUTE FAIL phase=1 start=-400.00 end=-1100.18 speed=145 peak=145.16 ticks=302 centers=2/2 plans=100 air=85 dz=1.300 dvx=76.516 maxVz=78.10 noCorrection=1 stopped=1
GP050_CANONICAL_ROUTE FAIL phase=2 start=-1114.91 end=-788.28 speed=145 peak=145.15 ticks=2100 centers=1/4 plans=68 air=60 dz=0.729 dvx=126.902 maxVz=43.86 noCorrection=1 stopped=1
GP050_CANONICAL_ROUTE PASS_SCOPED phase=3 start=-788.29 end=-1103.97 speed=300 peak=240.08 ticks=87 centers=1/4 plans=39 air=33 dz=1.217 dvx=14.583 maxVz=73.02 noCorrection=1 stopped=1
GP050_CANONICAL_ROUTE FAIL phase=4 start=-1140.41 end=-788.28 speed=300 peak=291.13 ticks=2100 centers=1/4 plans=40 air=48 dz=1.219 dvx=262.325 maxVz=79.41 noCorrection=1 stopped=1
GP050_CANONICAL_COURSE_ROUTE 1/4
```
Phase 3 was a partial route, not a full pass. Test reporting now requires previous route completion and dynamic expected centers; added narrow phase-2 approach trace, not yet rebuilt. The -788.28 cm stop reproduces actual CP108 UE log x=-788.283264. Next rise is at -760 cm (20 cm). Candidate mechanism: descent completion/short landing reduces available 55 cm ascent lookahead; acquireNotch presently requires opposing loaded corners rather than a single riser and floor. This is a hypothesis pending approach trace and candidate regression, not a proven fix. Do not reduce geometry/reach/contact validation or teleport. CP109 visual continuity and final contacts are not yet accepted. MP remains open.
