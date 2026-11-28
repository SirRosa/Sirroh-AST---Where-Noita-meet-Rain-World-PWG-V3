# GP-000-X — Coverage B/C/D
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
