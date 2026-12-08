# CP130 — verified scoped result (A12 takeover, 2026-12-08)

DEC-040-015, source HEAD e888dd50619c3d1f4b0f09ad969d4f19355a8a88. Independent A12 read of original local logs, no repeat of completed trial.

- Build: 4/4 actions, 12.92s UBA, 14.10s total, Result: Succeeded. cp130-build.log SHA256 CB3CB781D1C3BBA08B8790A7A2C77CB53B846E700191059B92D56B9F02503F6F.
- UE automation: actual Test Completed Result={Success}, PWGv3.GP040.Vault11PhysicalGate. cp130-vault11-witness.log SHA256 891E164E48F3C0B95B832043A4CCAC8ED021772DF20409CA7A989DBDFB2A67E6. Both original logs retained under D:/0 Sirro/Reports/GP-040-A/.
- Four cases side -1/+1, start 50/75: frozen RootWitness11 pass 4/4, 147/152 intervals and 28/33 holds; physical gate pass 4/4, complete187, 157 frames, 49 held frames; exact replay split105, both segments pass, ring121. Terminal errors 1.251795–1.251841 cm. Witness does not advance solver.
- Local source hashes independently reconfirmed at 10:43:51 Warsaw: NativeVaultMotor32.h 9ff5a6b17b4052f7d8633c99d69a08a030f89c90; NativeAstAirSelection.cpp 23d63b25364a7a784f4d716f0a2eb14a78a17d71. DLL SHA256 00435F0640A7D32C96F0123B006B799C969D666329538E8D12D8C22AC55A27E3. Branch ref before this evidence e888dd50619c3d1f4b0f09ad969d4f19355a8a88.
- PASS_SCOPED only. Frozen witness is not a real scheduled NP action, actual selector/PoseSearch, or gameplay MP. 49/60 = 0.8167s hold remains visual acceptance concern. Startup log also reports CDO POITorch missing /Game/ZL_retroCaves/Meshes/decos/m_deco_cave_torch.m_deco_cave_torch. No asset modification or general clean-start claim.
- Next: live exact three-target dependency/receiver, actual selector at zero proven start, pre-ACK RootWitness11 and per-step inventory using Propose11/Continue11. No new writer, no CP78/NeoStack refusal bypass. Local UE/BUILD/K8C census empty at 10:43:51; explicit slot handoff required before local mutation or runtime.
