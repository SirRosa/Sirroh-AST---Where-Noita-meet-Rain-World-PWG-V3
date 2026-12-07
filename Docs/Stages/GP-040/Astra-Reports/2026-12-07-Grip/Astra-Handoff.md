# GP-040 — pilny handoff po zatrzymaniu przez użytkownika

2026-12-07. **WIP. Chwyt → zwis → puszczenie w AST z MP NIE JEST ukończony.** Zatrzymanie na wyraźne polecenie użytkownika po końcu limitu. Nie przedstawiać tej dostawy jako mechaniki gotowej do testów gameplay.

## Zabezpieczone zmiany

Projekt `D:/PWG`. Ścieżki poniżej względem `Plugins/AST_PWGv3/Source/AST_PWGv3`.

1. `Public/Traversal/*.h`: skopiowano 12 istniejących nagłówków ze sprawdzonego wcześniejszego checkoutu `%USERPROFILE%/.codex/worktrees/gp040-technical`. Nie przepisano T1. Nie skopiowano native cpp ani nie podłączono Pawn. Same deklaracje NativeAction/RootMotion/Presentation nie stanowią implementacji linkowanej w tym projekcie.
2. `Private/Physics2D/GP020D32/World32.h`: dodano owner-internal `NativeTraversalDrive`, `Command::Traversal`, opcjonalny drive w Intent (kopiowany przez istniejącą historię World), walidację pełnego batchu i wykonanie impulsu zamiast locomotion traction w mikrokroku. Oblicza prędkość punktu i efektywną masę z bezwładnością podpory, przelicza cm→SI, przykłada przeciwny impuls/moment do dynamicznej podpory. GripLost usuwa drive. Brak komendy w następnym ticku przywraca zwykły napęd. Komenda odwołująca się do podpory usuwanej w tym samym batchu jest odrzucana przed mutacją.

To **niepodłączona implementacja granicy solvera**, nie gotowy runtime traversal. Kod nie jest jeszcze wywoływany przez Session/NP/AST. Legacy ścieżka pozostaje domyślna. `AST_PWGv3.Build.cs` ma backup, ale nie został zmieniony. Nie zmieniano Blueprintów, map, save, protokołu sieciowego ani aktywnego inputu.

Odwracalność: `Preimages/` przechowuje oryginalny World32.h i Build.cs; `Changes.patch` zawiera całą deltę 13 plików; `Evidence/source-manifest.json` zawiera przed/po SHA256. Nie nadpisywać zmian wykonawców: przed restore/apply porównać hash. Nowe Public/Traversal nie mają preimage.

## Weryfikacja rzeczywiście wykonana

- `Evidence/compile.cmd`: MSVC C++20 /MD /W4 /WX, rzeczywiste nagłówki Box2D3.2, kompilacja translation unit zawierającej zmieniony World32.h: **exit0 / PASS** (`compile.log`, `WorldCompile.obj`).
- To kompilacja C++, **bez linkowania UE, bez uruchomienia symulacji i bez dowodu poprawności fizycznej**. Pełnego projektu po tej zmianie nie kompilowano. Wcześniejszy projektowy PASS w pakiecie GP-040-050 dotyczy poprzedniej bazy.
- Nie wykonano testów conservation/budget/grip/release/replay. Pierwszy test musi je objąć przed aktywacją.

## Dokładny następny krok

