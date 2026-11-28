# GP-000-B — Y audit

> **Aktualizacja B2 — aktualny wynik i korekty na końcu.** Wcześniejsza część zachowana jako historyczny raport B1; B2 zastępuje statusy oraz dane H w swoim zakresie.

Baseline 20261128-GP000A-01 / ca14293490b0e331a1e52a6b321c9ac983123d85 / manifest 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345. Analiza statyczna; runtime NOT_RUN. Y w v2 ma funkcję gameplay, w v3 ma być wyłącznie wizualne. Nie oznacza to prostego SetY=0: zmieniłoby wybór, ścieżki i zachowanie.

| Źródło i kontrakt | Obecne Y / osie | Zalecenie (nie implementacja) |
|---|---|---|
| PWGSidescrollerInputComponent Initialize/ProduceInput | screen right domyślnie −X; kamera może zmienić znak. Ground signed X, yaw 0/180; traversal controller yaw ±90. Plane constraint na Y, ale nie stale. | zachować ekranowy kierunek/facing; osobna transformacja prezentacji, autorytatywny XZ |
| LaneMove/CancelLaneMove | velocity Y, max lateral 150, tolerance2; sweep ECC_Pawn kapsułą do celu, teleport i Y velocity reset. | v3 usunąć mechanikę lanes, nie odziedziczyć przejścia Y. v2 zachować. |
| IsTraversalActive / AST interaction / ragdoll / bUseASTControls | plane off podczas traversal, interakcji i ragdoll; AST controls pozostawia native input; po zakończeniu re-anchor aktualnej Y. Held pushable przypina PushLaneY i ogranicza input. | state-specific 2D solver i adapter root motion; nie re-anchor Y gameplay; tryby nie mogą zwalniać płaszczyzny symulacji. |
| MovementBase | zwykły FCharacterDefaultInputs wyłącza input based movement; nie wyklucza dynamic sync state. | jawny kontrakt support local XZ, transformacja do świata symulacji |
| TryProjectedASTLedge | broadphase Y half extent2000; Probe.Y=edge.Y; world spline; Inward=−Rot(YAxis), front Y>.5, side X*horizontal>.5; ranking XZ. Support sweep pełny 3D normal. | przepisać query/eligibility na XZ kontur i facing, nie tylko score; oddzielić braced/free support i clearance. |
| POIKitBlock RefreshBlock / ParkourActor | długość local spline zależna od X lub Y; 2–3 actor adapters z front/side rotacją; world transform; query ECC4. GASP ECC1. | kontrakty authored POI i data-driven traversal naturalnego terenu; utrzymać v2; nie generować per pixel actorów. |
| BPC_ParkourSystem H | Get Spline / Get LedgeInfo / LedgeActor w vault, mantle, hop, drop, corner, vertical run, air, climb; local spline distance/world transform, relative transform, warp target world. Beam/Narrow bazują na spline/base. | audyt wszystkich konsumentów po świeżym eksporcie; adapter segment/handle oraz 2D normal/arc. Beam/narrow nie utożsamiać z lane. |
| POIPushTraversalComponent / MovingTraversal | wybór local box face przez world +Z, transform XYZ, MakeFromXZ; component-relative warp anchors Front/Back/Vault; BackFloor world. Sync based movement uses point velocity/relative quaternion; działa na ruchomym 3D support. | uchwyt stabilny w lokalnym 2D frame, obrót wokół normalnej płaszczyzny, detach i invalidation. Nie zamrażać automatycznie ciała; test E na istniejących podporach, GP-040 na destrukcji. |
| POIPhysicalPushComponent / PWGPhysicsContactComponent | lane constraint; OnHit ignoruje normal.Y lub Z abs>.5 (boczne uderzenie); standing przez based movement. | adapter 2D kontaktu, tarcia i impulsów; odziedziczyć zachowanie, nie 3D collision response. |
| CombatContactSubsystem / DirectionalCombatRuntime | lane Y przy próbkowaniu endpointów, world capsule sweep; direction.Y=0, XZ distance claim + absY<=80. | usuń lane gate z gameplay, zachowaj kolejność/rozmiary kontaktów, XZ sweep i body vs weapon. |
| AST melee/ranged H | actor facing/sphere traces, world dodge/attacker warp, camera/muzzle LOS i socket relative. | adapter 2D hitboxów, muzzle projection i line-of-sight; nie brać wizualnego Y jako gameplay. |
| FindASTSideInteraction | Reach.Y zależy od lane spacing, box/visibility/capsule sweep 3D, rank XZ. Push normal GetSafeNormal2D w UE jest XY, nie XZ. | przepisanie wyboru i clearance; rozdzielić wizualne socket od celu gameplay. |
| PlaceholderHands | reachable XZ, LOS z projected Y; deproject cursor na płaszczyznę Y gracza, rzut deltaY=0, pickup approach lane tolerance3. | zachować XZ celowanie i zasięgi; wyeliminować podejście Y, nie wyeliminować occlusion. |
| NPC | height(X,Y), dystans/weapon recovery; rzeczywiste AI nav/BT niezweryfikowane. | 2D navigation i query provider; zachować stan decyzji. |
| AnimBP / IK / root motion | historyczne orientation/stride/root offsets i warping; active AnimClass/IK/Chooser/RootMotionMode nieznane. | Y może pozostać w meshu, kościach i animacji, ale nie przesuwać autorytatywnego body/target/hitbox. |

