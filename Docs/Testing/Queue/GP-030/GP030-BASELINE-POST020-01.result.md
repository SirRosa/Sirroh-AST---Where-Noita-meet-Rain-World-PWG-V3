# GP030-BASELINE-POST020-01 — Tester 04 / FINAL scoped

DEC-034: 0e9f8036a22a18ea303f3030e5dc56c84a08e34e. 2026-12-06, approximately 09:14–09:25 CET.
**Verdict: KEEP core; MP qualification remains BLOCKED, not a functional FAIL.** No basis in this trial for scrapping the existing field/contour/publication/render implementation. This is not completion of GP-030.

## Exact deployed baseline

- main 9bf663f116c292902809f3dc11f6619d1d4f3446; INT25 build f7c1220de7d91f7dd6c45e2915d57772bd7aab91.
- D:/PWGT/INT01/INT25-PWG-deployment.json SHA256 c457235bc42a7cc4fd02b3223d944c97742d98ed6abe5e807400ad18c3e5e604; build-result-int25-PWG.json SHA256 873e30b608c72c981b5fb17fc415448fa7d0f63447b078f9bbbb0f3604081706.
- Actual game DLL 4465e80f27ebc61bcc4ebf762d7138665834fbf2df10da499d4fd8554d646000; plugin DLL 812522c383abc49ac227600984b57341ca78b45c222b3783cda8a402f078b9a8.
- 124/124 manifest inputs and 19/19 WorldField files matched deployed baseline/main; protected saves 2/2 unchanged. Rechecked after tests 09:24:49.614809.
- Current map SHA256 5288fab9e13b4e508534fb7f0905d3683ef5cd42464d318edf1be811dd062a36; uproject aaa5be7814ab24de85e659666d05e33a02d45c48ff3a132ffade9c9703c1ef60.
- No production source/config/asset edits, DLL overlay, UE rebuild or GP-020 suite. Only disposable test files and isolated evidence. No system disk staging.

## Results

| Area | Result | Scope |
|---|---|---|
| Field/address/material/contour/deterministic order/publication | PASS_SCOPED | Actual FoundationTests 24515/24515 against current headers |
| Consumer prepare/commit/stale receipts | PASS_SCOPED | Actual ConsumerTests 85/85 against current headers |
| Native A3 terrain, derive, seam edit, rebase, retire/reload, resource cleanup | PASS_SCOPED | Unreal SP, 45 PASS, FINAL PASS, exit 0 |
| Rendered seam edit and unaffected control regions | PASS_SCOPED | Real PNG pixels before/after, reloaded |
| Ordinary legacy J3 MP crossing/collision/replication/removal/fall/peer support | NOT_RUN | Device-policy refusal of controller qualification; no MP launch |
| Full F5 durability / traversal C / F6 performance | NOT_RUN | Historical offline packages and earlier scoped evidence are not current native acceptance |

Portable executables built only for tests (MSVC 14.44, C++17, /W4 /WX /permissive-, current D:/PWG Public include). Source test blobs from 3e32537a4d4ea06cbeb6b6143121d7a89363024c: Foundation ec0ee83e6d76129c3343c2191ee3602f6fefc365, Consumer e5909696a56edf687226df8439b5fca26672e31e. Both copied byte-exact. Session 32608 exit 0, actual output PASS 24515 checks / PASS 85 consumer checks. Evidence D:/PWG-TestResults/GP-030/GP030-BASELINE-POST020-01-offline; executable SHA256 Foundation e4838c395575e41cb1c20155d0e1065bd3b0234424eaf0066394353b7c256c0b; Consumer 7dc625c25837e95fcc7499c3750b8b05f077005bb762eebea198c287533c8f15.

