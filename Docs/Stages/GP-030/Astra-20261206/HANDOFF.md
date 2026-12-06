# GP-030 — handoff Astry, 2026-12-06

Status: SOURCE_SYNC / PORTABLE_SCOPED; problem A częściowo wykonany, GP-030 NOT_ACCEPTED. GP-040 zamrożony, GP-020 formalnie zamknięty, GP-050 nie uruchamiać. Czytaj [rewizję planu](../../../../GP-030-DetailedPlan.md), [dowody](EVIDENCE.md), [testy](Tests/README.md) i właściwy fragment [historii decyzji](../../../../GP-030-Progress.md). Nie odtwarzaj audytu.

## Co dostarczono

9 plików pod Plugins/AST_PWGv3/Source/AST_PWGv3: nowe Public/WorldField/ActiveSetA.h i ContentAdmissionA.h; zmienione JointFixtureA.h, J1FieldOwner.h, J1RenderOwner.h, J3FieldWireA.h, J3ReplicaOwnerA.h oraz Private/WorldField/PWGv3J1RenderUE.{h,cpp}. Dokładne SHA256 przed/po: [manifest](source-manifest.json). Wszystkie 7 preimages dokładnie zgodne z rodzicem publikacji, 2 nowe ścieżki nieobecne; wszystkie 9 postimages zgodne z lokalnym manifestem. Nie przepisano kodu ani nie włączono opt-in. Export Changes.patch ma rozbieżność tekstową w kodowaniu komentarza renderera, dlatego źródłem publikacji są zweryfikowane rzeczywiste pliki, nie rekonstrukcja patcha.

A1: immutable ActiveSet, pełna unia halo, parametryczne prepare/removal, walidacja całego bundle i lifecycle renderera; zachowane CAS, permit, bounded roots/history, 32768 removals/request, stage/retire/fences i NoCollision. A2: codec/replica v2 opt-in do 4 MiB, kanoniczna niezależna rekonstrukcja i odmowa złej wersji; legacy v1 domyślnie. UE transport i native topology nadal legacy caps. Zmiana sygnatury renderera wymaga przebudowy/linkowania wszystkich zależnych TU.

Profil pomiarowy: ActiveSet::create(cfg, {{-1,-1},{-1,0},{0,-1},{0,0}}, 512), przy 256/5 cm 16 resident / 1048576 cells. Ten sam profil jawnie przekazać do J1FieldOwner::create, beginInitial z wyliczonymi limits, J1RenderOwner/MakePWGv3J1Renderer, j3wire::Identity, J3FieldCodec::encode/decode oraz J3ReplicaOwner::create. Nie negocjować większych limitów na żądanie klienta ani zmieniać profilu w działającej domenie. J1FieldOwner::previewInitial nadal legacy; przekazać ActiveSet i wyliczyć FixtureLimits, bez drugiego algorytmu.

## Następne pakiety

- A2 transport UE v2: authority/replica composition i handshake; tylko negocjowany v2 4 MiB/256 x 16 KiB, bounded assembly/cache, ACK, pacing, timeout i scope. v1 pozostaje 1 MiB/64 parts. Przetestować opóźnione/out-of-order/duplicate części i odmowę ponad cap.
- A3 native physics/topology: Private/Physics2D/GP020Terrain/{JointBoundary32.h,J3ClientDomain32.h,JointContentDigest32.h}, GP020Wire/TopologyWire32.h i GP020Topology/JointedSeed32.h; spójna geometria/halo/ghosts/orientacja, do 512 segments, bez zwiększania roster/bodies/joints. Nie mylić field wire v2 z topology Profile::Attached=2. J3InitialPacing32::MaxLogical=24657 za mały dla 512*53B; zwiększyć logiczną pojemność z rzeczywistego cap+wrapper, nie fragment/MTU. Floor/support: racjonalna CellCm, floor/split(side), bezpieczne dodanie origin; offsety kapsuły w cm. World::maxRecords=2048 pozostaje sufitem. Zero runs nadal jawna odmowa native.
- A2/A3 niezależne gałęzie; jeden integrator. A4 dopiero po obu: opt-in 4-owner composition, preflight przed initial/CAS, exact history (nie newest fallback), displayed-frame gate. Zachować legacy.
- A5 tester: jedna celowana sesja host/client, seam, TX2 radial/removal support, realne piksele i kontakty, ruch/replay albo kontrolowany resync, cleanup/history pressure i pomiary porównawcze 128/10 vs 256/5; dopiero potem decyzja D-02. Dodać test u16 index 65535 i większych mutacji. Nie powtarzać GP-020 ani baseline Testera04 bez zmiany zależności.

B/F5 durability, C standing-support i art są odrębne; pełne akcje traversal GP-040, late join GP-050. Nie rozstrzygać ich tym pakietem.

## Granice dowodów

146 ActiveSet PASS (portable/mock), 27 J1 PASS, 96 J3 PASS przed i po, 5 połączonych v1 wiadomości identycznych bajtowo. Udana końcowa kompilacja pojedynczego PWGv3J1RenderUE.cpp w próbie gather dla Box2D 3.2; pełny moduł/link, UE gameplay, MP, GPU i performance nowego kodu NOT_RUN. DLL pozostają INT25, legacy nadal domyślne. Przed runtime pełny build i kontrola generated Definitions, bez restartu audytu GP-020. Nie oznaczać A2/A3/A4/A5 ani GP-030 jako PASS.
