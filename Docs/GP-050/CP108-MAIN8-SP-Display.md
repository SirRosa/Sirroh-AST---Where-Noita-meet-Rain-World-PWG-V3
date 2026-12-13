# GP-050 CP108 — operator SP startup repair

2026-12-13. MAIN8, DEC-050-015. Source commit e3687bbe6007d5cac3ca769dde1ec334d8d43e8c.

## CP107 observed failure (not a locomotion verdict)
Run 20261213-GP050-SP-CP107-aac4121809a5, standalone PID 37740, user-operated F9. Native writer accepted; canonical 128/10 course had 256 added cells and 44 colliders. J1 authority receipt at frame 1/15/30 had interactive=0. First captured PPM at requested=captured=1643, submitted=1642: all 15 median sample colors (0,0,0); 921021/921600 pixels black. Capture frame blocked 14.89 s. J1 denied presentation_or_owner_timeout after 15 s, requested exit 43; launcher process exit 0. No continuous-step render frame/contact/readback. Original saves unchanged. Log SHA256 3acc14fd11d7863018d3b5b72e8c7a4ca3ddebe2a43ee5fa2732544267c35bc0.

## Repair
- Only isolated standalone course: existing Unlit diagnostic, wait until at least four frame-counter increments after visibility submission, existing asynchronous SDR capture, bounded first-display budget 60 s. Legacy/no-durability scope checked. Default 15 s, all ordinary display/pixel/owner/physics checks unchanged. No fake screenshot, no forced gameplay release.
- Existing actual render receipt remains mandatory; async rejection retries through the ordinary capture path. Black capture stays rejected. Cause of black output not proven beyond observed image; Unlit and cold-render allowance are candidate fixes. No change to movement/animations or other project systems.
- Launcher CP108 explicitly separates writer/F9 readiness from actual J1 interactive and accepted tx1 viewport. Logs actual engine requested exits even if OS exit is zero; fault remains fault. Fresh isolated evidence directory, no automated input/launch by assistant, F5/persistence disabled. Heavy SP and MP remain operator tests.

## Verified
- UBT AST_V1_18Editor Win64 Development exit 0, Result: Succeeded, elapsed 105.80 s (10 actions). Installed build plugin SHA256 70f666d834fd6b5927ea7bde3a8b15300730d811b553685c31c4fd9faf5c1151; game SHA256 6d7830b92dd23a7e51a8e9cfe572832ed7ec557462af61a036bf2ef2b2ab3cb4; UBT log SHA256 65e185ef22cc99a55739a0e3622192174cbecb555eefc93749eab27bacef7ae8.
- MSVC C++20 Tools/GP-050/StepCourseViewportTests.cpp against actual failed CP107 PPM: exit 0. actual_black_rejected=15/15 stale_rejected=2 valid_retry=1 padded_sdr=1 corrupted_terrain_rejected=1. Positive/negative controls synthetic, not evidence of live rendering.
- Read-only launcher preflight: 11 source pins, build hash, module IDs, original saves, free space and conflict list verified; no concurrent game/build at preflight. Backup of touched source files and prior binaries/manifests in Docs/Backups/GP050-MAIN8-CP108 (no PDB).
- Runtime CP108 NOT_RUN. SP locomotion and MP remain NOT_RUN.

## Next operator action
Run D:/PWG/START-STEP-COURSE-SP.cmd. Wait for Writer ready, F9 once, then wait for COURSE INTERACTIVE (actual pixel/owner acceptance). Walk both directions over 10/20/30/40 cm course and dense contour, then run. No jump or F10. Close normally. MAIN8 reads actual logs during operator test.
