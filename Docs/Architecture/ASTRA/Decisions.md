# Rejestr decyzji ASTRA

**WIĄŻĄCE A-001–A-012, rewizja 1.** Autorytet i tryb zmian: [ASTRA](../../../ASTRA.md). Wymagania dotyczą architektury docelowej i nowych zmian; rozbieżność istniejącego prototypu jest długiem do usunięcia, nie poleceniem natychmiastowego przepisania całości. Specyfikacje wskazane poniżej rozwijają kontrakty. Zalecenia wykonawcze poza SPEC nie są nowymi decyzjami.

## A-001 — Własność i zachowanie AST

Gameplay PWG v3 jest 2D X/Z. Y i modele 3D służą prezentacji. Każdy fizyczny stopień swobody ma jednego właściciela w danym ticku. Nie wolno rozwiązywać tych samych kontaktów kolejno w Chaos, K i Box2D ani po solverze narzucać pozycji z drugiej symulacji. Zachować rzeczywiste AST Pawn, intencje, StateManager, wybór akcji, animacje i kontrakty wejścia. Adapter zmienia granicę świata/fizyki; nie tworzy równoległego systemu gait/parkour. Zachowanie mechaniki nie wymaga zachowania jej dotychczasowego 3D solvera. Zmiana właściciela jest zdarzeniem z walidacją i jednoznacznym momentem aktywacji. Physics §1–3.

## A-002 — Kierunek technologiczny fizyki

Docelowy solver wzajemnie oddziałujących postaci, obiektów, więzów i odłączonych brył: **Box2D**, z przypiętą wersją i adapterem. Linia 3.2 z GP-020-D jest bazą dalszej walidacji; konkretny patch dependency wymaga zwykłego przeglądu kompatybilności, nie automatycznej aktualizacji. Jest to wybór kierunku architektury, nie stwierdzenie gotowości D do produkcji. K zachować dla sprawdzonych zapytań/geometrii/porównań; nie rozwijać własnego ogólnego solvera dynamiki. Chaos może pozostać dla izolowanego v2 i efektów bez wpływu na gameplay v3. Nie przechodzić na ChaosMover, kołowy kontroler lub inny silnik jako obejście bez decyzji użytkownika. Nie opierać wymiany danych ani trwałych zapisów na prywatnym obrazie pamięci Box2D. Physics §4–6; References.

## A-003 — Czas i napęd

Domena oddziaływań ma jeden stały zegar, kolejność zatwierdzania komend i jedno wykonanie fizyki na tick. Callback pojedynczego Pawna nie jest produkcyjną barierą wszystkich graczy. Napęd postaci ma skończoną siłę/impuls, reaguje na względny ruch podpory i przekazuje jej przeciwną reakcję, gdzie kontakt fizyczny tego wymaga. Bezwarunkowe ustawianie prędkości/pozycji nie służy przepychaniu przeszkód. Sterowanie w powietrzu, skok i akcje specjalne mają jawne budżety i semantykę. Mocne ograniczenia kinematyczne są dopuszczalne dla świadomie zaprojektowanych mechanizmów, nie jako nieograniczony napęd gracza. Physics §1–3.

## A-004 — Multiplayer i predykcja

Serwer rozstrzyga fizykę, mutacje świata i skutki gameplayowe. Klient przewiduje tylko obszar, którego zależności stanu potrafi odtworzyć. Kontaktujący zestaw brył/więzów i użyta geometria muszą należeć do spójnej historii. Brak danych oznacza kontrolowany resync/ograniczenie predykcji, nie wymyślenie prawdziwego stanu. Nie obiecywać lockstep całego świata ani identyczności platform bez dowodu. Efekty trwałe zatwierdzać idempotentnie, oddzielnie od replay. Mierzyć osobno błąd tej samej klatki, korekty, opóźnienie i płynność prezentacji. Physics §2–4, Foundation §5.

## A-005 — Adres i tożsamość

Świat logiczny używa podpisanych całkowitoliczbowych współrzędnych chunków i ograniczonych współrzędnych lokalnych. Nie zapisywać dalekiej głębokości jako globalnego float ani indeksu UObject. WorldId, RegionEpoch, ChunkKey/Revision i EntityId mają jawny zakres ważności; identyfikator solvera jest wyłącznie lokalnym uchwytem. Origin/rebase jest częścią kontekstu symulacji i historii. Brak arbitralnego dna nie oznacza nieskończonego zakresu liczby maszynowej. Foundation §1, World §3.

