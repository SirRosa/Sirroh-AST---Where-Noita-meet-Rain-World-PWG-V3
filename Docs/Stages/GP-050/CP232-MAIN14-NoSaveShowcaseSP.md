# CP232 — Development no-save and ordinary ShowcaseMap — DEC-050-029

## Implementation

- Opt-in `-SirrohDeveloperNoSave` in Development builds only. Default off; other build configurations ignore it. Existing profile/world reads unchanged. Shared project-owned SirrohNoSave::PermitWrite logs suppression before durable write or delete and returns false. No security/admission/ACL/engine changes.
- PWGv2Generator::SaveWorld is the common native boundary for initial generation, periodic 10s autosave, explicit saves, removal persistence and EndPlay visit save. Existing in-memory CaptureVisit/tree capture stays; suppressed write sets bWorldSaved=false and returns false. Existing debug-session check retained.
- POIGenerator::SaveLayout, UI CreateCharacter, WorldPicker legacy CharacterId migration (transient ID permitted, no durable write) and DeleteWorld protected. Existing reads unchanged. Profile creation cannot report durable success while no-save is active.
- Runtime source search found no ordinary async SaveGame API; isolated GP050 sandbox test writer left untouched, not used. CP232SavePreflight scan PID16704 exit0, 9362 package headers (first 1MiB each), no matched serialized save API references. This is supplementary evidence, not proof of all Blueprint graph reachability. No global interception of arbitrary engine/plugin writes. Manual debug JSON export is not a game save.
- Source-only backups of four touched files verified 4/4. Source commit bb1c920bc0fca1493d420a7ec4e0384470931bc5. Three pre-existing local source files absent from prior remote tree are included to make changes auditable. Final corrective commit 504ed16ee2da17999f9e60ad7a6b50e3d5760a1f restores original non-UTF8 preview-label byte changed by the edit tool; no persistence or gameplay logic changed by that correction.

## Build and actual normal game

- Editor Development build PID34216 exit0 8/8, 119.74s. Native Game Development PID23700 exit0 7/7 35.51s. Actual gameplay used the Editor build of bb1c920b. Editor PID50804 started normally in D:/PWG with explicit no-save flag (confirmed in LogInit command line); ShowcaseMap exact configured asset, GM_Sandbox, one local standalone pawn, normal authored Mover/Ragdoll. Native NeoStack in-engine Enhanced Input action injections; no desktop keyboard/mouse or protected sandbox. Native map/test outputs retained in existing D:/0 Sirro/Reports/NeoStack/NativeRuns.
- First live session: 132.38s actual game time, initial upright visible body and backpack observed at 29.46s. Long idle near burning NPC/igniter led to ragdoll, documented actual images and native fire NPC ignition logs. Subsequent low movement/jump in that state are NOT normal locomotion acceptance. Normal EndPlay confirmed by 20261215-063138-0d0b89fe, no remaining PIE world. Existing DetectionMeter/DetectionHUDS Blueprint warnings observed, not attributed to CP232.
- Changed trial: 20261215-063214-8d79812b, native PID12192 exit0. Immediate ordinary input after possession, walk 163.3005 cm/s, run 372.2620 cm/s, jump z179.3458 vs ground100.1794 and vertical velocity298.1200 cm/s, landed z100.1794, final speed0 at 14.2716s. Both actions and release accepted, no injected state changes. Normal EndPlay completed (no PIE). Four real PNGs examined; first two show body/backpack during walk/run; camera obstruction near wall makes subsequent jump/idle frames inadequate for visual judgment.
- Narrow visual supplement 20261215-063321-adb5109d PID44052 exit0: stationary native jump z187.1538, vertical speed332.4200 cm/s; after landing z100.1794 speed0, normal EndPlay. Two actual PNGs inspected: body/backpack visibly attached in airborne and landing/recovery poses. Initial idle standing visual from first trial, return to zero movement from second/third; no full continuous animation or arbitrary equipped-item matrix claim. No observed CP227 presentation-gate regression in sampled normal SP.
- Automation Sirroh.Persistence.DeveloperNoSavePolicy, native result 20261215-063442-87b8a8a2: 1/1 PASS, errors0 warnings0; validates default off, unrelated flag rejected and explicit Development opt-in. Actual ordinary ShowcaseMap did not emit SIRROH_NO_SAVE suppression markers: writer branches were not forced just to obtain a log. This is static guarded-callsite coverage plus actual ordinary gameplay/save integrity, not a live generated-world autosave or profile-write test.
- No dirty map/content packages (native readback), all sessions ended normally, editor quit via standard native API and LogExit confirms shutdown. No project/save copies, new isolation, ACL changes, or CP231 commandlet replay. 

## Read-only save proof

Before (PID23028), after first (PID36700), after second (PID38324) and after final editor shutdown (PID11348) exact ordinary persistence inventory identical:
- SaveGames/PWGv2_asd.sav SHA256 e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68
- SaveGames/SirrohCharacter.sav SHA256 7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513
- ShowcaseMap SHA256 bd46b1c5e5e349f849400651af913aafa92a5604f7e049001394f929dc5e19d8 unchanged.
No new save in inspected roots. 

## Status

PASS_SCOPED for actual ordinary ShowcaseMap compatibility and no-save policy/ordinary data preservation. The final encoding-only source correction restores pre-existing behavior; incremental Editor rebuild attempt PID32216 stopped BEFORE compilation on real K8CI PID23988. Rebuild of final encoding-only correction pending free slot; no runtime claim for that exact rebuilt binary. J2–J4 and R4 remain separately open; CP199, CP227, CP229 and CP230 unchanged. No general GP050 release acceptance.
