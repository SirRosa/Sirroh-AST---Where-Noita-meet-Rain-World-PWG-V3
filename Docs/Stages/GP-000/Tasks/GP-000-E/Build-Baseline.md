# GP-000-E — Build-Baseline
Run 20261128-GP000A-01; E1; 2026-11-28 UTC. Snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345, CompatibleCL 55116800, ++UE5+Release-5.8. E jest wykonawcą, nie Dyrygentem.

## Build — PASS
Preflight: brak UE/UBT/cudzej sesji; 511/511 SHA zgodne z A (Source, Config, uproject, wybrane mapy i plugin Source), manifest SHA zgodny, free 171299057664 B. Właściwy Build.bat z D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Build/BatchFiles, target AST_V1_18Editor Win64 Development, oryginalny projekt. Bez klonu, zmian Source/Config/BP/map/silnika/backupu.
1. build_e.py: wrapper PID 22808, exit 1, błąd cytowania cmd, UBT nie wystartował.
2. build_e2.py: wrapper 14256, cmd 4504, UBT exit 6 OtherCompilationError, 194 akcje, 36.94 s. C2953/C2976 SelectIntPointerType, C2011 FGenericPlatformTypes i fatal C1189 PLATFORM_32BITS. Nagłówki z D:/Sirro/UE... oraz D:/0 Sirro/UE...; istnieją obie ścieżki. XGE bez aktywnej licencji. Nie zmieniono silnika.
3. build_e3.py: wrapper 10720, cmd 25956. Zachowano aktywny SharedPCH.UnrealEd.Project.ValApi.ValExpApi.Cpp20.InclOrderUnreal5_6.h.pch pod nazwą .pch.gp000e-stale obok w Intermediate/Build/Win64/x64/AST_V1_18Editor/Development/UnrealEd; 2601910184 B, SHA256 9542f3b50a5d25b09558297c6164c35f02e91addb270b842e935987246b8d303. UBT odtworzył PCH, konflikt nie powrócił. Wynik Succeeded, exit 0, 209 akcji, 352.17 s (local executor 350.92 s); wrapper 14:21:50.768–14:27:52.593 UTC. Ostrzeżenia C4305/C5038, bez fatal. Polecenie:
```text
"<UE>/Engine/Build/BatchFiles/Build.bat" AST_V1_18Editor Win64 Development -Project="<R>/AST_V1_18.uproject" -WaitMutex -NoHotReloadFromIDE -NoXGE -NoUBA -Log="<E>/UBT3.log"
```
UBT raportuje Unreal Build Accelerator local executor mimo -NoUBA; akcje oznaczone [NoUba]. Nie twierdzimy, że zmieniono kod ani że wykonano clean engine rebuild.

| Artefakt po buildzie (Binaries/Win64) | SHA256 |
|---|---|
| AST_V1_18Editor.target | e376fc3e38cbace29dc9865f8c20a6ebd40ecdd82bd202d16dfbe7a9321bb883 |
| UnrealEditor-AST_V1_18.dll | cc3c82e526b84c24534a55d4ecaca0719b6c26f85b4ad8bf00fdbdd2f1530364 |
| UnrealEditor-Sirroh_Reimagineg_v3.dll | 6c481e4fda3eedac4435c18d2a25208c664172db5eaca290ca385881faa9406c |
| UnrealEditor.modules | d0ad200ed8e877d0de0c7adb375174f3eff8268e93855931d8736f5f9aa51db8 |

Build before/after: 3 production saves, 2341 writers unchanged, 9896 przed buildem chronionych wpisów metadata (zmiany expected binaries wyłączone z porównania; po buildzie 9903); nonbinary metadata unchanged. Nie twierdzimy, że rehash wszystkich pakietów wykonano. Wszystkie 511 wskazanych SHA ponownie zgodne po końcu gry. Po zwolnieniu slotu jeden path delta — Report.md, bez samodzielnego restore.

## Dowody prywatne
E = Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-E/ w R. Wszystkie raw wyłącznie tam.
- build3-result-private.json b78cc8e9a04a5e82bb9a0daa715116e1c3a2418c49781fb41a9a05dbd806d737
- build3-stdout.log e10e12ffbd3b308b26c437d695c0d65614dbb7e6ab93931a2e542b0e64d1f8ad
- UBT3.log 239a0bbff871f36511702a9ced4e99eb6e9e2040d4f07e0dce3ac6965d6eec5d
- build3-before-private.json, build3-after-private.json, pch_diag.py, build_e*.py i logi poprzednich prób.

## E2 — reuse PASS (2026-11-28)
Bez ponownej kompilacji: UE 5.8.1 CL 56057345, 511/511 wybranych źródeł/config/map i manifest zgodne, oba DLL, receipt i modules identyczne z powyższą tabelą przed i po E2. Brak cudzej sesji przed startem. Akceptowany przez Dyrygenta stan metadata E2: jedyna różnica od A to ścieżka Meadow_Blocks_Texture_—_Still_ALIVE.uasset, U+2014, 202195 B, SHA256 9a324ebfbb8d6c8d702375509b4e424f972852fbdddef048602603d6e6241e47. Nie zmieniano nazwy ani A manifestu. Brak trafienia dokładnej nazwy tekstury w logach SP1/SP2/MPHost/MPClient; rzeczywiste mapy świata i fixture załadowane, widoczny render surface/cave. Nie dowodzi to poprawności każdej referencji tekstury. Po zamknięciu procesów ponownie 3/3 save, 2341/2341 writer SHA, 9903 metadata identyczne z zaakceptowanym E2 baseline, cztery artefakty build SHA zgodne. E1 D15 FAIL historyczny nie został anulowany. E2 D15 PASS scoped (nie kernel I/O, nie potwierdzono sync Drive).
Dowód E/E2/final-evidence-E2-private.json SHA256 ad062ab8282b575c4e5ae8d2827b53a6430b899735f44281bd3f3c23dff337c9, 111 indeksowanych plików prywatnych, w tym 4 kopie końcowych izolowanych save.
