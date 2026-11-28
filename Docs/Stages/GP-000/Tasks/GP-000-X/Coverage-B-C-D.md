# GP-000-X — Coverage B/C/D

> **Aktualny stan: X2 — rzeczywisty eksport częściowy; pełny X pozostaje BLOCKED.** Wyniki X2 na końcu; treść poniżej do separatora to zachowany historyczny X1.

Baseline 20261128-GP000A-01 / ca14293490b0e331a1e52a6b321c9ac983123d85. Źródła żądań: B 13e7ea6a0a095f3ba8f4640132821237e2fc0a91, C 96bf878aa824da007b168399ece46bae21d685c2, D 087e1488bb9a8ffad7cdffd890f780960cab8dca; Report.md i powiązane AST-Contracts/Y-Audit, PWGv2-Map/Visual-AssetInventory, Network-Authority/Persistence-Isolation. Nie zastępuje analizy właścicieli.
Dowód wspólny dla wszystkich wierszy: ExportIndex.md (1001 kandydatów, statyczna zgodność pakietów, nie dowód obecności każdego wymaganego assetu), Isolation-Preflight.md (STOP). Brak fresh graph/CDO/SCS/instance/DT/material, dependency expansion NOT_RUN. Nie utożsamiać heurystycznego indeksu z pokryciem żądań.
| ID | Żądanie | Status / dowód |
|---|---|---|
| D-X01 | Save/load/delete/list, DoesExist, sloty, SaveGame classes, dynamic/absolute paths, platform/cloud i referencje do writerów | BLOCKED, brak świeżego call graph; D statyczne wnioski zachowane |
| D-X02 | AST_GameInstance, AST_StateManager, UI/world picker, inventory i POI LayoutSlot overrides | BLOCKED, brak grafów i effective CDO |
| D-X03 | BP_PWGGameMode, BP_ShaftWorldGameMode, GM/PC Sandbox jeśli referencjonowane, GameMode/PC/Pawn/GameState/PlayerState, BP_SirrohCharacter, SandboxCharacter hierarchia | BLOCKED, brak aktywnych klas i overrides |
| D-X04 | L_MainMenu, L_SirrohGameplay, DefaultLevel, AST showcase, POI workshop/shaft, ShowcaseMap, WorldSettings i Level BP | BLOCKED, brak per-map export |
| D-X05 | ownership/RPC/RepNotify, session/travel, Mover/anim/IK/warp, interaction/damage/melee/state/Parkour/BPI i referenci | BLOCKED, brak BP flags i referencji |
| D-X06 | Mechanizm -UserDir w lokalnym silniku; X/Host/Client rozłączne ścieżki i reparse | STATIC PASS, Isolation-Preflight §UserDir; namespace nie utworzony |
| D-X07 | Faktyczne argv/PID/FPaths::ProjectSavedDir i platform SaveGameSystem, propagacja | BLOCKED; runtime NOT_RUN, brak bezpiecznego startu |
| B-X01 | IMC_Sandbox/IMC_AST, IA i effective mapping/priorities | BLOCKED, brak CDO/grafów |
| B-X02 | BP_PWGGameMode, BP_SirrohCharacter, SandboxCharacter_MoverPlayer_Ragdoll/Player/Base, Capsule, Mover modes/settings, AnimClass, root motion, CDO/SCS/placed | BLOCKED, brak odczytu |
| B-X03 | IK/Chooser/Montage/warp, BPC_ParkourSystem, BPI_ParkourActor, ParkourActor, S_LedgeInfo, AC_TraversalLogic/GASP, beam/narrow, notify i anim consumers | BLOCKED, brak grafów i dependency expansion |
| B-X04 | BPC_Interaction, crate, BPC_MeleeCombat/Inventory/DamageSystem/CoverSystem/StateManager, AST_AI_Component, BP_InteractionActorBase, weapon/projectile/loot/AI assets | BLOCKED, brak aktualnego grafu i referentów |
| B-X05 | pins/links/GUID/literals i dependencies, pełna lista konsumentów | BLOCKED, jedynie zdolności deklarowane w BlueprintAnalyzer header |
| C-X01 | WorldSettings i placed actors L_MainMenu, L_SirrohGameplay, AST Showcase, L_POI_Test_Shaft, L_POI_Test_Pendulum, L_PWG_Shafts, generator/camera/controller CDO i instances, assignments, Pawn/PC/generator auto start/POITestMode | BLOCKED, brak odczytu |
| C-X02 | DT_PWGv2_World/Regions/Biomes/Trees/TerrainTextures/Underground, DT_ShaftModules/Variants, row values | BLOCKED, brak row values |
| C-X03 | UserSurfacePOIs/UndergroundPOIs/DungeonPOIs/UserShaftModules, POI/shaft złącza, published level dependencies, POIKit defaults (kind, both sides, collision, one-way, background) | BLOCKED, brak defaults/referencji |
| C-X04 | ParkourActor Construction Script/BPI, AST/GASP, LevelBlock_Traversable, pushable/pendulum/moving, authored fixture adapter counts | BLOCKED, brak construction/placed, runtime NOT_RUN |
| C-X05 | Materials parent/domain/blend/shading/alpha/UV/normal/emissive/lighting, PP/stencil/exposure i aktywne assignments, PixelBackground/Readability/RawPalette/DepthAtmosphere_PixelVisibility/Legacy/SolidCutaway/Foreground/BackgroundLit/POI image lit | BLOCKED, brak graphs/effective assignments |
| C-X06 | Fire/smoke/Niagara source BP i dependencies | BLOCKED, brak graphs/effective assignments |
| X-Integrity | Manifest A, pakiety i wybrane source/config/writer paths przed/po | PASS statyczny; szczegóły Isolation-Preflight |
Nie można ustalić kompletnej listy realnych object paths/classes z samych nazw plików. Prywatny indeks zawiera tylko rzeczywiste package files i hashe, class/object path unknown. Brakująca rozdzielczość jest jawna, nie tworzymy pozornych rekordów eksportu. E WAITING.