1. Sprawdzić nowy World32 drive rzeczywistym Box2D harness: utrzymanie kapsuły przy statycznej podporze, puszczenie i grawitacja, dynamiczna podpora/torque, ograniczony impuls, brak sumowania locomotion/jump, GripLost, batch remove+grip, capture→restore→replay. Celowo sprawdzić, czy brak napędu w kolejnym mikrokroku po GripLost i przejście do traction daje zamierzoną semantykę recovery. Nie uznawać tej kompilacji za test.
2. Wprowadzić przyjętą komendę/stany akcji do **istniejącej** Session/Coordinator oraz Member/Seed, capture/restore i wersjonowanego transportu NP. `Session32.h::Input` obecnie ma tylko pawn/targetX/jump/active. `FrozenDomain::step` buduje tylko Drive/Jump; `fromAuthority` odtwarza tylko jumpHeld. `J3ClientDomain::advance` przewiduje remote locomotion, nie akcję. Nie repurpose targetX/jump/bHasDirIntent do kodowania chwytu. Lokalny tick World w FrozenDomain różni się od globalnego Seed.frame — nowa walidacja World wymaga command.tick == next LOCAL tick; adapter musi jawnie mapować to na historyczny domain tick, zachowując oryginalny action stamp.
3. Przenieść istniejące native cpp adapterów i dependency MotionWarping jako małą deltę; następnie rzeczywisty selection capture, input, start/release oraz końcowa prezentacja. Nie wystarczy grać montażu i osobno trzymać kapsułę bez wspólnego stanu.

## Potwierdzony punkt selekcji AST — nie powtarzać audytu

Aktualny graf Find Air Montage został odczytany przez NeoStack (odczyt, bez zmian). Wynik:
`D:/0 Sirro/Reports/NeoStack/NativeRuns/20261207-105002-f38ac80c/result.json`.
Eksport pomocniczy: `D:/PWG/Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/exports/32599a603cc2fd7fcba7.json`; czytać tylko GraphName=Find Air Montage.

Rzeczywista ścieżka: chooser `CHT_ParkourAirMontages` z `S_ParkourDropChooserInput.ClimbStyle`; output array `S_ParkourTypeOutput` wskazuje ParkourTypeNumber; `GetParkourMontages` z BPFL_AST wybiera montage przez numer-1; MotionMatch wyszukuje w wybranej tablicy (PoseHistory); wynik SelectedAnim/SelectedTime. Graf ponadto zapisuje LedgeActor, SplineComponent, ClimbStyle, Temp Parkour Info, Parkour Result, wywołuje Set_InteractionTransform na AnimInstance, PerformTraversalAction i Server RPC. Nie wywoływać całego grafu podczas replay.

Assety:
- `/AST_ParkourSystem/Character/Animation/MotionMatchingData/CHT_ParkourAirMontages`
- `/AST_ParkourSystem/Blueprints/Structs/S_ParkourDropChooserInput`
- `/AST_ParkourSystem/Blueprints/Structs/NewPlugin/S_ParkourTypeOutput`
- `/AST_StateManager/Blueprints/Instance/BPFL_AST`
- oryginalny component `/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem`.

Nie zaimplementowano jeszcze bezskutkowego selection capture. Natywne API UE istnieją: `FChooserEvaluationContext::AddStructViewParam`, `OutputArrays`, `UChooserFunctionLibrary::EvaluateObjectChooserBaseMulti` oraz `UPoseSearchLibrary::MotionMatch`. Przed zastąpieniem wykonania grafu trzeba zachować rzeczywiste przygotowanie InteractionTransform wpływające na pose query; nie pominąć go dla wygody. Wybrany wynik powinien być komendą historii, nie ponownie obliczany w resim.

## Zasoby

Uruchomiono własny editor PID5812, hidden/nullrhi/unattended wyłącznie do odczytu grafu przez NeoStack. Nie uruchomiono PIE ani automatyzacji gameplay. Wysłano CloseMainWindow przy zamykaniu pracy; końcowy census zapisany w Evidence/process-status.txt. Nie przejmować/nie zabijać innych sesji.

Podstawowy plan i kontrakty: `D:/0 Sirro/Reports/GP-040-050-Astra/Output/`. Nie rozpoczynać GP-050 w ramach tego WIP. Następny integrator kończy W40-1/2/3, a następnie kompiluje pełny projekt i dopiero wykonuje native/MP oraz prawdziwy input AST.