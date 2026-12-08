# CP148 — CP146 native PASS; CP147 actual MP 256/5 incomplete AP terminal

Date: 2026-12-08, GP-040-A13, DEC-040-016. Native source eda19109563fbe6ea8f4c314cc65986af790fdc7; runner/pins checkpoint e3cad7c5eec0faf3d1daa588d19f53684cbfd436. Local CP146 deployed, all 32 scoped source pins match. CP144 backup retained. No source modifications in CP147/148.

## Native
UBT 5/5, exit 0, 56.18s. DLL 4b44fa12338145a1d6c83161d9957ffb76a8f13d755627111b3627228a8d724c. Vault11PhysicalGate 8/8 actual physical + frozen witness + exact replay, 136–139 frames, 53 retimed, 3–4 holds, max error .025153 cm; no deny in test event block. Native log SHA256 84e0c8960cd2606e9e713eb51124f7353a2282b324f04f67ae3895276c549407. CP146 restored landing without weakening criteria.

## Actual MP
Run CP147-VAULT11-MP-256-R01, PID37216 exit2, 204.893s; host36536/client37668 exit0, no faults, saves/inputs unchanged, slotReleased=true. Full result FAIL_RUNTIME, timeout GP040_AST_AP_STEP; no terminal active=0 AP command, not accepted as MP PASS.
- Initial terrain TX1 9129/9129 bytes, 10.515s, aligned frame627, raw 2099220 wire4627 codec2. Catalogue 14 entries per member, strict exact native revision assertions passed.
- Real AP-origin input, player257; actual chooser selected type11 at tick778, pose_start=.033333; side=-1, start808 (host+AP both), host terminal943 active=0 clip1.766667 x339.974 z115.996 support77.
- Host and AP converged grounded, x339.9739685058594 vs 339.97216796875, z115.9932861328125 vs115.99564361572266; distance ~.00297cm. Authority samples clip strictly increasing, no long plateau observed (sparse samples cannot bound exact live hold). No teleport claim.
- Client active prediction through 939 (visual clip1.725), last logged AP_STEP frame931 active1. Client archive own2 frame935 then950, reconcile mismatch predicted937 received950, after host terminal943. Client visual clear tick939, layer clear state0. Source Runtime32.inl:6285–6298 logs terminal even outside cadence but only after Replica->Advance with Input.traversal. PrepareLocalCatch: if restored member already inactive and no start, ordinary input, no terminal traversal command. Observations consistent with authority correction skipping predicted terminal; not definitive proof why AP missed frame943 or whether earlier PrepareLocalCatch/Advance refused. CP142 had actual active=0 AP frame1021 forward and resim, so terminal requirement remains. Do not equate visual clear with native AP terminal.
- Client capture sparse: 3 frames (809,822,882) vs host13 (808–932). Client archive map 1.4–1.5ms and archive20.8–21.4ms; host archive19.2–23.4ms. Capture cost may contribute to lag; not proven causal. Client has IK_REFUSED warning; W40-5 remains unaccepted.

## Actual visual review
Viewed losslessly re-packed original host frames 828,848,859,880,891,911,932; client 809,822,882. Host shows distinct approach/lift, tuck over obstacle, descent and upright recovery, not old long stationary sliding pose at sampled times. Client approach/lift/after obstacle poses correspond to host; no client terminal image. Host visual improvement scoped; full bilateral continuous visual acceptance pending. Original images unchanged.
Original SHA256: host 848 433dc80a4f8042adc925735ca3cdd4f118c8c650968acd4f20462aacbf1c231a; host880 295479ff9a716faa1dc3fa9a5b7b6c775db7c6a8fbc1f950306c0ca252eab7ca; host932 14741e6cdbc617155be4d03e3e9b95ed6bb7ebac93ef200472cfa03b1adf00d2; client882 a29a9ed41a9e7ae74101d14515a69ef14e10080eaa7d7aa47ad9417f16ae3acc.

## Evidence and continuation
Local D:/0 Sirro/Reports/GP-040-A/CP147-VAULT11-MP-256-R01/
runtime-result.json SHA256 d4a285171a8bb7634ed667f0d28f23de1603dce6ea2754c2b70d144e54904085
host-UE.log SHA256 1b49e2278695c001258bc3880e75e75ab213aeecf13b208cfe218cc18ed744af
client-UE.log SHA256 4c27dfa4a9a1b6399a74d7080480b81eee86081741a66ab3f2bf6c68e347602f
Next: targeted read-only/diagnostic CP149 to distinguish AP PrepareLocalCatch/Advance refusal versus legitimate snapshot skipping terminal. Add bounded sequence-scoped diagnostic if necessary, not synthetic terminal or weaker threshold. Investigate capture overhead; use existing safe approved runner and distinct output names; test actual 256/5 AP native terminal plus both sides; then 128/10, other direction/host origin, denial/fallback. No further variant acceptance until evidence. No CP78/NeoStack bypass. No Mover/GASP/native collision modifications. UE/BUILD/D:/PWG reserved to A13, no active runtime after R01. K8C remains expired.
