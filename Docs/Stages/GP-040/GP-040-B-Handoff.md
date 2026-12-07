# GP-040-B — CP03 / przekazanie A
2026-12-07, DEC-040-004. WIP, nie PASS. Base ca1763c80477104de4238b1d82c75fb7db8347b1. Branch work/gp-040-b.
 
## Gotowa delta źródeł do integracji
- CP01 3aa813bea0df2cb1e1c5630b7a52315980c93195: osiem native cpp z Reference/GP040-existing-source.zip, zachowane oryginalne implementacje i testy; MotionWarping dependency.
- CP02 46c29450c1549d01d7f7bcba6c81e11a6090cf2a: NativeAstAirSelection.h/cpp — realny CHT_ParkourAirMontages, struktury Chooser, BPFL_AST.GetParkourMontages, PoseSearch MotionMatch i InteractionTransform; przechwycenie SelectedAnim/SelectedTime, section, rate, in/out state, climb style oraz parkour type. Build.cs/uplugin: Chooser, PoseSearch, MotionWarping. Brak synthetic pose.
- CP03 5f57b43ec2af9e4e1f2a638ad0ddb12bd2c4eb94: NativeActionAdapter::PublishRestored, projekcja dokładnego ActionState z providerem dla przywróconej klatki (wszystkie role admission, tylko wymagane role kolejnych faz), istniejąca prezentacja montage/warp/IK. Nie uruchamia selector/RPC ani nie pisze fizyki.
- Compare base→CP03: 3 commity ahead, 0 behind, 13 plików. Żaden Runtime32/PlanarMode/World32/Session/FrozenDomain/J3, żaden asset, żaden lokalny plik D:/PWG nie został zmieniony przez B. Build.cs i uplugin integruje A, nie nadpisuj równoległych zmian.
 
## Konkretny callsite/kontrakt z A/C
1. Na GT, wyłącznie dla opted-in v3 terrain/body, przechwycić oryginalne wejście AST przed legacy wykonaniem akcji. Nie podpinać alternatywnego klawisza/parkouru ani nie przejmować POI/v2. APWGPlayerController posiada legacy wejścia Space/Gamepad bottom, W (grab), C/Gamepad right (release), ale v3 używa APWGv3SandboxController i oryginalnego BP pawn — nie kopiować tych pollingów do runtime. A ma dostarczyć właściwy ingress z BP/NP. Potrzeba live odczytu grafu rzeczywistego pawna, aby wskazać dokładne eventy bez zgadywania.
2. C dostarcza przyjęty target/geometry + style z właściwego profilu AST. FrontLedgeLocation i FrontLedgeNormal w world space dla rzeczywistego targetu. Uwaga: normal musi mieć konwencję oryginalnego AST Front Ledge Normal; nie zakładać, że dowolny normal pola jest tym samym. 
3. Na świeżej komendzie (nie replay) A ładuje raz rzeczywiste assets CHT i BPFL_AST class, pobiera poprzedni InteractionTransform przez ReadAstInteractionTransform (weryfikacja rzeczywistego AnimBP; fail closed), CaptureAstAirSelection. Status Captured tylko po prawdziwym wyniku PoseSearch, nie fallback. Ustalenie definicji, asset revision i Plan przez zaufany registry A, następnie MakeAcceptedAstAirClip i beginAction. Przechować zaakceptowane wartości oraz ActionState w istniejącej historii NP; raw UObject/weak pointer/transform z FNativeAstAirSelection nie jest payloadem. In/out/climb/type muszą być związane z zatwierdzoną definicją; nie tracić semantyki AST. Replay korzysta z zaakceptowanego command/state.
4. advanceAction/AdvanceNativeAction z istniejącym providerem i przyjętymi samplami; release/GripLost/abort wyłącznie w tym samym authoritative lifecycle. Nie odpalać native montage-notify gameplay jako drugiego właściciela.
5. Po ostatnim zaakceptowanym/resymulowanym frame GT: FNativeActionPresentation::PublishRestored(Anim, Asset, Warping, Serial, RestoredState, ExactView, Provider, Kind, Weight, Origin, Bindings). Serial monotonic presentation-only; correction Kind przy correction. IK() zwraca role anchors/mask/weight; origin + X/Z przenosi anchor do world space, dotychczasowe ABP krzywe/offsety kończyn pozostają. Niezbędny live asset wiring do faktycznego konsumenta; nie zastępować role anchor pozycją dłoni bez oryginalnych offsetów.
 
## Dokładny punkt oryginalnego grafu
Eksport NeoStack D:/0 Sirro/Reports/NeoStack/NativeRuns/20261207-105002-f38ac80c/result.json (Find Air Montage; 64 nodes /77 links).
- Set_InteractionTransform BF5BBF804993646777078195E02211DC; MakeRotFromX(-FrontLedgeNormal) i FrontLedgeLocation.
- MotionMatch A468E76E4FEFAC59FDA099861870EA3A; PoseHistory; continuing/future default; output selected montage/time.
- ParkourTypeNumber-1 → BPFL_AST.GetParkourMontages; pierwszy row ustawia In/Out State; play rate 1.
- Set members 2351017A441EE61AD670F9B8D3AA71E9, Set Parkour Result DACB5EEA4813A76B23C2CCA86FF1B72B, PerformTraversalAction BAB2D9CE459CB4EFD2F18F8004D830DA, RPC 140DE5014C4C02E080226EA35AEF5D1C. W ścieżce opted-in nie wykonywać legacy gameplay setter/Perform/RPC. Legacy false branch bez zmian.
 
## Weryfikacja i pozostałe
- CP01–03 istnieją na GitHub; porównanie branch z WIP base potwierdza zakres. Nie przeprowadzono native compile/link ani runtime; V40-1/3/6 NOT_RUN. Potencjalne dopasowanie API/UDS/property/flags wymaga rzeczywistego build/live.
- Nie podłączono jeszcze oryginalnych BP eventów start/release, rejestru action IDs, finalnego AnimBP IK/state, ani nie wykonano host/client. Nie uznawać gotowości produkcyjnej.
- Zgłoszenie do Dyrygenta: po uzgodnieniu z A potrzebny krótki slot NeoStack live na wyłącznie BP rzeczywistego pawna, BPC parkour input entry/start/release, BPI_SandboxCharacter_ABP implementation i ABP_ParkourIK/ABP_ParkourSystemLayer (actual consumers). Ustalić rzeczywiste pin/property/type, zachować preimages; A właściciel asset mutation/instalacji. Nie uruchomiono UE ani BUILD przez B.

## Synchronizacja z równoległymi checkpointami
Zweryfikowano aktualne gałęzie A/C. A: Session32::Input posiada optional<AcceptedTraversalFrame> traversal, walidowane validAcceptedTraversal na domainTick; użyć tej istniejącej ścieżki, nie tworzyć kolejnego command codec. C: W40-4-CP01.md, BoundFieldTraversal::build/ledges/validateLedge; descriptor TerrainTargetDescriptor, anchor local X/Z cm, dokładny BoundLease. C wymaga rzeczywistych AST-authored reach/offset/trajectory; testowych -280/970 nie używać jako profilu. Dla selector nie wolno podać anchor bez konwersji do world space i potwierdzenia konwencji normal. A/C częściowo gotowe; konieczna wspólna integracja, nadal bez PASS V40-1/3/6.
