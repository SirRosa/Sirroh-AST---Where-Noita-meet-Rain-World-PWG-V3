# GP-000-A — Inventory
Run: 20261128-GP000A-01 | 2026-11-28 12:57:52–13:00:01 UTC (manifest) | audyt statyczny; oryginalny projekt, nie backup.
Main dokumentacji: ee1a098aa487b10829aef2910dae4c3c223f1435. Referencja World & Sword: ccc413db2d58846c513d8045dbc4329bf3a320c4. Snapshot: ca14293490b0e331a1e52a6b321c9ac983123d85.
## Środowisko i istniejący build
- Projekt: `D:\0 Sirro\Unreal Projects\AST_V1_18\AST_V1_18.uproject` (EngineAssociation 5.8, FileVersion 3); katalog nie ma .git. Repo v3 jest publicznym repo kodu/dokumentacji, nie lokalnym repo roboczym gry. Nie inicjalizowano git w root.
- UE: `D:\0 Sirro\UE 5.8.1\UE_5.8`; Build.version 5.8.1, CL 56057345, CompatibleCL 55116800, ++UE5+Release-5.8. UBT DLL w Engine/Binaries/DotNET/UnrealBuildTool; Build.bat w Engine/Build/BatchFiles; UnrealEditor.exe w Engine/Binaries/Win64 — istnieją.
- Target: AST_V1_18Editor Win64 Development x64; receipt BuildId 55116800, `UnrealEditor.modules` BuildId 55116800. Receipt z 11:05:07 UTC, nie wykonano nowego builda. Ostatni dostępny UBT Log.txt z 11:05:08 UTC: Result: Succeeded, 12.39 s, MSVC 14.44.35228 (folder 14.44.35207), SDK 10.0.22621.0. To wynik historyczny, nie dowód aktualnej kompilacji.
- VS znaleziony przez vswhere: D:\Sirro\Programy\VS; cl.exe: VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe. SDK: C:\Program Files (x86)\Windows Kits\10; katalogi Include i Lib 10.0.22621.0 istnieją. Git 2.56.0.windows.3; Python 3.11. Git dostępny również z lokalnego terminala. 
- AMD Ryzen 7 5800H, 8C/16T; RAM 29 909 643 264 B (27.85 GiB widoczne w Win32_ComputerSystem); RTX 3060 Laptop GPU, 6144 MiB VRAM (nvidia-smi, sterownik 591.59); zintegrowane Radeon Graphics. Win32_VideoController zaniża VRAM — nie używać jego AdapterRAM jako źródła VRAM NVIDIA.
- Dyski w chwili inwentaryzacji: C 268581896192 B / wolne 36050608128 B; D 755025145856 B / wolne 170849255424 B; G 107374182400 B / wolne 34248077312 B. G nie zweryfikowano jako fizyczny dysk. Brak wykrytych procesów UnrealEditor, UnrealEditor-Cmd, UnrealBuildTool, MSBuild, cl przed/po; brak okna UE w list_windows. Nie zamykano ani nie sterowano żadnym oknem.
- ReMCP: Windows x64, runtime/agent 0.2.273, 79 narzędzi, limit pojedynczego odczytu 4000 linii, maxOutputBytes 2 MiB, maxWriteBytes 8 MiB, maxConcurrentConnections 1; guardrails enabled. Terminal/odczyt/list_windows/identyfikacja PID PASS. Monitor 1920x1080, 96 DPI. read_image zwróciło metadane PNG; read_binary zwróciło rzeczywisty nagłówek PNG (1024x1024). Nie zweryfikowano rzeczywistej klatki UE ani sterowania; keyboard/pointer/screenshot_region dostępne w katalogu narzędzi, E testuje wejścia na odizolowanej sesji.
## Moduły, reguły i zależności
AST_V1_18 (Runtime), Sirroh_Reimagineg_v3 (Runtime, AdditionalDependencies Engine). Game/Editor Target.cs: V7, obydwa moduły. AST_V1_18 public Core, CoreUObject, Engine, InputCore. Sirroh_Reimagineg_v3 public Core, CoreUObject, Engine, DeveloperSettings, InputCore, EnhancedInput, ProceduralMeshComponent, AssetRegistry, Mover, MeshDescription, StaticMeshDescription, MeshConversion, ControlRig, RigVM, SlateCore, Niagara, ASTFireRuntime; private Json, JsonUtilities, Slate, UMG, AnimationCore, DragonIKPlugin, GameplayTags, PhysicsCore, PhysicsControl, Chooser, AIModule, NavigationSystem, MotionWarping, RHI; w Editor dodatkowo UnrealEd, Kismet, KismetCompiler, BlueprintGraph. Pełne Build.cs/Target.cs w snapshot. 94 dopasowania dziedziczenia klas/struktur w 72 nagłówkach (regex, nie refleksja UE/UHT; nie jest to pełna lista typów UCLASS). Pełny indeks prywatny.
Główne obszary własnego kodu: Character, Combat, Debug, Items, POI, PWG, Placeholder, Procedural_World_Generator, Sword, UI. Plugin ASTFireRuntime ma moduły ASTFireRuntime Runtime oraz ASTFireEditor Editor; zależy od Niagara i ProceduralMeshComponent. ASTCharacterFireBounce ma moduł runtime. Uwaga: .modules zawiera również GameAnimationSample i MigrationAudit, nie są zadeklarowane jako moduły .uproject; ich aktualne wykorzystanie niepotwierdzone. Nie usuwać.
## Pluginy
W .uproject jawnie Enabled=true: ModelingToolsEditorMode (Editor), AnimationWarping, RigLogic, LiveLink, LiveLinkControlRig, PoseSearch, AnimationLocomotionLibrary, MotionWarping, HairStrands, Chooser, Mover, NetworkPrediction, ChaosMover, AnimationLayering, MoverExamples, MovieSceneAnimMixer, DrawDebugLibrary, SmartObjects, Locomotor, CurveExpression, GameplayInteractions, DragonIKPlugin, PhysicsControl, ProceduralMeshComponent, ASTFireRuntime, ASTCharacterFireBounce, LudusAI. Jawnie wyłączone: Fab i Aura. Nie utożsamiać braku wpisu z wyłączeniem. Odczytano deskryptory engine/project i zależności bez uruchamiania UE. DrawDebugLibrary ma trailing comma, ścisły parser JSON zgłosił błąd, ręczny odczyt potwierdził Runtime + RigVM; nie naprawiano deskryptora silnika.
Historyczny log uruchomienia projektu 2026-11-28 11:26:16 UTC: 281 engine pluginów i wszystkie 13 poniższych project pluginów zamontowane. Receipt 293 BuildPlugins. To historyczne obserwacje, nie nowy resolve pluginów. Szczegółowa lista nazw i bezpośrednich zależności w inventory-private.json i supplement-private.json; projekt może korzystać także z przechodnich zależności (Mover → NetworkPrediction/MotionWarping/PoseSearch/Water/ChaosVD; PoseSearch → AnimationWarping/BlendStack/Chooser/GameplayInsights/MotionWarping/RigVM).
| Project plugin | Wersja | Pochodzenie / ograniczenie |
|---|---|---|
| ASTFireRuntime | 0.2 | projektowy, własne źródła w snapshot |
| ASTCharacterFireBounce | 0.1 | projektowy, własne źródła w snapshot |
| AST_CoverSystem | 1.07 | MakeARealOne, content-only |
| AST_DamageSystem | 1.02 | MakeARealOne, content-only |
| AST_InteractionSystem | 1.10 | MakeARealOne, content-only |
| AST_InventorySystem | 1.16 | MakeARealOne, content-only |
| AST_MeleeCombatSystem | 1.02 | MakeARealOne, content-only |
| AST_NPCSystem | 1.02 | MakeARealOne, content-only |
| AST_ParkourSystem | 1.17 | MakeARealOne, content-only |
| AST_StateManager | 1.22 | MakeARealOne, content-only |
| BlueprintAnalyzer | 1.1.3 | keemminxu, moduł Editor Win64, źródła i binaria lokalnie |
| DragonIKPlugin | 2.7.9 | Eternal Monke Games, Runtime + UncookedOnly; marketplace |
| GASPALS | 1.0 | import props, prawa do redystrybucji niepotwierdzone |
Żaden z 13 folderów pluginów nie ma top-level LICENSE/NOTICE/README według sprawdzonego wzorca. Autor deskryptora nie jest dowodem licencji. Nie publikować third-party source, pluginów, engine, assetów; prawa do nich nie zostały potwierdzone. Wszystkie pozostają w oryginale. Third-party engine plugins w tym marketplace LudusAI/Aura pozostają w instalacji UE; nie kopiowano.
## Mapy, assety, GameMode, zapis i BP
- 117 .umap w Content i Plugins; dokładne ścieżki, hashe i rozmiary w prywatnym manifest.json i listy w inventory-private.json. Istotne własne mapy: Content/Levels/{DefaultLevel,DefaultLevel-Backup,L_MainMenu,L_SirrohGameplay}.umap; Content/POIKit/{L_AST_Showcase_PWG,L_POI_Workshop_AST,L_PWG_Shafts,L_ShaftWorkshop}.umap. Nie zmieniano żadnej mapy.
- DefaultEngine.ini: GameDefaultMap i EditorStartupMap = /AST_StateManager/Maps/ShowcaseMap.ShowcaseMap; GameInstanceClass = /AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C. SirrohUISubsystem.cpp przełącza L_MainMenu i L_SirrohGameplay. Nie znaleziono jawnego GlobalDefaultGameMode w odczytanych config map entries.
- APWGGameMode: DefaultPawnClass=nullptr, GeneratorClass=APWGv2Generator, konfigurowalny PlayerPawnClass (EditDefaultsOnly); StartGameAfterCharacterCreation nie uruchomi gry bez tej klasy. APOIWorkshopGameMode: APWGPlayerController, /Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C, dodaje UPWGSidescrollerInputComponent i przypisuje Mover InputProducer. BP_ShaftWorldGameMode.uasset i BP_SirrohCharacter.uasset istnieją. Faktyczne przypisania GameMode/Pawn/controller w poszczególnych mapach/BP wymagają eksportu WorldSettings i CDO — NOT_RUN, nie wywnioskowano ich z nazw plików.
- 291 kandydatów BP wg nazw w prywatnym inventory-extra-private.json. BlueprintAnalyzer 1.1.3 jest zainstalowany (źródła 7 plików, binaria obecne, historycznie zamontowany). Istnieją 18 wcześniejszych eksportów parkour/graph/BP w Saved/POICheckpoints; 17 skryptów inspect w Source/Tools, CachedAssetRegistry w Intermediate. Potrzebne świeże eksporty: BP_SirrohCharacter, parkour i Mover/input producer, BP_ShaftWorldGameMode, GameMode gameplay, controller, AST_GameInstance, UI/world picker, SaveGame klas/slotów, ustawienia map. Nie uruchomiono eksportera ani UE. B/C/D odczytują odpowiednie grafy, D ustala izolację zapisów przed runtime.
- Saved/SaveGames: 3 pliki, 5 085 438 B; Saved/Autosaves: 5 plików, 21 508 310 B. Nie odczytano treści zapisów ani nie publikowano nazw slotów. Źródła zawierające API save/path: SirrohCharacterIdentityComponent, SirrohDebugSubsystem, POIGenerator i testy POI/PWG, PWGv2Generator, SirrohUISubsystem, SirrohWorldPicker. Szczegółowe faktyczne ścieżki niestandardowe i BP do audytu D; nie zakładać że Saved/SaveGames to jedyny zapis.
## Inwentaryzacja dyskowa (liczby plików i bajty, przed wykluczeniem z manifestu)
| Katalog | Pliki | Bajty |
|---|---:|---:|
| Source | 363 | 3175550 |
| Config | 8 | 110534 |
| Content | 7349 | 8843572082 |
| Plugins | 3343 | 1618094706 |
| Binaries | 16 | 331530294 |
| Build | 1 | 717 |
| Resources | brak na root w wyniku skanowania | 0 |
| Saved (bez katalogu dowodów i dowiązania) | 48135 | 14238063575 |
| Intermediate | 1801 | 6674306434 |
| DerivedDataCache | 8 | 1923872 |
| .vs | 36 | 2310761427 |
| root files | 14 | 114444 |
Pozostałe katalogi .Aura, .ludus, .tmp.driveupload, Automation, Docs, next (spis w summary.json) poza hashowaniem. Pełny spis assetów, map, klas, config, pluginów i binariów prywatny. Content zawiera m.in. Characters, Systems, POIKit, Levels, MetaHumans, UltraDynamicSky, AdventureAnimset, Audio. Nie ustalono indywidualnych licencji wszystkich assetów. 
Binaria: wszystkie istotne binaria projektu i pluginów w manifeście. ASTFireRuntime Binaries 5 plików/138863264 B; ASTCharacterFireBounce 3/63143034 B; BlueprintAnalyzer 3/69022320 B; DragonIK 8/149964927 B. Źródła lokalne istnieją, ale pełna odtwarzalność binariów i kompletność toolchain dla każdego pluginu niepotwierdzone; zachować wszystkie (w tym pozostałości GameAnimationSample/MigrationAudit). Content-only pluginów nie odtwarza build. DDC/Intermediate/.vs wyłączono z baseline hash jako zmienne produkty narzędzi, nie udowodniono możliwości regeneracji całej zawartości — bez kasowania. Saved poza baseline, nie jest regenerowalny w całości.
## Backup i ograniczenia
Backup użytkownika D:\AST_V1_18 - BACKUP istnieje, zawiera .uproject; agregat rozmiaru z metadanych 34027074481 B bez per-file listy/hashy i bez błędów agregacji. Nie tworzono pełnej kopii, nie używano backupu do pracy, nie uruchamiano ani nie modyfikowano go. Nie zweryfikowano kompletności, zgodności, restore. W razie awarii: po decyzji użytkownika zatrzymać właściwe procesy i synchronizację w uzgodniony sposób, zabezpieczyć stan zapisów i konkretne uszkodzone pliki, porównać manifest/snapshot z backupem, przywrócić wyłącznie uzgodnione pliki do oryginalnego root, potwierdzić hashe i build; bez /MIR, /PURGE, force reset. Nie wykonano restore.