Native A3 PID33392, runtime 92.019s, terminal exit 0. Existing standalone A3 route /Engine/Maps/Entry?game=/Script/AST_PWGv3.PWGv3TerrainA3GameMode, -GP030A3, -GP030A3ExpectedSaved, isolated -UserDir, D3D12 RenderOffscreen 1280x720. Existing build only. UserDir D:/PWG/Saved/ChatGPT/PWGv3/GP-030/20261206-T04-POST020-A3/GameUser. 12 request/load pairs, adjacent chunks, derive, initial submit, seam edit, stale-root refusal, rebuild, rebase, negative staging/GC, valid resources survive, halo retirement refusal, drop derived, modeled receipt, retire, reload, teardown, FINAL PASS at 09:21:40.918. Modeled receipt is not F5 durability; no pawn/collision in this fixture. Zero ensure/fatal/assertion or FAIL in log. Five actual 1280x720 PNGs, not merely render-submit assertions. 7x7 pixel patch at world x=-10,z=40 changed RGB mean (209.27,197.59,180) -> (57.57,135,207); x=+10 same transition (209.16,197.59,180) -> (57.51,135,207). Controls x=+-50 retained terrain. x=-150 retired to background and restored on reload. Edited vs reloaded full-frame MAE per channel 0.12000434/0.11481554/0.11999023. Numeric pixel inspection, not claim of human visual review. Frame-time/memory performance not measured.

Copied 6/6 evidence files with SHA256 readback to D:/PWG-TestResults/GP-030/GP030-BASELINE-POST020-01-A3:
- game-ue.log 6ed4c13c7a9ce20d554bcbfd03299fce9e180444f80cea9c087fc6610e2c733e
- 01-initial.png 87813a49f47810da92f09caeef3bdf45f4d426ec568155c36919968b4bd5b02e
- 02-edited.png 611cefedbe84ca887d05fc8855972586ac1d2e1927d27009378f79d56eb24362
- 03-rebase.png 4eb2d66edc6bc7ffe429e378c7db9bdadb5534a1359bd31963f99a05c4e31b3d
- 04-retired.png 23ffef5bf238f78ee8a3dfc154dbe65f692d0107629bf9900da6573e544d6834
- 05-reloaded.png 4e4dd48be149ff9a48313ed9aab862e6fc6c2032c8ba227c5603d1962bd6e6af

## MP limitation and next decision

The current native legacy J3 terrain route is present in Runtime32.inl (PrepareJoint, non-attached fixture, INTTerrainCatchPilot, ordinary J3RemovalGate); it is distinct from attached Pendulum. Historical INT16 and INT25 attached results provide context, not a fresh ordinary-seam PASS. Existing INT16 runner pinned old build; INT25 cache runner attached-only. Prepared test-only variant D:/PWGT/GP030-baseline-post020-01.py (24467 bytes, SHA256 bc59a1d0bbd024637bba8207d7c4e394bc396108a627c611b483b44d1471598f), retaining current manifest admission and historic terrain scenario; syntax/safety qualification command refused by ReMCP device policy. No retry, bypass or execution of unqualified variant. No actual MP process or evidence root created. This is a test orchestration blocker, not a demonstrated game defect. Independent existing A3 route executed normally. No repairs made.

Compared with A2 final, eight public headers unchanged, four changed, one added. Private J1 renderer pair and A3 header unchanged; A3 cpp and preview pair changed. Historical F6 headers absent from current WorldField, F5/traversal packages not proven integrated. Preserve proven core; qualify current ordinary J3 MP via supported admitted runner before deciding on targeted integration repairs. Do not spend Astra limit rebuilding the proven core merely because MP is untested. No final architectural conclusion on F5/traversal/F6.

## RELEASE

Fresh process census 09:24:52.5166067 exit0 PROC0; slot released. Before/after free D: 297643298816 / 297633042432 bytes. Source/build/save invariants intact. No overlay rollback necessary; isolated A3 evidence retained and copied. Queue HEAD checked 9aab2930f8b12b815aa766dc1b14b1180e3b6f33 before result. FINAL scoped result; MP NOT_RUN, no claim of complete acceptance.