## Inwarianty do weryfikacji
- Każde wejście, root motion, contact, projectile, kinematic i dynamic body, support oraz interaction w v3 ma autorytatywny X/Z; wizualny transform 3D niezależny. Nie narzucać tego v2 jako kryterium PASS.
- Snapshot testu v2: actor/capsule world X,Y,Z i quat, simulated position/velocity i base ID/local transform, mesh relative, montage/warp target world/relative; przed/during/po akcji, także odmowie i przerwaniu.
- Rewalidacja ledge po ruchu podpory i po utracie geometrycznego uchwytu; nie przyjmować działania na podstawie samego Track/PrepareLedge. GP-040 testuje invalidację na destrukcji, GP-000-E wyłącznie istniejący baseline.
- RISK-001: kod potwierdza warunkową liczbę 2–3 adapterów na blok; koszt runtime nieznany. RISK-002: C++ nadal zależy od LedgeActor/Get Spline; kompletność konsumentów bieżącego BP BLOCKED. RISK-003: historyczna teza o zamrożeniu fizyki/world-only nie odpowiada sprawdzonym metodom MovingTraversal; zachowanie runtime NOT_RUN.
- GP-020 solver/adapter i kapsuła/podpora; GP-040 query + lifecycle uchwytów; GP-130 interakcja/combat/loot/NPC. D odpowiada za replikację/prediction network i izolację zapisów.

---

## B2 — korekta na świeżych grafach X2
Stan STATIC PASS_SCOPED, runtime NOT_RUN. B1 tabela pozostaje opisem kodu i historycznym punktem odniesienia; aktualne dowody i kontrakty poniżej. Y nie jest wyłącznie warstwą renderowania w v2.