## A-006 — Pole materii i transakcja geometrii

Material Field jest kanonicznym stanem terenu. Render, kolizja i indeks traversal są pochodnymi z identyfikatorem rewizji. Zmianę widoczną dla gameplayu zatwierdzać atomowo wraz z gotową kolizją i informacją unieważniającą stare uchwyty. Czytelnik nie może łączyć nowej materii ze starą kolizją. Dotyczy to wielu chunków i granic domen. Animacja spekulacyjna ma być odróżniona od zatwierdzonej destrukcji. Foundation §2–4.

## A-007 — Współbieżność i budżety

Praca asynchroniczna czyta niemutowalne snapshoty z pełnym stemplem zależności. Wynik zatwierdzany tylko przy zgodnych rewizjach/epokach. Solver i UObject mają swoich właścicieli; worker nie modyfikuje świata UE. Kolejki, pamięć historii, liczba zadań i zaległość mają mierzone limity oraz jawne zachowanie przy przeciążeniu. Unload/cancel nie może zgubić zaakceptowanej zmiany. Używać istniejących mechanizmów UE zamiast budować osobny ogólny runtime zadań. Foundation §4, World §3.

## A-008 — Sieć i trwałość

Seed nie synchronizuje zniszczonego świata. Snapshot/delta niesie wersję schematu, tożsamość świata, epokę, bazę i wynikową rewizję; luka wymaga resync. Zapis obejmuje spójny checkpoint lub dziennik transakcji, z migracją wersji i odzyskiwaniem po przerwaniu. Transfer materii/lootu pomiędzy polem, bryłą i ekwipunkiem nie może duplikować ani gubić własności. Produkcyjne zapisy v2 pozostają oddzielone. Foundation §5–6.

## A-009 — Przechodniość i generacja

Topologia świata bazowego jest projektowana w makroskali, a lokalna geometria sprawdzana względem rzeczywistych możliwości AST. Flood-fill nie dowodzi wykonalności skoku/vault/climb. Traversal jest zapytaniem do danych i walidowanym uchwytem, nie aktorem per potencjalny punkt. Nie tworzyć niezniszczalnych ścieżek wbrew wizji; po dowolnej destrukcji gwarancja pierwotnej trasy wygasa, a odzyskanie mobilności realizuje jawna polityka gameplayowa. Foundation §3, World §2.

## A-010 — Regeneracja

Regeneracja to transakcja epoki, nie efekt uboczny streamingu. Wymaga ponownej walidacji braku graczy, ochrony i zależności przekraczających granice w chwili commit. Progresja i zasady własności przedmiotów są oddzielone od odtwarzalnej bazy terenu. Nie usuwać chronionych danych z powodu budżetu cache. Nieaktualne zadania, uchwyty i pakiety starej epoki nie mogą odtworzyć starego świata. Szczegóły produktu wskazane w Risks wymagają decyzji użytkownika. World §4.

## A-011 — Materia i sprzężenia

Jedna porcja materii ma jednego właściciela: pole, swobodna faza, bryła lub jawny magazyn. Przeniesienie jest transakcją zachowującą masę i odpowiednie wielkości; źródła/ujścia, także regeneracja, są jawne. Sprzężenia pomiędzy solverami mają określoną kolejność, jednostki i limit impulsu/strumienia; nie dublują wyporu, tarcia ani zajętości. Budżet może ograniczyć dokładność/domenę aktywności zgodnie z kontraktem, nie cicho usuwać gameplayowej materii. Matter §1.

## A-012 — Dowody i koszt

Odbiór dotyczy określonej wersji, scenariusza i zakresu. Build nie jest dowodem mechaniki; standalone solver nie jest dowodem AST ani multiplayera. Zachować historyczne FAIL/BLOCKED/NOT_RUN. Wykorzystać istniejący wynik, jeśli zależności istotne dla danego twierdzenia się nie zmieniły; regresję uruchamiać według wpływu zmiany. Zawsze odróżniać pomiar solvera od pełnego kosztu gry, a inferencję od obserwacji. Zmiana dokumentacji sama nie wymaga uruchomienia UE. Zasady ochrony komputera pozostają w AGENTS/CONDUCTORS.