---

## X2 — 2026-11-28 (aktualizacja zastępująca decyzję STOP X1)
Run 20261128-GP000A-01; snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345. Poprzedni raport X1 zachowany historycznie. Prywatne dowody: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/. Surowe grafy, wartości, listy i logi pozostają lokalne.
**D — PARTIAL.** AST_GameInstance graph 15 nodes + CDO, BP_PWGGameMode 3, BP_ShaftWorldGameMode 6, BP_SirrohCharacter 7; BPC_StateManager 1268, BPC_Inventory 2931, BPC_Interaction 935, BPC_DamageSystem 75. Nie znaleziono dokładnego matchu SaveGame/PlayerController/PlayerState/GameState/WorldPicker w wybranym indeksie; mogą być native lub pod inną nazwą; nie dowód braku. 487 bezpośrednich dependency lists, nie domknięcie writer call chains; absolute paths, platform backend, sloty, RPC/ownership/RepNotify, session/travel wymagają audytu D. Map effective overrides/Level BP nieodczytane. Nie uruchomiono SaveGame ani testu sieci.
 
**B — PARTIAL.** BP_SirrohCharacter 10 CDO properties, 24 szablony subobjects; BP_PWGGameMode 17 properties, 2 szablony; 8 SandboxCharacter_Mover matches 5347 nodes; BPC_ParkourSystem 2551 nodes, 33 BP vars; BPI_ParkourActor 6, ParkourActor 2 matches/63, AC_TraversalLogic 408, LevelBlock_Traversable 92, BPC_Interaction 935, BP_Pushable_U_Crate 6, BPC_MeleeCombat 599, BPC_Inventory 2931, BPC_DamageSystem 75, BPC_CoverSystem 739, BPC_StateManager 1268, BP_InteractionActorBase 49. S_LedgeInfo znaleziony, wybrane metadane nie są pełnymi polami struct. 28 IA; IMC_Sandbox 37, IMC_AST 10 mapowań domyślnych, 0 profile overrides; wszystkie akcje i klawisze odczytane. Priorytety i efektywny runtime input, placed overrides, pełne Mover/anim/IK/warp, konsumenci, AI/weapon/loot wymagają analizy. Brak dokładnego AST_AI_Component matchu nie dowodzi braku. 
   
**C — PARTIAL.** DT: PWGv2_World 2 matches/2 rows; Regions 3/18; Biomes 2/20; Trees 2/32; TerrainTextures 1/128; Underground 2/8; ShaftModules 1/20; ShaftVariants 1/4. Zestaw zawiera warianty historyczne, nie jest dowodem aktywnej tabeli. 19 DT, 17 niepustych; 97 World wpisów bez ładowania: WorldSettings, placed actors i Level BP BLOCKED. Wybrane właściwości/inputs 59 materiałów +10 MI, PixelBackground 3, RawPalette 1, DepthAtmosphere 9, Readability 1, SolidCutaway 1, Foreground 1, BackgroundLit 1 (matches); niepełny material graph i active assignments. Niagara 9 systems +8 emitters, wybrane properties, nie pełne grafy. POI/shaft katalogi i złącza/placed overrides nadal niepełne. 
   
Wspólne: użyć export-index-private.json, validation-private.json, imc-index-private.json; SHA w ExportIndex.md. Analizy B/C/D przez właścicieli, nie przez X. Oznaczyć brakujące zakresy, nie przekształcać PASS_SCOPED eksportu w PASS architektury. E nadal WAITING.