| Odcinek | Dowód X2 i kontrakt X/Z w v3 |
|---|---|
| Input / facing | Base.ProduceInput IA_Move AXIS2D, Player IA_Look X/Y → controller, SetupInput oba priorytet0; C++ PWG nadpisuje kierunek w side. Zachować signed X oraz wejście pionowe dla akcji, nie przejmować camera-relative XY do solvera. Rozróżnić yaw visual i world normal XZ. |
| Mover / mode / capsule | Fresh SCS R30/HH86, mesh Z−88/yaw−90; WalkingAST/Falling/Climb/Slide/Traversing. Mesh transform nie jest capsule transform. C++ wyłącza constraint podczas traversal/interakcji/ragdoll. GP-020: stan/impuls/constraint/body/base zawsze XZ, animacja może mieć wizualne Y; nie projekcja po fakcie. |
| Parkour provider | ParkourActor.CheckLedgeDirection world nearest rotation/location; BPC Select Parkour Type pobiera spline także z BackLedgeActor, zapisuje go w wyniku. Find Parkour Location capsule R35/HH120 i C++ overlap Y half extent2000. Replace provider: XZ segment, closest/distance/normal, clearance i back surface; odfiltrować tylko gameplay, nie utracić typu/style/old handle. |
| Hang/corner/hop/drop | LedgeMovement → spline distance/location/rotation; Find Hop Montage → nowy SplineComponent i LastSpline z poprzedniego LedgeActor; inne transitions wybierają animację ze style/type. Support local transform musi być przeliczany przy zmianie położenia/obrotu, nie zacięty world point. 3D spline długość/dystans != XZ. |
| Warp / IK / animation | Fresh SetWarpTargets world FrontLedge, BackLedge, BackFloor, VaultLedge; animation windows i remove; B1 C++ component-relative trzy cele, BackFloor world. Play Montage (Mover Actor) → DoingTraversalAction także przerwanie. IK czterech kończyn/curves, linked layer narrow state; override movement mode notify. W v3 gameplay anchors XZ, mesh IK i animacyjne Y mogą pozostać 3D bez translacji body; root-motion adapter i revalidation GP-020/040. |
| Beam | GetMovementBase, Event BeamWalk, kontrola XY i world rotation/location z BeamActor; osobny XZ support/center i warunki końca, nie lane. |
| Narrow | Check Narrow Passage → start transform, aktor, NarrowPassageWalk, side/foot state; Push Center For Spline additive layered launch. Wizualny obrót/narrow pose nie powinien przejmować autorytatywnej osi Y; jawny odpowiednik clearance, wejścia i wyjścia w 2D. |
| GASP | AC_TraversalLogic capsule trace/TopSweepResult/CMC vs Mover chooser; LevelBlock_Traversable cztery ledges. Adapter osobno od AST, wspólny 2D query backend po decyzji GP-020/040. |
| Melee | SphereMulti R150 wokół actor, TraceTypeQuery4; attacker/victim montage i warpy DodgeWarp, MeleeTarget, MeleeHit, MeleeHitPush; C++ native lane gates/world sweeps. XZ hit ordering, broadphase, occlusion, knockback, collision-response lifecycle; world mesh sockets projektować jawnie. |
| Ranged / cover | Inventory dwa trace (camera/muzzle), socket transform; Cover Wall Actor.Get Spline → world closest/rotation/warp i AI cover. Wymaga osobnych 2D LOS/muzzle i cover path, nie tylko parkour BPI. |
| Interaction / AI | Fresh Interaction sphere overlap, approach warp, PullPushCollision trace i IK; crate cztery strony box templates, B1 C++ side selection i lane. AIPC sight trace, AST_AI_Component template bez grafu. Oddzielić 2D reach/obstacle/force od wizualnego attach i animacji. |

**Inwariant testowy:** E-B00 captures active map/contexts/plane/axes/mesh/modes; E-B05–13 capture start/finish/interrupt capsule XYZ, old/new spline/support actor ID, lokalny contact, world/relative warp; E-B14–19 capture target lane, world trace/LOS i damage/interaction. Próbka pozytywna i negatywna w obu kierunkach. Nie wymuszać XZ-only na v2, nie zastępować braku telemetrii liczbą z CDO. RISK-002 statycznie potwierdzony na świeżych krawędziach; RISK-001 liczba runtime/koszt oraz RISK-003 ruch/obrót/detach nadal do E. Zakres GP-020/040/130 jak w AST-Contracts §12.
