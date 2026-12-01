# AGENTS.md — Sirroh AST / Where Noita meets Rain World — PWG v3

Instrukcja dla każdego nowego agenta pracującego nad projektem. Najpierw przeczytaj całość, sprawdź aktualny stan repozytorium i dopiero realizuj zadanie użytkownika. Nie traktuj historycznych commitów jako nakazu cofnięcia nowszych zmian.


## Nadrzędny autorytet architektoniczny ASTRA

Przed rozpoczęciem zadania przeczytaj [ASTRA.md](ASTRA.md), zidentyfikuj w jego mapie dokumenty tematyczne dotyczące powierzonej pracy, przeczytaj odpowiednie dokumenty lub wskazane sekcje i przestrzegaj wszystkich mających zastosowanie wiążących decyzji. Dokumentacja ASTRA jest czytana selektywnie według zadania; wcześniejsze ogólne wymagania czytania dokumentacji nie oznaczają obowiązku wczytywania całego katalogu ASTRA.

Hierarchia merytoryczna: **bezpośrednie decyzje i wymagania użytkownika → ASTRA.md wraz ze wskazanymi przez niego wiążącymi dokumentami/sekcjami → TheGreaterPlan.md oraz TheGreatPlan.md → plany etapów i decyzje Dyrygentów → decyzje implementacyjne wykonawców**. Umieszczenie wiążącej specyfikacji w osobnym pliku nie obniża jej autorytetu. ASTRA ma pierwszeństwo w sprawach architektonicznych przed sprzecznymi wcześniejszymi planami i decyzjami.

Agent nie może samodzielnie zmieniać, reinterpretować, ignorować ani zastępować wiążących decyzji ASTRA. Rzeczywisty dowód błędu, sprzeczności lub ograniczenia realizacji należy udokumentować z ID decyzji i przekazać użytkownikowi; tylko użytkownik zatwierdza odstępstwo lub zmianę. Pozostałe zabezpieczenia danych, izolacja v2, zasady operacyjne, uzgodnione zakresy i współdzielenie zasobów pozostają w mocy.

## 0. Zakres nowego repozytorium: PWG v3

Repozytorium jest przeznaczone do prac nad Procedural World Generator v3. Priorytety: destrukcyjny teren inspirowany Noitą, organiczna topologia jaskiń inspirowana Rain World oraz proceduralna głębia Abyss bez arbitralnej końcowej warstwy. To cele projektowe, nie deklaracja gotowej implementacji. Przed rozpoczęciem zadania ustal aktualny stan lokalnego projektu i architekturę, zależności oraz kryteria akceptacji. Nie wdrażaj nowych systemów bez konkretnego polecenia użytkownika.

Instrukcja pochodzi z World & Sword (commit `ccc413db2d58846c513d8045dbc4329bf3a320c4`). Zachowano reguły pracy i historyczne informacje o PWG v2 jako materiał referencyjny. Historyczne SHA, checkpointy, ścieżki, testy i deklaracje stanu nie są potwierdzeniem zawartości nowego repozytorium ani aktualnej implementacji PWG v3. Nie przenoś automatycznie rozwiązań lub ograniczeń v2 do v3, ale chroń działające systemy gry i istniejące zapisy zgodnie z uzgodnionym zakresem. Sprawdź aktualność lokalnych ścieżek przed zapisem lub kompilacją.

## 1. Projekt i zasady projektowania

- Sirroh AST (AST_V1_18, Unreal Engine 5.8.1): PWG v2 to dotychczasowa gra 2.5D; PWG v3 ma gameplay i fizykę 2D X/Z, oprawę Rain World od pierwszego prototypu, reaktywną materię inspirowaną Noitą oraz adaptację istniejących mechanik AST.
- Kamera idealnie z boku, perspektywa ortograficzna. W PWG v3 fizyka i gameplay działają wyłącznie w X/Z; oś Y tylko wizualna (tła, paralaksa, dekoracje). Modele/animacje 3D mogą pozostać wizualne; nie wprowadzaj gameplayu 3D.
- PWG v3 nie posiada trzech pasm ruchu. Zachowuj istniejący PWG v2 z jego trzema pasmami, w izolacji. Adaptuj ruch, walkę, parkour i interakcje do 2D bez destabilizacji v2.
- Priorytety: spójność wizualna, fizyczna interaktywność, brak softlocków, wydajność, kompatybilność istniejących systemów AST, parkouru, POI i streamingu. Nie zastępuj działających systemów uproszczonymi atrapami.
- Zmiany proceduralne mają działać dla różnych seedów; chroń istniejące zapisy v2. PWG v3 ma własny format i izolowany zapis. Cykliczna regeneracja v3 jest proponowaną mechaniką, a nie zezwoleniem na kasowanie zapisów użytkownika. Nie resetuj istniejących światów ani progresji bez zatwierdzonej polityki.

## 2. Dostęp i podstawowy workflow

Podstawowy workflow: **ReMCP (lokalny komputer i Unreal Engine) + GitHub (kod, wersjonowanie, Actions)**. Google Drive pozostaje źródłem synchronizacji, assetów i backupów; MCPENROUZ jest wyłącznie narzędziem awaryjnym (fallback).

| Zasób | Lokalizacja |
|---|---|
| Repozytorium robocze PWG v3 | https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3 |
| Repozytorium referencyjne PWG v2 / World & Sword | https://github.com/SirRosa/Sirroh-AST-World-and-Sword |
| Synchronizowany projekt na Google Drive | https://drive.google.com/drive/folders/1TmyJl3JdbRR_Y4uXNlSGXM3OOjqbxbnT |
| Projekt na komputerze | D:\0 Sirro\Unreal Projects\AST_V1_18 |
| Plik projektu | AST_V1_18.uproject |
| Właściwy silnik | D:\0 Sirro\UE 5.8.1\UE_5.8 |
| Moduł C++ | Source/Sirroh_Reimagineg_v3 |
| Dokumentacja i narzędzia | Source/Docs, Source/Tools |

Użytkownik udostępnił konektory ReMCP, GitHub (w tym GitHub Actions), Google Drive i MCPENROUZ. Najpierw odkryj dostępne narzędzia i ich rzeczywiste schematy; nie zakładaj braku dostępu. Jeżeli po sprawdzeniu występuje błąd połączenia lub uprawnień, podaj konkretny błąd.

1. Odczytuj aktualny kod lokalnie przez ReMCP lub z GitHuba, zależnie od zadania; historyczny snapshot Source w repozytorium World & Sword został zapisany w commicie 41f1c8f; przed pracą nad v3 ustal bieżący stan i przygotuj właściwy checkpoint w nowym repozytorium. Lokalny projekt jest źródłem faktycznego stanu wdrożenia. Google Drive przechowuje synchronizowane pliki projektu, assety, backupy oraz logi. GitHub jest wersjonowaną kopią kodu, nie automatycznie aktualnym odbiciem dysku. Przed zmianą sprawdź rozbieżności i SHA.
2. Jeśli potrzebnego pliku nie ma w repo lub jest nieaktualny, odczytaj go przede wszystkim lokalnie przez ReMCP, ewentualnie z Drive; zabezpiecz oryginał na GitHubie przed zmianą kodu. Używaj odczytu zakresów linii, zbiorczych odczytów, drzewa Git i dokumentacji. Przy pobieraniu plików przez konektor sprawdź także zwrócone załączniki/plik roboczy, jeśli tekst odpowiedzi jest pusty.
3. Wykonuj właściwą pracę na GitHubie lub lokalnie przez ReMCP, po backupie. Każdą zmianę kodu zapisz w rzeczywistym commicie na GitHubie, zachowując zgodność wersji lokalnej i repo. Przy wielu plikach preferuj jeden spójny commit (blob/tree/commit/ref lub odpowiedni dostępny mechanizm). Weryfikuj diff i faktyczny SHA. Actions mogą służyć do automatyzacji/testów dostępnych na runnerze; nie są zamiennikiem lokalnej kompilacji z właściwym UE.
4. Przy wdrażaniu zmian z GitHuba przez ReMCP prześlij na komputer tylko zmienione pliki, najlepiej z URL przypiętych do pełnego SHA commita. Przy zmianach wykonanych lokalnie zweryfikuj zgodność z commitem bez zbędnego ponownego wdrażania. Skrypt przed zapisem weryfikuje wszystkie stare i nowe hashe (git hash-object --no-filters), pobiera wszystkie pliki do stagingu, tworzy lokalne kopie, dopiero potem wdraża całość. Przy rozbieżności przerwij, zachowaj zmiany użytkownika i ustal różnicę. Zachowaj kodowanie/CRLF, nie nadpisuj całego Source.
5. Kompiluj lokalnie przez ReMCP, wykonuj adekwatne testy, odczytuj logi i poprawiaj rzeczywiste błędy. Do weryfikacji wizualnej używaj ReMCP do odczytu rzeczywistych renderów, zrzutów ekranu i (jeśli potrzebne) obsługi edytora. Nie deklaruj zakończonej implementacji bez sprawdzenia wdrożenia/kompilacji. Test headless nie zastępuje testu wizualnego.
6. Repo zawiera przede wszystkim kod. Nie wrzucaj całego wielogigabajtowego projektu, binariów, sekretów, licencjonowanych assetów czy zapisów na publiczny GitHub. Duże pliki i binarne backupy trzymaj w synchronizowanym projekcie; Git LFS tylko kiedy rzeczywiście potrzebny.

Pracuj w bieżącym chacie z dostępnymi narzędziami. Nie przenoś samowolnie pracy do Codex/Work. Domyślnym celem zmian na GitHubie jest wyłącznie repozytorium PWG v3. World & Sword i pozostałe repozytoria AST są źródłami referencyjnymi, chyba że użytkownik wyraźnie poleci ich modyfikację.

## 3. ReMCP — podstawowy dostęp lokalny; MCPENROUZ — fallback

### ReMCP (domyślnie)

- Na początku pracy odkryj aktualne narzędzia ReMCP i wywołaj `list_devices`, aby sprawdzić dostępność właściwego komputera. Używaj identyfikatora zwróconego w bieżącej sesji, nie zakładaj stałej dostępności urządzenia.
- ReMCP służy do odczytu i edycji plików, PowerShell/Python, wdrażania, kompilacji, testów, analizy logów, odczytu obrazów i zrzutów ekranu oraz obsługi Unreal Editor. Nie przenoś tych operacji do MCPENROUZ, jeśli ReMCP działa.
- Zweryfikowane 28.11.2026: komputer Windows x64 (3vPh0R14), klient 0.2.273, 79 lokalnych narzędzi, wykonanie polecenia PowerShell z kodem 0, utworzenie i sprawdzenie pliku na pulpicie oraz rzeczywisty odczyt i analiza dwóch PNG. Kompilacja Unreal i sterowanie edytorem nie były jeszcze sprawdzone w tym teście.
- Konfiguracja serwera (`get_configuration`) nie wykazała limitu godzinowego, dziennego ani miesięcznego; brak jednak gwarancji nielimitowanego dostępu. Odczytany timeout RPC: 120 s, maksymalnie 32 oczekujące operacje na urządzenie. Nie traktuj tych wartości jako niezmiennych; sprawdzaj konfigurację przy problemach.
- Długie kompilacje uruchamiaj przez `start_process`, zachowaj zwrócony PID sesji i monitoruj `read_process_output` lub `wait_for_process_output`; nie uruchamiaj kolejnego buildu tylko dlatego, że pierwszy nie zwrócił jeszcze wyniku. Zapisuj trwałe logi i końcowy exit code; weryfikuj rezultat testów, nie tylko kod procesu.
- Do oglądania renderów używaj `read_image`; jeżeli konektor zwraca jedynie metadane bez obrazu, użyj `read_binary` do odczytu i zdekodowania danych PNG. Do operacji seryjnych preferuj zbiorcze odczyty oraz spójne skrypty.
- Jeżeli ReMCP jest niedostępny, odmawia wykonania operacji lub nie obsługuje potrzebnej funkcji, sprawdź konkretny błąd i stan urządzenia. Jeśli bezpieczna kontynuacja jest niemożliwa, przejdź do MCPENROUZ. Przed ponowieniem sprawdź, czy poprzednia operacja faktycznie nie działa nadal; nie obchodź ograniczeń uprawnień.

### NeoStack — opcjonalne narzędzie edytora przez ReMCP (READY_ON_DEMAND_SCOPED)

NeoStack 4.0.17 jest przygotowany lokalnie do uruchamiania na żądanie z UE 5.8.1 przez ReMCP, bez dodatkowego modelu AI i stałej usługi. Rozważ jego użycie przy celowanym odczycie grafów Blueprint, zamiast tworzyć od zera własny eksporter; instrukcję uruchamiania i aktualne ograniczenia odczytaj tylko wtedy, gdy narzędzie jest potrzebne: [ATI — AgentQuickStart.md](https://github.com/SirRosa/AI-Tool-Integration/blob/main/Docs/AgentQuickStart.md) (repozytorium prywatne, dostęp przez konektor GitHub).

Potwierdzono odczyt i kontrolowaną edycję pojedynczego pinu w izolowanym projekcie testowym; rzeczywiste assety PWG i ich zależności natywne nie zostały jeszcze zweryfikowane, a launcher blokuje zapisy PWG. Nie zastępuj natywnego harnessu, testów ani ASTRA. Używaj wyłącznie w granicach przydziału, na odizolowanych, autoryzowanych danych, bez ingerencji w aktywne sesje innych wykonawców. Przy brakującej semantyce lub zależnościach wróć do natywnej metody. Nie uruchamiaj narzędzia bez konkretnej potrzeby i nie powielaj tej informacji w kolejnych planach ani promptach.

### MCPENROUZ (wyłącznie awaryjnie) — minimalizuj zużycie

Zasada rozliczania (oryginalny komunikat):
> Only accepted device jobs count as API calls, including reading files and device data. Listing devices and checking an existing operation do not use API calls. Additional packs do not bypass account restrictions.

- Limit jest realny i zależny od konta. W poprzednich sesjach dostępny budżet bywał ograniczony do około 10 calli. Nie zakładaj, że jest to stała aktualna liczba; sprawdzaj dostępny budżet, jeśli narzędzia go podają.
- Listowanie urządzeń i sprawdzanie istniejącej operacji (operation_status, z właściwym operation_id) nie zużywa calli zgodnie z komunikatem. Nie utożsamiaj operation_id z session_id procesu. Odczyt process_output nie musi być rozliczany tak samo — nie spamuj nim.
- Gdy MCPENROUZ jest jedyną dostępną opcją, przygotuj **jeden zbiorczy skrypt PowerShell/Python**: preflight, kontrola hashy, staging, backup, wdrożenie, kompilacja, testy i wynik. Nie wykonuj osobnych wywołań dla każdego pliku, katalogu czy polecenia. Nie przekraczaj limitów długości polecenia; dłuższe skrypty umieszczaj w repo.
- Skrypt zapisuje logi i jednoznaczne statusy w projekcie, np. Saved/ChatGPT/<NazwaZadania>/{result.txt,build.log,test.log}. Google Drive synchronizuje te pliki; odczytuj je przez ReMCP, jeśli jest dostępny, lub konektorem Drive bez zużywania calli MCPENROUZ. Używaj unikalnych nazw, sprawdzaj daty i aktualność logów. Synchronizacja może być opóźniona.
- Przy trwającej kompilacji sprawdzaj istniejącą operację lub zsynchronizowane logi zamiast uruchamiać nowe zadania. Brak aktualizacji logu nie oznacza zakończenia procesu. Weryfikuj końcowy exit code i treść logu. Nie zgaduj wyniku.
- Poprzedni identyfikator urządzenia nie jest trwałą gwarancją dostępności. Przy rozłączeniu sprawdź listę urządzeń; nie marnuj calli na wielokrotne ponawianie błędnych zleceń.
- Nie uruchamiaj kompilacji z otwartym Unreal Editor ani nie zamykaj użytkownikowi gry/edytora bez uzgodnienia. Jeśli pliki są zablokowane, raportuj blokadę; nie zabijaj procesów na ślepo.

## 4. Backup i możliwość cofnięcia zmian — obowiązkowe

**DEC-013 — 2026-11-28 (decyzja użytkownika):** Jedynym roboczym projektem jest `D:\0 Sirro\Unreal Projects\AST_V1_18`, synchronizowany z Google Drive. Pełny backup użytkownik już wykonał w `D:\AST_V1_18 - BACKUP`; służy wyłącznie do awaryjnego odzyskania. Nie twórz drugiej pełnej kopii, nie pracuj na backupie, nie uruchamiaj go, nie synchronizuj z nim zmian i nie wykonuj próbnego restore całego projektu. Nie modyfikuj go ani nie przywracaj plików bez odrębnej decyzji użytkownika. Snapshot własnego kodu na GitHubie, celowane backupy plików przed przyszłymi zmianami i odizolowane testowe sloty/kopie samych zapisów pozostają obowiązkowe. Sandbox to izolacja logiczna w oryginalnym projekcie, nie klon projektu. Jeśli nie można bezpiecznie izolować zmian lub zapisów, zgłoś BLOCKED i uzgodnij rozwiązanie; nie twórz samowolnie kopii projektu.

**Przed każdą zmianą CPP, H lub innego istniejącego pliku zrób trwały backup na GitHubie.** Najlepiej utwórz osobny branch backup/<konkretne-zadanie> wskazujący dokładny stan przed zmianą. Jeżeli aktualny plik lokalny różni się od repo, najpierw zabezpiecz rzeczywisty oryginał. Zweryfikuj backup oraz jego SHA przed wdrożeniem. Nie usuwaj starych backupów.

- Dodatkowo zapisz lokalne kopie zmienianych plików w Saved/ChatGPT/<zadanie>. Dla .umap/.uasset wykonaj kopię binarną przed edycją, z kontrolą sumy; przechowuj ją lokalnie/na Drive. Nie publikuj binariów bez potrzeby.
- Małe, celowane zmiany. Nie modyfikuj innych systemów „przy okazji”. Przy usuwaniu elementu sprawdź wszystkie miejsca generowania, zależności, kolizje i interakcje.
- W przypadku regresji wróć do konkretnej sprawdzonej wersji lub wykonaj ukierunkowany revert. Nie resetuj na siłę main ani lokalnych zmian użytkownika. Backup obejmuje również testy i nagłówki.
- W końcowym raporcie podaj link do rzeczywistego commita i backupu, wynik wdrożenia, kompilacji i testów, a także niezweryfikowane aspekty.

## 5. Kompilacja i znane pułapki narzędziowe

Właściwy build w PowerShell (zweryfikowany wcześniej):
~~~powershell
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e='D:\0 Sirro\UE 5.8.1\UE_5.8'
$u="$p\AST_V1_18.uproject"
& "$e\Engine\Build\BatchFiles\Build.bat" AST_V1_18Editor Win64 Development "-Project=$u" -WaitMutex -NoHotReloadFromIDE
$rc=$LASTEXITCODE
~~~
Przechwytuj stdout/stderr do logu, zapisuj BUILD_EXIT i przerywaj testy przy błędzie. Nie myl kompilacji kodu z pakowaniem gry.

- **Dwie ścieżki silnika:** kompilator korzystał jednocześnie z nagłówków z D:\0 Sirro\UE 5.8.1\UE_5.8 oraz D:\Sirro\UE 5.8.1\UE_5.8. Prawidłowa jest pierwsza. Rozwiązaniem było odizolowanie/przeniesienie nieaktualnych plików pośrednich, poprawienie kolejności include oraz ponowny build bez XGE/UBA. Przy nawrocie sprawdź EngineAssociation, ścieżki UBT, odpowiedzi kompilatora i cache. Nie usuwaj całego projektu, silnika ani Content. Tryb bez XGE/UBA (-NoXGE -NoUBA, o ile obsługiwane przez bieżący UBT) jest awaryjny; nowsze buildy z XGE standalone przechodziły.
- **Kolejność include UE:** PWGv2Generator.cpp musi zaczynać się od własnego nagłówka PWGv2Generator.h, przed Misc/ScopeExit.h (7de4dfd). Stosuj reguły UBT/IWYU.
- **TObjectPtr:** w range-for po TArray<TObjectPtr<T>> nie używaj automatycznie auto*; stosuj jawny typ wskaźnika lub .Get() zależnie od kontenera (d69bb36).
- **Shadowing AActor:** parametr bHidden w setterze APOIShaft kolidował z polem klasy bazowej. Zmieniono go na bHideLayer (70e8598).
- Ostrzeżenie XGE „License not activated” może oznaczać tryb standalone, nie błąd kompilacji. Decyduje końcowy Result i exit code.
- Python commandlet: przekazuj ścieżkę skryptu z ukośnikami / (D:/0 Sirro/...), ponieważ backslash przed 0 bywa interpretowany jako escape. VertexColor w MaterialEditingLibrary łącz przez domyślny pin (''); nazwa RGB nie działa dla tego węzła.
- Testy Unreal mogą długo inicjalizować Zen/DDC; sprawdzaj log projektu, nie uruchamiaj równoległych instancji tylko dlatego, że stdout jest jeszcze pusty.

Przykładowy test headless po udanym buildzie:
~~~powershell
& "$e\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $u '-ExecCmds=Automation RunTests Sirroh.PWG.SpawnGeometryAudit' '-TestExit=Automation Test Queue Empty' -unattended -nop4 -nullrhi -nosplash -stdout -FullStdOutLogOutput
~~~
Weryfikuj Test Completed / Result={Success}, faktycznie znalezione i wykonane testy oraz exit code. Dobieraj też Sirroh.PWG.StreamingCost i Sirroh.POI.RoomChains oraz inne testy związane z zadaniem. Testy z -nullrhi nie potwierdzają rzeczywistego obrazu; do zmian renderingu wymagaj także testu wizualnego.

## 6. Historia referencyjna PWG v2: stan projektu i rozwiązane regresje (26.11.2026)

Ostatni stan przed utworzeniem tej instrukcji: d6276b269ef4d6a29b2d61304eeb9e559443ee0b. Użytkownik potwierdził, że ostatnia poprawka cullingu prawdopodobnie rozwiązała problem.

| Problem | Rozwiązanie / punkt odniesienia |
|---|---|
| Stare platformy PWG w podziemiach, niekompatybilne z nowym parkourem, softlocki | Usunięto stare bloki pomieszczeń oraz switchback slabs i związane stare ledge actory w PWGv2Underground.cpp (fe1ee26). Nie przywracać ich. Zachowano współczesne POI/kit shafts i geometrię tuneli. |
| Śmieciowe stanowiska testowe i NPC na spawnie | Wyłączono automatyczne generowanie fixture'ów AST i treningowego NPC; jawne tryby testowe nadal dostępne (4463176). |
| Pozostałości Default level na spawnie | L_SirrohGameplay był kopią Default. Skrypt Source/Tools/cleanup_pwg_gameplay_map.py usunął 94 zweryfikowane stare aktory z mapy, pozostawił AmbientSound; backup .umap przed zapisem (e4b371d). Nie czyścić innych map/assetów automatycznie. |
| Tunel wystający z ziemi przy spawnie | Interpolacja pierwszej warstwy mogła podciągnąć podłogę nad lokalny teren. Ograniczono zwykły interpolowany floor do Height(X)-340 cm, zachowując autorskie endpointy i podłogi pokojów (7e11248); dodano audyt geometrii (e8a8dbb). |
| Teren/roślinność powierzchni widoczne w podziemiach; tunele widoczne spod powierzchni | Render mask zależny od LayerAt i bUndergroundView; stosowany przy zmianie warstwy i budowie chunków. Ukrywa powierzchnię, skały, roślinność, niebo itp. pod ziemią, odpowiednie cave/POI na powierzchni. Kolizje i fizyka pozostają niezależne; zachowano wejścia (5d63687, 70e8598). |
| Regresja: ziemia znikała również na powierzchni | SolidEarth wydzielony z Backdrop do osobnych sekcji 25–28, zawsze dostępnych do renderowania w obu domenach (z normalnym cullingiem kadru); sekcje autorskich ścian POI przesunięto od 29. Powierzchniowy mesh pozostaje widocznym komponentem, a widoczność zmienia się na rzeczywistych sekcjach draw. Nie przywracaj ukrywania całego komponentu ani całego podziemnego backdropu (d6276b2). |

Ostatni SpawnGeometryAudit przeszedł dla świata asd i dwóch nowych seedów (847, 123): powierzchnia → podziemia → nowy chunk → powierzchnia, kontrola sekcji draw, SolidEarth i niezmienionych kolizji. Ostatnia kompilacja BUILD_EXIT=0. To punkt odniesienia, nie gwarancja braku nowych regresji.

**Maskowanie przekroju podziemi:** sekcje 29–32 to osobna, bezkolizyjna maska pierwszego planu z teksturami WallMaterial odpowiednich warstw; autorskie sekcje POI zaczynają się od 33. Maska jest widoczna wyłącznie pod ziemią, a jej otwory wynikają z rzeczywistych granic pokoi i szybów. Nie łącz jej z SolidEarth (25–28), potrzebnym również na powierzchni. Cieniowanie maski jest wypiekane w vertex color podczas budowy chunka (PWGv2Underground.cpp): EdgeShade=0.85, ShadeRange=100 cm, pełna czerń poza zasięgiem. Dziel maskę w obu osiach (20 cm w pasie gradientu), szczególnie przy pionowych krawędziach szybów; duże, głębokie obszary pozostają jednolicie czarne. Zwykły M_PWGv2_Tiled nie odczytuje vertex RGB, więc maska używa osobnego M_PWGv2_SolidCutaway, z identycznym atlasem i Tint oraz mnożeniem koloru przez VertexColor. Asset generuje Source/Tools/create_pwg_cutaway_material.py; nie modyfikuj zwykłego materiału. Sprawdzaj połączenie grafu i przypisanie parent material, nie tylko dane mesha. Odległość do granic pokoi i szybów jest liczona w X/Z, także z sąsiednich chunków. Zachowaj kolizje i culling. SpawnGeometryAudit sprawdza geometrię maski, otwarte przejścia i widoczność; wspólne krawędzie quadów liczą się jako zasłonięte. Zmiana nie wymaga nowego świata. Uwaga: Unreal może zwrócić TEST_EXIT=0 także przy Result={Fail}; zawsze sprawdzaj wynik testu w logu.

**Oświetlenie ścian podziemi:** tła POI (karty APOIKitBlock i projektowane sekcje PWG od 33) oraz tylne ściany jaskiń/szybów korzystają z osobnych materiałów Default Lit: M_KitImageFit_LitBackground i M_PWGv2_BackgroundLit. Skrypt Source/Tools/create_pwg_lit_backgrounds.py kopiuje oryginalne grafy UV/atlasu/alpha, przekierowuje kolor do Base Color, zeruje Emissive/Metallic/Specular i ustawia Roughness=1. Nie zmieniaj globalnych materiałów ani maski SolidCutaway. Wszystkie PNG APOIKitBlock (przód/góra/dół) używają lit zamiast unlit; POIImageLighting.h konwertuje też sloty natywnych/streamowanych aktorów z materiałami PNG o kontrakcie ImageTexture/Tint/UVRect, zachowując parametry. Nie pomijaj poziomów bez ArtTheme. SolidEarth pozostaje widoczne w obu domenach, ale podczas przejścia pod ziemię zmienia shader na lit; na powierzchni wraca oryginalny. Nie zastępuj reakcji na prawdziwe światło emisją.

## 7. Referencyjna mapa kodu PWG v2 i invariants integracji

- W historycznym stanie PWG v2 aktywny generator to APWGv2Generator, nie stary APWG_Generator. Weryfikuj aktualny generator przed zmianą. Szukaj w Source/Sirroh_Reimagineg_v3/{Private,Public}/Procedural_World_Generator. PWGv2Generator.cpp: budowa powierzchni, streaming, zapis/plan; PWGv2Underground.cpp: LayerFloor, LayerCeiling, LayerAt, UpdateCutaway, jaskinie, szyby; PWGv2Decorations.cpp: roślinność, materiały, ApplyChunkLayerVisibility, UpdateGameplayView; PWGv2Plan.cpp i PWGv2AuthoredPOI.cpp: plan i autorskie POI.
- Private/PWG/PWGGameMode.cpp: uruchamianie świata i testowe fixtures; PWGSidescrollerCamera.cpp: kamera i culling kadru; PWGEnvironmentV2.cpp: niebo, pogoda, oświetlenie/atmosfera.
- Private/POI: APOIShaft, APOIKitBlock, autorska geometria, traversal, dormancy i testy. Nie myl starego APWGLedgeActor z obecnym systemem AST ParkourActor/BPI_ParkourActor. Nie twórz zwykłych bloków z kolizją jako zamiennika parkourowych obiektów.
- Render culling, symulacja, kolizja i dormancy to różne mechanizmy. Nie wyłączaj kolizji/ticków tylko po to, żeby coś przestało być widoczne. Pamiętaj o aktorach przenoszonych przez gracza oraz elementach POI tworzonych asynchronicznie.
- Budowa chunków jest kosztowna; unikaj globalnego przebudowywania świata co klatkę. Zachowuj deterministyczność, asynchroniczną budowę kolizji, poprawną własność aktorów na granicach chunków i przywracanie stanu po streamingu.
- Zachowuj istniejący styl graficzny i parametry materiałów. Przy zmianach świateł/ognia nie zastępuj proceduralnych efektów statycznymi atrapami, nie zmieniaj niezwiązanych elementów.
- Przed nową implementacją przeczytaj powiązane aktualne pliki oraz Source/Docs. Historyczne checkpointy mogą być nieaktualne — porównaj z kodem.

## 8. Sposób komunikacji i definicja ukończenia

Użytkownik oczekuje pracy, nie wielokrotnego opisywania planu ani meldunków o nieukończonych etapach. Ogranicz komunikaty do niezbędnego minimum. Nie pytaj o informacje, które już są w repo, Drive lub w poleceniu. Nie zgaduj i nie przedstawiaj hipotezy jako potwierdzonego faktu.

Zadanie zmieniające grę jest gotowe do testów użytkownika dopiero po zapisaniu zweryfikowanego commita, wdrożeniu właściwych plików, udanej kompilacji i adekwatnych dostępnych testach. Przy zmianach wyłącznie dokumentacyjnych wystarczy zweryfikowany commit i kontrola diffu. Gdy coś blokuje pracę, podaj dokładną przyczynę, co zostało wykonane i co nie jest zweryfikowane. Nie deklaruj, że efekt wizualny działa, jeśli sprawdzono jedynie testy headless.

- W każdym raporcie końcowym jednoznacznie napisz, czy do testowania zmian trzeba utworzyć nowy świat, czy wystarczy wczytać istniejący zapis (oraz czy konieczny jest restart gry). Jeśli nie masz pewności, zaznacz to.
- Aktualizuj AGENTS.md o trwałe zasady pracy i narzędzia. Wiedzę techniczną o błędach prowadź w Bugs&Solutions.md, a decyzje projektowe i postęp w TheGreatPlan.md. Nie powielaj przejściowych logów.

**Jeśli rozumiesz zasady pracy, zapytaj, na czym polega twoje zadanie, jeśli jeszcze go nie otrzymałeś.**

## 9. Referencyjny checkpoint Visual Foundation — etap 1 (26.11.2026, World & Sword)

Użytkownik zaakceptował etap 1 (Visual Foundation + Unified Underground Background). Stabilny kod: `checkpoint/visual-foundation-stage-1-stable-20261126` / 324423826fd2eab99b1ffcd59016df89a125822b; backup main sprzed scalenia: `backup/main-before-visual-foundation-20261126` / ec277fff3ac25a6dcc6fad75e6ad462dfc05ea89. Wyniki i kolejne commity w progress.md. Końcowy audyt 18 zmienionych plików modułu lokalnie: 0 rozbieżności; cztery materiały postprocess zabezpieczone w [checkpoint Drive](https://drive.google.com/drive/folders/1CrTHA9pVeniSY8CevoKzv4y1q_Fz6Wzm). Nie nadpisuj ani nie usuwaj poprzednich wersji assetów.

- Domyślny `Underground_Stylized` (FPWGVisualProfile w PWGEnvironmentV2.h); powierzchnia i fallback Legacy. Jeden aktywny MID w GlobalDepthAtmosphere, nie dwa pełnoekranowe passy. Legacy = historyczny shader fizycznej głębokości względem Pawn, NIE stara geometria tła. Aktualny SemanticPOI = role 201 rear / 202 cutaway / 203 gameplay / inne neutralne; maski wymagają zgodności SceneDepth i CustomDepth. Różnicowanie fizycznej głębi w stylizowanym trybie ograniczone do składnika mgły tła, ProfileOrigin jest originem generatora. NeutralPadding i FrontRange pozostają nieaktywne w aktualnym shaderze. Zachowaj presety i F7. Wyłącznie rear ma artystyczny ambient po tonemappingu, nie traktuj go jako fizycznego światła. Nie ruszaj istniejących stencilów gracza i innych systemów.
- Unified Background: Natural domyślny, Architectural ten sam fundament (rozbudowa przyszła), Enclosed zachowuje tło autorskie. Konfiguracja APWGv2Generator.BackgroundMode / BackgroundModesBySection, nie dodawaj pola do zapisu FPOIShaftRow. Backdrop/ShaftWalls wspólna funkcja głębokości, UV, normalne i materiał warstwy 1; szyb uzupełnia tylko brakujące fragmenty ścian, karty Background są ukrywane wizualnie bez zmiany kolizji. SolidEarth, SolidCutaway, traversal, portale i plan nie mogą ulec regresji. 
- Testy 4/4 Success i RHI Natural/Enclosed/Audit na kopii asd; szczegóły w progress.md. Pełny cook, ręczna obsługa F7, translucencja, wszystkie seedy/POI i koszt izolowanego passu nadal niezweryfikowane. Do kolejnego etapu wymagany osobny backup i feature branch. Procedural Depth Layers (etap 2, krok 04 z pakietu) nie zostały rozpoczęte. Zadanie przyszłe: kontrolowane dodatkowe przestrzenne warstwy, połączenie roli z fizyczną głębokością Y dla jasności, kontrastu, desaturacji, tintu i mgły, bez utraty przyjętego checkpointu. Nie rozpoczynaj automatycznie bez polecenia użytkownika.


## 10. Trwała pamięć projektowa — obowiązkowa

Przed każdym zadaniem sprawdź aktualność i zapoznaj się z `AGENTS.md`, `Bugs&Solutions.md` oraz `TheGreatPlan.md`, `TheGreaterPlan.md` i `CONDUCTORS.md` z właściwej gałęzi. W razie różnic z aktualnym kodem sprawdź źródła i nie traktuj historycznego wpisu jako dowodu stanu bieżącego. Najnowsza wyraźna decyzja użytkownika ma pierwszeństwo; odnotuj ją w planie.

- Przed implementacją: określ cel, powiązane identyfikatory planu/błędów, kryteria akceptacji i potencjalne regresje. Przeczytaj wcześniejsze nieudane podejścia. Nie powtarzaj ich bez nowej hipotezy i sposobu jej sprawdzenia.
- Podczas pracy: zapisuj istotne błędy, dowody, diagnozy i wyniki prób w Bugs&Solutions.md. Hipotezy odróżniaj od potwierdzonych przyczyn; nie usuwaj informacji o nieudanych rozwiązaniach tylko dlatego, że nowsze działają.
- Po każdej istotnej iteracji (także nieudanej lub zablokowanej): uaktualnij stan odpowiednich elementów TheGreatPlan.md i rejestr błędów, jeśli pojawiła się użyteczna wiedza. Podawaj rzeczywiste SHA, ścieżki logów, wyniki testów i referencje wizualne, o ile są dostępne. Nie wpisuj fikcyjnych danych ani sekretów; repo jest publiczne.
- Weryfikuj osobno kompilację, zachowanie w grze, wydajność i efekt wizualny; zaliczenie jednego testu nie oznacza zaliczenia pozostałych. Odbiór użytkownika zapisuj wyłącznie po jego faktycznej akceptacji.
- Przy zmianie kontekstu lub końcu sesji zapisz aktualny checkpoint, blokery, nieukończone działania oraz następny konkretny krok. Nowy agent ma móc kontynuować bez rekonstrukcji poprzedniego chatu.
- Zatwierdzaj aktualizacje dokumentów w rzeczywistych commitach GitHub (najlepiej razem z powiązaną zmianą, lub w osobnym commicie dokumentacyjnym). Jeżeli wynik testu wymaga odwołania do istniejącego SHA, zapisz go po commicie kodu. Weryfikuj diff i odczyt z repo.
- Nie rozbudowuj samowolnie uzgodnionego zakresu gry. Propozycje i decyzje zaakceptowane muszą być rozróżnione; plan nie jest upoważnieniem do automatycznego rozpoczynania kolejnych etapów.


## 11. Performance & Multiplayer First — obowiązkowe

Optymalizacja, skalowalność streamingu i poprawna replikacja multiplayer są warunkami każdej implementacji PWG v3 od pierwszego prototypu, nie końcowym etapem. Stosuj kontrakty i kryteria sekcji 9 TheGreatPlan.md. Nie buduj osobnej, niesynchronizowanej ścieżki single-player, nie twórz Actorów per komórka terenu i nie zakładaj, że ten sam seed wystarczy do synchronizacji dynamicznego świata. Zanim zmienisz mechanizm sieci AST, wykonaj audyt i uzgodnij migrację. Weryfikuj budżety CPU/GPU/RAM/sieci, deterministyczność, autorytet serwera, AOI per klient, late join/reconnect, zmiany na granicach chunków i niezależną eksplorację graczy. Przy zmianach wpływających na multiplayer lub wydajność zapisz rzeczywiste pomiary oraz testy serwer–klient; brak testu oznacz jako niezweryfikowany. Nie deklaruj spełnienia budżetów bez pomiarów.


## 12. Traversal First — obowiązkowe

Stosuj sekcję 10 TheGreatPlan.md. Przechodniość świata bazowego i kompatybilność AST Parkour/Vault/Climb muszą być sprawdzane od pierwszego prototypu. Nie generuj ParkourActor, komponentu spline/kolizji ani replikowanego obiektu per piksel lub potencjalny uchwyt naturalnego terenu. Zachowaj istniejące animacje, IK, wybór akcji, Mover i ręczne POI; zmiana kontraktu wykrywania wymaga audytu wszystkich konsumentów oraz testów runtime i multiplayer. Nie deklaruj przechodniości wyłącznie na podstawie flood-fill, testu geometrii czy znalezienia punktu. Mierz koszt zapytań, liczbę obiektów, cache i aktualizacje dirty regionów; weryfikuj zniszczenie uchwytu w trakcie animacji. Nie usuwaj działających adapterów przed akceptacją rozwiązania. Parametry ruchu odczytaj/zmierz, nie zgaduj.


## 13. Sandbox First — obowiązkowe

Stosuj sekcję 11 TheGreatPlan.md. PWG v3 rozwijaj jako niezależny system opt-in obok PWG v2, najlepiej w osobnym pluginie i dedykowanej mapie testowej z własnym GameMode oraz odrębnymi zapisami. Testuj bez menu (PIE, standalone, automatyzacja i multiplayer odpowiednio do zadania), zachowując rzeczywistą postać i mechaniki AST. Nie przełączaj produkcyjnego generatora, mapy startowej, menu ani zapisów. Wspólne assety i systemy chronić; zmiany niezbędne dla v3 odseparować lub uzgodnić i testować regresje v2. Przed implementacją zabezpiecz kod i pliki lokalne w odzyskiwalnym checkpointcie. Izolacja pluginu nie jest gwarancją braku regresji: weryfikuj build i dotychczasową ścieżkę gry; w razie braku bezpiecznej izolacji wstrzymaj operację i zgłoś BLOCKED; nie twórz osobnej kopii projektu bez decyzji użytkownika. Integracja produkcyjna i migracja zapisów wyłącznie po jawnej akceptacji użytkownika.


## 14. Gameplay Verification First — obowiązkowe

Stosuj sekcję 12 TheGreatPlan.md. Użytkownik zezwala na dowolną uzasadnioną liczbę testów ReMCP; nie oszczędzaj sztucznie iteracji, ale respektuj faktyczne limity narzędzi i bezpieczeństwo danych. Przy zmianach mechaniki uruchom grę w Sandbox/PIE/standalone i faktycznie steruj postacią przez normalne wejścia (ReMCP lub powtarzalny harness rzeczywistego inputu). Wywołanie funkcji mechaniki, teleportacja, kompilacja, test headless i odczyt stanu nie zastępują wykonania akcji przez gracza. Potwierdź wynik zrzutami/klatkami i odpowiednią telemetrią; przy multiplayerze wykonaj test host–klient, sprawdź zachowanie obu stron. Naprawiaj wykryte problemy i powtarzaj testy z uzasadnieniem; zapisuj wyniki, dowody, SHA i ryzyka. Brak możliwości uruchomienia lub sterowania oznacza BLOCKED/NOT_RUN, nie PASS. Nie deleguj na użytkownika testów, które możesz wykonać samodzielnie. Odbiór wizualny i akceptacja pozostają po stronie użytkownika. Nie steruj niewłaściwym oknem ani nie zamykaj sesji użytkownika bez uzgodnienia.


## 15. Docelowe decyzje PWG v3 — 2D, destrukcja i regeneracja

Stosuj sekcję 13 TheGreatPlan.md (DEC-008–011). Najnowsza decyzja użytkownika zastępuje historyczne założenia trzech pasm i fizyki 3D wyłącznie dla PWG v3. Gameplay i fizyka X/Z; Y tylko wizualne. Pełna destrukcja terenu i konstrukcji jest celem, a narzędzia destrukcji wymagają wcześniej uzyskanych zdolności traversal. Nie narzucaj wyjątków i nie obiecuj przechodniości po każdej dowolnej destrukcji; uzgodnij politykę ratunkową. Regeneracja świata przywraca deterministyczną bazę wyłącznie w regionach bez graczy, z zachowaniem progresji i możliwością ochrony ważnych oraz zajętych stref (DEC-012); interwał i szczegóły ochrony wymagają decyzji. Nie usuwaj zapisów v2 ani danych gracza. Dobierz rozdzielczość i budżety na podstawie benchmarków; Rain World od pierwszego prototypu. Historyczne sekcje v2 są referencją, nie nakazem przenoszenia ich mechanik Y do v3.


## 16. Szczegółowy plan wykonawczy

Przeczytaj [TheGreaterPlan.md](TheGreaterPlan.md) przed rozpoczęciem zadania. To aktualny szczegółowy plan kroków GP-xxx, rozwijany na podstawie TheGreatPlan.md. Najnowsze jawne decyzje użytkownika mają pierwszeństwo, TheGreatPlan.md przechowuje ich rejestr, Bugs&Solutions.md wiedzę o błędach. Aktualizuj wszystkie właściwe dokumenty po istotnej iteracji; nie uznawaj proponowanych rozwiązań za zatwierdzone. Nie przeskakuj bramek ani nie rozpoczynaj etapów bez uzgodnienia. Regeneracja nigdy nie może zatwierdzić zmian w regionie zajętym przez któregokolwiek gracza; uwzględniaj strefy wyłączone z regeneracji. Szczegóły ochrony stref są na później, ale kontrakt danych ma umożliwić ich dodanie bez przebudowy.


## 17. Dyrygenci i ciągłość kontekstu — obowiązkowe

Stosuj [CONDUCTORS.md](CONDUCTORS.md) na każdym etapie GP-xxx. Jeden Dyrygent koordynuje wszystkich wykonawców etapu i utrzymuje aktywny kontekst skoncentrowany na szczegółowym planie, statusach, decyzjach, zależnościach i dowodach akceptacji. Pełne raporty, logi i techniczne iteracje pozostają w oddzielnych dokumentach wykonawców; odczytuj tylko potrzebne dowody, zachowując niezależną weryfikację. Wykonawcy przed utratą kontekstu zapisują zweryfikowany handoff i przekazują zadanie do kolejnego chatu z tym samym ID, bez równoległego zapisu. Nie przenoś pełnych rozmów do Dyrygenta. Awaryjny handoff Dyrygenta dopuszczalny w razie rzeczywistego ryzyka utraty kontekstu, z zachowaniem jednego aktywnego koordynatora. Szczegóły raportowania, dokumentacji i odpowiedzialności w CONDUCTORS.md.

## 18. DEC-014 — zakończenie GP-000
**DEC-014 — 2026-11-29 (decyzja użytkownika):** GP-000 zaakceptowany jako audyt zakończony z istniejącymi usterkami i niepełnym pokryciem testów. Użytkownik świadomie akceptuje odstępstwo od pełnej bramki G (E-BASE i E-D02 FAIL); nie zamieniamy historycznych FAIL/BLOCKED/NOT_RUN na PASS. Nie poświęcamy kolejnych etapów na osobne naprawy PWG v2 tylko po to, aby zaliczyć baseline. PWG v3 ma być zaprojektowany lepiej, bez dziedziczenia wadliwej architektury v2. Wykryte defekty pozostają otwartymi referencjami i wymaganiami regresji dla nowych systemów. Ochrona v2, produkcyjnych zapisów, backupu i opt-in nadal obowiązuje. Ewentualna konieczna zmiana współdzielonego kodu AST wymaga uzasadnienia, celowanego checkpointu, uzgodnienia zakresu oraz rzeczywistej regresji v2. Użytkownik zatwierdza przejście do planowania GP-010 przez nowego Dyrygenta; bramki GP-010 i dalszych etapów nie zostają zniesione.

## 19. Powiadomienia głosowe, fokus pulpitu i checkpointy — obowiązkowe

Ustalenie użytkownika z 2026-11-29, zaktualizowane 2026-11-30. Obowiązuje wykonawców i Dyrygentów. Najnowsza zasada rozszerza wcześniejszą politykę głosu wyłącznie przy wymaganej reakcji. Szczegóły cyklu pracy: CONDUCTORS.md §9.

### 19.1. Powiadomienia głosowe przez ReMCP

Wysyłaj krótkie komunikaty głosowe po polsku przez ReMCP. **Obowiązkowo informuj głosem przed przejęciem pulpitu i po jego faktycznym zwolnieniu, również gdy nie jest potrzebna odpowiedź użytkownika.** Głos służy również do informowania o istotnym postępie podczas zajmowania pulpitu oraz do zgłaszania wymaganych decyzji, czynności i opcjonalnej pomocy. Podaj ID zadania, stan pulpitu i oczekiwaną czynność, jeśli istnieje. Agent może nadać meldunek podczas trwającej odpowiedzi i dalej wykonywać niezależne prace, jeśli nie wymagają tej reakcji; nie udawaj jednak samoczynnego wznowienia po zakończeniu odpowiedzi. Stosuj następujące przypadki:

| Zdarzenie | Komunikat (przykład; dodaj ID zadania, jeśli pomaga rozróżnić agentów) |
|---|---|
| SUCCESS — zakończone zadanie, użytkownik musi przekazać raport, odebrać wynik lub wydać kolejne polecenie | „Zakończyłem zadanie. Przekaż raport Dyrygentowi.” |
| DECISION — niezbędna decyzja użytkownika | „Potrzebuję Twojej decyzji, aby kontynuować pracę.” |
| BLOCKED — rzeczywisty blocker wymagający działania użytkownika | „Potrzebuję Twojej pomocy. Sprawdź instrukcję w czacie.” |
| DESKTOP_REQUEST — tylko konieczne rzeczywiste przejęcie fizycznego inputu/fokusu, bezpośrednio przed przejęciem | „Zadanie [ID]. Teraz uruchamiam test Unreal. Puść klawiaturę i mysz.” |
| OPTIONAL_HELP — konkretna, dobrowolna akcja użytkownika w grze, gdy automatyzacja ma trudność | „Zadanie [ID]. Jeśli możesz, przejmij wskazane okno hosta i spróbuj uderzyć drugą postać. To opcjonalne.” |
| DESKTOP_RELEASE — obowiązkowo po rzeczywistym zwolnieniu pulpitu, również podczas pracy i przed przerwą | „Zakończyłam testy sterowania. Możesz znowu korzystać z komputera.” |
| DESKTOP_PROGRESS — istotny etap testów przy nadal zajętym pulpicie | „Zadanie [ID]. Zakończyłam test [A], przechodzę do [B]. Etap [X/Y], nadal potrzebuję dostępu do pulpitu.” |
| CHECKPOINT — kończąca odpowiedź, użytkownik musi napisać „Kontynuuj” | „Zapisałem postęp. Napisz kontynuuj, aby wznowić pracę.” |

Gdy pulpit jest zajęty, melduj głosowo zakończenie istotnego testu i przejście do następnego, podając X/Y, jeśli liczba etapów jest znana, oraz jednoznacznie czy nadal potrzebujesz pulpitu. Przy dłuższym zajęciu pulpitu podaj zwięzły meldunek orientacyjnie co 5 minut, jeśli wcześniej nie było istotnego komunikatu. Nie wymyślaj numeracji ani wyników. Poza slotem pulpitu można głosowo informować o ważnych kamieniach milowych; nie nadawaj przy każdej kompilacji, drobnym teście, commicie ani rutynowym postępie. Zapis checkpointu lub raportu sam w sobie nie jest powodem do zatrzymania pracy. Raportuj i kontynuuj, gdy nie potrzebujesz decyzji, interwencji ani przerwy technicznej. OPTIONAL_HELP nie jest blockerem i nie wymaga zakończenia odpowiedzi ani obowiązkowego potwierdzenia. Użytkownik może nie odpowiedzieć; po krótkim, ograniczonym oknie obserwacji kontynuuj niezależne prace i oznacz nieodbytą próbę NOT_RUN/BLOCKED zgodnie z jej rzeczywistym statusem. Nie zapętlaj prośby. Jedno zdarzenie = jeden komunikat; przy zbiegu zdarzeń połącz treść w jeden krótki komunikat, bez mylącego SUCCESS dla PARTIAL/BLOCKED. Nie powtarzaj zapętlonych alertów ani standardowych dźwięków Windows. Tekst w czacie jest zawsze nadrzędnym kanałem informacji; głos nie zastępuje raportu ani potwierdzenia użytkownika.

Preferuj dostępne lokalne komunikaty Clementine zgodnie z dokumentacją repozytorium https://github.com/SirRosa/Clementine---Voice-and-Body; dla dynamicznego tekstu lub braku odpowiedniego nagrania użyj dostępnego polskiego syntezatora Windows (preferowany Microsoft Paulina). Wcześniejszy test ReMCP raportował wykonanie mowy, ale słyszalność nie została niezależnie potwierdzona. Przykład PowerShell do wykonania przez ReMCP (nie wymaga uruchamiania Narratora ani przejęcia fokusu):
~~~powershell
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
try {
    $v = $s.GetInstalledVoices() | Where-Object { $_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL' } | Sort-Object -Property @{Expression={ $_.VoiceInfo.Name -notlike '*Paulina*' }}
    $voice = $v | Select-Object -First 1
    if (-not $voice) { throw 'Brak dostępnego polskiego głosu SAPI' }
    $s.SelectVoice($voice.VoiceInfo.Name)
    $s.Speak('Zakończyłem pracę. Oczekuję dalszych instrukcji.')
} finally { $s.Dispose() }
~~~
Sprawdź dostępność urządzenia i rzeczywisty wynik polecenia. Nie zmieniaj głośności systemowej, domyślnego urządzenia audio ani konfiguracji Narratora. W razie braku głosu, błędu ReMCP lub niedostępnego dźwięku zgłoś to tekstowo i kontynuuj, o ile właściwe zadanie jest możliwe; nie odtwarzaj zastępczych systemowych beepów. Nie deklaruj, że użytkownik usłyszał komunikat, jeśli nie potwierdził. Nie modyfikuj nowego systemu syntezy ani nie instaluj zależności bez osobnego polecenia.

### 19.2. Wyłączny slot pulpitu dla real input

- Prace na GitHubie, odczyty, kompilacje, testy headless i inne operacje niewymagające aktywnego okna nie wymagają oddania pulpitu. Nie odbieraj fokusu użytkownikowi bez potrzeby. Slot lokalnego UE i ochrona danych nadal obowiązują niezależnie od fokusu.
- Przygotuj wszystkie skrypty, parametry, izolację, staging i kompilację przed DESKTOP_REQUEST. Przy widocznym uruchomieniu gry/Unreal Editor w tle nie wymagaj DESKTOP_REQUEST ani idle check z powodu samego okna; stosuj je tylko gdy rzeczywiście potrzebujesz przejąć fizyczny input/fokus. Jeśli sesja jest już otwarta, nadaj prośbę dopiero bezpośrednio przed faktycznym przejęciem fokusu/inputem. Nie rezerwuj pulpitu na kilka minut przygotowań, kompilację ani oczekiwanie na narzędzia. Bezobsługowe kompilacje/commandlety/headless, które nie przejmują fokusu, nie wymagają oddania pulpitu. Jeśli gotowy start nie może nastąpić, zwolnij pulpit i ponów prośbę dopiero przed realnym startem. W czacie określ zakres i nadaj DESKTOP_REQUEST. Wskaż oczekiwane okno/okna oraz zakres testu. Użytkownik 2026-11-29 udzielił stałej zgody na przejęcie przydzielonego slotu pulpitu po powiadomieniu głosowym; nie wymagaj kolejnego potwierdzenia w czacie. Po rzeczywiście wykonanym komunikacie daj użytkownikowi krótką chwilę na zwolnienie klawiatury i myszy, sprawdź właściwe okno i brak oznak aktywnego wejścia użytkownika. Jeśli komunikat nie został wykonany, użytkownik pracuje nadal, cofnął zgodę lub Windows odmawia aktywacji, wstrzymaj input; poproś o konkretną czynność tylko w razie potrzeby. Zgoda nie obejmuje obcych aplikacji, obejścia ochrony Windows ani slotu innego wykonawcy.
- Wyłącznie podczas rzeczywistego przydzielonego fizycznego inputu użytkownik nie minimalizuje okien testowych ani nie używa klawiatury/myszy; testy w tle nie wymagają tej bezczynności. Agent sprawdza PID, HWND i rzeczywisty foreground przed wysłaniem wejścia i po zmianie okna, zwłaszcza host/klient. W razie utraty fokusu zatrzymuje fizyczny input, bezpiecznie zwalnia własne przytrzymane klawisze, zapisuje stan, nie wysyła wejść do obcych okien i nie obchodzi ochrony Windows. Wznawia po odzyskaniu uzgodnionego, zweryfikowanego fokusu; jeśli użytkownik odzyskał pulpit, ponawia DESKTOP_REQUEST przed wznowieniem zgodnie z powyższą stałą zgodą; w razie niejasności lub cofnięcia zgody czeka na potwierdzenie.
- **Automatyczne przełączanie okien ReMCP (ustalenie użytkownika 2026-11-30).** W przydzielonym slocie pulpitu agent samodzielnie aktywuje właściwe okno zamiast domyślnie prosić użytkownika o zmianę fokusu. Użyj `list_windows` do identyfikacji aktualnego PID/HWND, następnie `window_focus` z dokładnym ID i PID, a po operacji ponownie sprawdź aktywne okno oraz rzeczywisty foreground przed wysłaniem inputu. Zwalniaj własne klawisze przed planowanym przełączeniem. Nie uznawaj samego komunikatu narzędzia o sukcesie za dowód zmiany fokusu. Dopiero gdy próba automatyczna nie powiedzie się lub odczyt nie potwierdzi właściwego okna, wstrzymaj input i poproś głosowo użytkownika o aktywację konkretnego okna z ID zadania. Nie obchodź zabezpieczeń ani nie przejmuj obcej sesji. Weryfikacja rzeczywista GP-010-E2, run `20261130-GP010E2-MP-B01`: klient → host → klient → host, **3/3 PASS**, bez interwencji użytkownika, przy zachowanej geometrii okien; dowód: [checkpoint E2](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/commit/aa94a3da6ccd72b6d0bad98596648b8419a75480). Wynik potwierdza działanie zewnętrznego ReMCP, nie automatyczną aktywację przez sam harness. `window_move_resize` i `window_maximize` wymagają odrębnej weryfikacji odczytem geometrii; nie zmieniaj okien podczas benchmarku ani trzymania klawiszy. Zasada nie zastępuje DESKTOP_REQUEST, przydziału slotu ani guardów.
- Po zakończeniu/bezpiecznym wstrzymaniu testu zwolnij własne wejścia i faktycznie oddaj pulpit; zakończ tylko własne sesje, jeśli wymaga tego zakres. Potwierdź DESKTOP_RELEASE obowiązkowo głosowo i tekstowo. Powiedz jednoznacznie, że użytkownik może wrócić do pracy. Jeżeli inny agent nadal posiada slot pulpitu, nie ogłaszaj pełnego zwolnienia: wskaż, że zwalniasz własny zakres, ale pulpit pozostaje zajęty. Przy kolejnej potrzebie fizycznego inputu nadaj nowy DESKTOP_REQUEST. Nie deklaruj zwolnienia, gdy nadal wysyłasz input lub potrzebujesz wyłączności. Nie zamykaj cudzych okien.

### 19.3. Dobrowolna pomoc i obserwowalne testy — ustalenie użytkownika 2026-11-29

- Agent może podczas pracy poprosić głosowo o konkretną krótką akcję w grze, np. ruch, interakcję, atak jednej postaci na drugą, aktywację wskazanego okna. Podaj rolę, akcję i że pomoc jest opcjonalna. Przed oddaniem sterowania zwolnij wszystkie własne klawisze, wstrzymaj własny input, wyznacz dokładne okno i czas obserwacji. Nie steruj równocześnie z użytkownikiem. Nie wymuszaj odpowiedzi tekstowej; sprawdzaj rzeczywiste zdarzenia/telemetrię w ograniczonej próbie. Brak pomocy nie zatrzymuje innych testów. Nie deklaruj automatycznego PASS z samej prośby ani relacji użytkownika; rozróżnij realną akcję manualną od automatycznej. Wznowienie fizycznego inputu agenta zgodnie z §19.2 (nowy DESKTOP_REQUEST, idle/focus check).
- Domyślny widoczny test SP: zmaksymalizowane okno gry lub pełnoekranowe okno bezramkowe na monitorze użytkownika; nie małe okno. Domyślny widoczny MP (host+client): dwa niemaksymalizowane, nieprzykrywające się okna, host w lewej połowie, klient w prawej połowie dostępnego obszaru tego samego monitora. Ustal rzeczywiste work area, DPI i rozmiar klienta okna; zweryfikuj PID/HWND, położenie, widoczność i przechwytywanie obu. Nie minimalizuj drugiego okna ani nie zasłaniaj go hostem. Preferuj taki układ, by użytkownik mógł obserwować oba gameplaye. Nie zmieniaj globalnych ustawień ekranu/produkcyjnej konfiguracji. Ograniczenia narzędzia/hardware lub konkretny cel testu uzasadniają jawnie opisany wyjątek.
- Przy MP, gdy istnieje rzeczywisty odczyt ping/RTT i stanu sieci, pokaż go czytelnie w obu widokach lub dostępnej diagnostyce; nie wyliczaj RTT z samej wizualnej obserwacji, nie udawaj zewnętrznego pingu w loopback. Użytkownik może zgłosić desync, co stanowi wskazówkę do sprawdzenia telemetrii. Brak dodatkowego HUD nie blokuje niezależnych testów.
- Benchmarki mają odrębny, jawny profil stałej rozdzielczości renderowania, trybu okna, jakości i workloadu zgodny z B/E. Jeśli układ pełnego/połówkowego ekranu zmieni warunki renderowania, wykonaj osobny test obserwacyjny lub oznacz odrębną konfigurację; nie mieszaj metryk z różnymi rozdzielczościami/DPI/oknami. Rejestruj faktyczną rozdzielczość i tryb, pozycje i role okien. Nie poświęcaj bezpieczeństwa inputu ani porównywalności benchmarku dla układu wizualnego.

### 19.4. Ciągłość pracy

Stosuj cykl około 15 minut na jedną odpowiedź zgodnie z CONDUCTORS.md §9. Zabezpieczaj postęp również wcześniej, po istotnej zmianie lub przed ryzykowną operacją. Przy przekroczeniu budżetu, rozłączeniu lub ryzyku utraty kontekstu priorytetem jest trwały checkpoint, weryfikowalny stan i możliwość wznowienia bez powtarzania zadania. Nie deklaruj automatycznego wznowienia ani monitorowania w tle bez rzeczywistego mechanizmu; samo „Kontynuuj” użytkownika ma wystarczyć do wznowienia.

## 20. Tempo realizacji, MP First i samodzielność — obowiązkowe od GP-020

Decyzja użytkownika 2026-11-30 po GP-010: kolejne etapy mają być wyraźnie szybsze i mniej rozdrobnione. Obowiązuje CONDUCTORS.md §10. Nie przekształcać naprawy lub implementacji w serię audytów, faz i akceptacji pośrednich. Testować realny efekt i istotne regresje, nie dublować zaakceptowanych macierzy bez przyczyny.

- **MP First:** domyślnie jedna izolowana sesja listen server + klient; testować mechanikę hosta i klienta oraz autorytet/replikację. Jeżeli istniejący harness i bramki gotowości na to pozwalają, zacząć od hosta i dołączyć klienta bez restartu. W przeciwnym razie uruchomić host i klient zgodnie z kontraktem. Nie zmieniać bez potrzeby harnessu tylko dla tego układu. W tej samej sesji grupować kompatybilne próby. Host bez klienta nadal jest listen server, a nie rzeczywistym standalone. Nie oznaczać takich wyników jako SP PASS.
- Oddzielny standalone jest uzasadniony dla ścieżek zależnych od NetMode, startupu/possession, lokalnych zapisów i innych rzeczywistych różnic, niezależnych benchmarków SP lub konkretnej regresji. Wymagać krótkiej, jawnej przyczyny, a nie pełnego powtórzenia testów MP. Jeżeli mechanika nie dotyczy sieci, adekwatny test offline/standalone może być tańszy. Nie wymuszać kosztownego MP dla testów czystych danych.
- Wykonawca ma samodzielnie diagnozować, poprawiać, kompilować i testować w swoim przydzielonym zakresie. Raport dla Dyrygenta wyłącznie po zakończeniu zadania albo przy realnej przeszkodzie wymagającej poważnej decyzji (w tym koniecznym przekazaniu własności). Zwykłe checkpointy, problemy techniczne możliwe do samodzielnej naprawy i „Kontynuuj” pozostają w chacie wykonawcy. Nie żądać od użytkownika przekazywania tych meldunków Dyrygentowi.
- Zachować rzeczywiste testy gameplayu, wyłączny slot lokalnego UE i fizycznego inputu, aktualne powiadomienia §19, integralność zapisów i backupu, izolację opt-in, licencje i dokładną identyfikację buildów. Nie zastępować szybkości rezygnacją z bezpieczeństwa, nie deklarować PASS niewykonanych testów. Wyjątki i ograniczenia udokumentować.

AST nadal jest źródłem mechanik gracza: zachować oryginalny Pawn, Mover, StateManager, akcje wejścia, animacje i kontrakt ownership przy possession/ack/unpossess (FIX-001). Dostosowywać granicę fizyki/świata do X/Z, nie tworzyć niezależnego zamiennika istniejących mechanik AST. Nie wymuszać gait ani prędkości, aby ukryć defekt integracji. GP-020 ma sprawdzić realne możliwości adaptacji przed wyborem backendu.

## Decyzja użytkownika — 2026-11-30: zasoby testów i odbiór manualny

Użytkownik znosi limity zużycia zasobów podczas testów UE (RAM, commit, CPU, GPU, VRAM, narzut runtime); odczyty i prognozy są diagnostyką, nie warunkiem startu ani automatycznego zatrzymania. Unreal rezerwuje/cache'uje zasoby, a ich wykorzystanie nie dowodzi awarii. Nie przerywaj z powodu samego progu 4 GiB/3 GiB, 20 GiB ani innych arbitralnych rezerw lub budżetów wydajności. Rejestruj faktyczne pomiary i oceniaj wymagania produktu, nie utożsamiaj przekroczenia benchmarku z blokadą wykonania testu. Zachowaj izolację, integralność zapisów, backup, wyłączność UE/BUILD, brak modyfikacji pagefile i cudzych procesów; reaguj na rzeczywistą awarię, brak możliwości alokacji, utratę sterowalności lub zagrożenie integralności danych, nie na sam odczyt zużycia. Dotyczy testów, nie przydziałów równoległej pracy ani samowolnego obciążania hosta poza zadaniem. Wcześniejsze decyzje o rezerwach są zastąpione w tym zakresie; historycznych wyników nie przepisuj.

Po automatycznej części testu MP, jeśli użytkownik prosi o odbiór manualny, pozostaw obie zweryfikowane instancje w działającej izolowanej sesji, oddaj wszystkie wejścia i fokus, wyłącz dalsze automatyczne sterowanie. Zachowaj lokalnego nadzorcę/rollback aż do rzeczywistego zamknięcia przez użytkownika lub uzgodnionego końca sesji. Zgłoś PID, build, role, aktywną rezerwację UE, stan telemetrii, sposób zakończenia i ograniczenia. Nie deklaruj zwolnienia UE/BUILD ani przywrócenia baseline dopóki sesja faktycznie działa. Jeżeli test automatyczny uszkodził sesję, nie przedstawiaj jej jako gotowej do odbioru; zapisz błąd i zorganizuj osobną działającą próbę, jeśli możliwe. Manualne obserwacje nie zastępują automatycznych bramek. Bez automatycznej kontroli pulpitu w trakcie odbioru.

## Obowiązująca aktualizacja — 2026-12-01: testy w tle i checkpoint

- Domyślna ścieżka testowania to działający, zweryfikowany mechanizm w tle (natywny lub kierowany do dokładnego HWND/PID). Nie wymagaj oddania myszy/klawiatury, idle check, przełączania okien ani fokusu tylko dlatego, że uruchamiasz widoczne okno. Samoczynna aktywacja okna przez Windows nie jest przejęciem fizycznego inputu. Zasady DESKTOP_REQUEST/RELEASE, idle i foreground dotyczą wyłącznie rzeczywistego, koniecznego przejęcia fizycznego inputu/fokusu; stosuj je wtedy zgodnie z przydziałem. Nie wysyłaj globalnego inputu ani nie przejmuj pulpitu jako domyślnego fallbacku. Jeżeli zweryfikowana ścieżka w tle zawiedzie, zdiagnozuj i zgłoś potrzebę, zamiast blokować próbę z powodu aktywności użytkownika. Nie utożsamiaj host-only AUTO z pełnym dowodem MP.
- Podczas testów UE żaden liczbowy próg zużycia zasobów (RAM/commit/CPU/GPU/VRAM) nie blokuje startu ani nie zatrzymuje próby. Pomiar służy diagnostyce; zachowaj wyłączność UE/BUILD, izolację i ochronę danych, reaguj na faktyczną awarię lub utratę sterowalności. Starsze progi w raportach i skryptach są historyczne, nie obowiązujące.
- Checkpoint maksymalnie 15 minut pracy w jednej odpowiedzi: zapisz postęp wcześniej, nie rozpoczynaj operacji bez czasu na zapis; zakończ odpowiedź po bezpiecznym checkpoincie, także gdy dostawa jest częściowa. Jeżeli nie da się bezpiecznie przerwać uruchomionej operacji, utrwal PID/log/stan i zachowaj rezerwację do rozliczenia; nie udawaj pracy w tle. Nie odkładaj kończącej odpowiedzi w oczekiwaniu na długi test. Nie powtarzaj zaakceptowanych prób bez zmiany ryzyka.
- Wiążące dokumenty projektu i decyzje wykonawcze są na aktualnym `main`. Kopie na gałęziach wykonawców są synchronizowanymi migawkami; starsze raporty są dowodami, nie nowymi przydziałami. Gdy treść jest sprzeczna, stosuj najnowszą decyzję użytkownika i aktualną dokumentację main. Nie resetuj gałęzi w celu aktualizacji dokumentacji.

## 21. Parallel First — decyzja użytkownika 2026-12-01

Obowiązuje wszystkie etapy PWG v3: szczegółowa procedura w [CONDUCTORS.md §11](CONDUCTORS.md#11-parallel-first--decyzja-użytkownika-2026-12-01-obowiązkowa-dla-wszystkich-gp). Domyślnie rozdzielaj gotowe, niezależne zadania między równoległych wykonawców GitHub/CI, początkowo preferując 2–3 na etap, gdy podział jest uzasadniony. Jeden właściciel zapisu na zakres plików i jeden integrator wspólnego kandydata; nie myl tego z jednym wykonawcą całego etapu. Pracuj na odrębnej gałęzi w przydzielonych granicach, uzgadniaj wersjonowane kontrakty bezpośrednio z właściwymi wykonawcami, dostarczaj zweryfikowane delty i kontynuuj niezależną pracę mimo cudzej blokady. Nie duplikuj pracy ani nie przejmuj cudzych zakresów bez handoffu. Zachowaj wyłączny lokalny slot UE/BUILD, ochronę zasobów, MP First, rzeczywiste testy i checkpointy. Zasada nie przyznaje samoczynnie nowych uprawnień ani nie zmienia aktywnych przydziałów; Dyrygent ocenia i ewentualnie aktualizuje je przy najbliższym naturalnym checkpoincie, bez przerywania bieżących prac.

## 22. Batch Testing First — Tester, decyzja użytkownika 2026-12-01

Pilotaż: jeden wspólny Tester GP-020 i GP-030, koordynowany przez właściwych Dyrygentów. Po ocenie rzeczywistej korzyści rozszerzenie na dalsze etapy. W zakresie pilotażu niniejsza decyzja doprecyzowuje §20–21 i wcześniejsze instrukcje samodzielnych lokalnych testów wykonawców oraz CONDUCTORS.md §10: nie dublować lokalnych prób, które zostały przydzielone Testerowi.

- Dyrygent wyznacza kryteria odbioru, priorytet i zależności pakietów, uzgadnia jeden slot UE/BUILD oraz jednego właściciela integracji. Wykonawca implementuje, samodzielnie weryfikuje kod i testy offline/CI, naprawia własne błędy. Tester odpowiada za wspólnego kandydata testowego, lokalną kompilację, uruchomienia, testy gameplayu i diagnostykę runtime; Dyrygent zachowuje odbiór techniczny. Tester nie przejmuje implementacji ani autorytetu architektonicznego.
- Wykonawca dostarcza krótki pakiet do testów: przypięty tested SHA i dokładna delta/zakres, zależności, wynik CI, konfiguracja/fixture, scenariusz, kryterium PASS/FAIL, oczekiwane dowody i sposób izolacji. Status READY_FOR_RUNTIME nie oznacza odbioru ani PASS UE. Nie rezerwuje własnego slotu tylko po to, aby powtórzyć test Testera; kontynuuje niezależne prace, nie nadpisując przypiętego kandydata.
- Tester wykorzystuje istniejącego integratora lub pełni tę funkcję wyłącznie po jawnym przekazaniu własności gałęzi testowej; nigdy dwóch równoległych integratorów. Grupuje gotowe, kompatybilne delty w jeden przypięty kandydat, sprawdza kontrakty, konflikty i adekwatne CI. Preferuje jedną kompilację i jedną izolowaną sesję MP (host + klient) dla wielu mechanik. Każdy scenariusz ma osobny wynik, rzeczywiste dowody i powiązanie z SHA/buildem/konfiguracją. Wspólny start nie dowodzi wszystkich funkcji.
- Nie czekać na komplet wszystkich wykonawców, jeśli opóźnia to ścieżkę krytyczną. W razie konfliktu/błędu kompilacji odizolować wadliwą deltę przez bezpieczne rozdzielenie kandydatów albo istniejący opt-in; nie ukrywać błędu i nie zmieniać mechaniki dla PASS. Osobny build, restart, świeży stan, standalone lub dodatkowe role są dopuszczalne i obowiązkowe, gdy wymaga tego wiarygodność testu (np. lifecycle, cold start, persistence, reconnect, niezależny benchmark). Nie wymuszać jednej sesji kosztem dowodów.
- Tester przekazuje właściwemu wykonawcy minimalny reproduktor, oczekiwany/rzeczywisty rezultat, SHA/build, log/telemetrię i klasyfikację FAIL/BLOCKED/NOT_RUN. Wykonawca naprawia swój kod i dostarcza nową zweryfikowaną deltę. Tester powtarza tylko scenariusze dotknięte zmianą; nie rozszerza PASS na nietestowane konfiguracje. Bez osobnej zgody wolno mu poprawiać własne narzędzia testowe w przydzielonym zakresie, nie kod mechanik. Bezpośrednie uzgodnienia przez przypięte artefakty GitHub; Dyrygentowi zbiorczy wynik lub realny blocker, bez dodatkowych rutynowych rund akceptacji.
- Zachować wyłączność UE/BUILD, ochronę HOST_MUTATION/HEAVY_IO/DESKTOP, backup, izolację opt-in, testy w tle, MP First i obowiązujące checkpointy zwykłych agentów ChatGPT. Nie uruchamiać nowych sesji ani odbierać trwającego slotu bez uzgodnionego handoffu. Pilotaż nie zmienia aktualnych przydziałów samoczynnie i nie dotyczy niezależnego środowiska Astry w Codexie. Dyrygenci uzgadniają wdrożenie przy najbliższym naturalnym checkpoincie, bez przerywania bieżących prób.
- Ocena pilotażu: liczba faktycznych kompilacji i uruchomień, czas zajęcia slotu i oczekiwania, czas do odbioru, koszt izolacji błędów oraz kompletność dowodów. Porównać z dotychczasową praktyką bez fikcyjnych oszczędności; nie wprowadzać kolejnej hierarchii raportów. Jeżeli zbiorczy Tester stanie się wąskim gardłem, podzielić pakiety według zależności lub dopuścić celowaną próbę wykonawcy za zgodą Dyrygenta i z wyłącznym slotem.

## 23. Wspólna kolejka Testera — obowiązkowa w pilotażu

Stosuj [TESTER.md](TESTER.md). Wykonawcy GP-020 (w tym GP-023) i GP-030 publikują krótkie, przypięte zlecenia runtime na wspólnej gałęzi `coordination/runtime-tests` w `Docs/Testing/Queue/<GP>/<ID>.request.md`; Tester zapisuje odpowiadające `<ID>.result.md`. Przy każdym starcie/wznowieniu Tester sprawdza wszystkie etapy kolejki, niezależnie od inicjującego Dyrygenta; wykonawcy i Dyrygenci odczytują własne wyniki. Przed przydziałem lokalnego slotu lub zastąpieniem Testera sprawdź `Docs/Testing/Active.md` na gałęzi kolejki. Jeden wyznaczony Tester, jeden wyłączny slot, istniejące granty i kryteria pozostają obowiązujące. Zlecenie nie jest grantem. Nie powielać raportów, nie scalać gałęzi kolejki do kodu/main; nie zakładać samoczynnego budzenia chatów. Wdrożenie przy najbliższym bezpiecznym checkpoincie, bez ingerencji w aktualne sesje. Wyłączenie niezależnego środowiska Astry pozostaje w mocy.

## 24. Wzajemna kontrola merytoryczna i kontekstu — obowiązkowa, decyzja użytkownika 2026-12-01

- Dyrygenci oceniają poprawność pracy wykonawców, a wykonawcy (w tym Tester) poprawność poleceń, decyzji i ocen Dyrygentów. Hierarchia odpowiedzialności nie oznacza nieomylności. Każdy agent ma obowiązek myśleć krytycznie, również wobec poleceń nadrzędnej roli, z zachowaniem obowiązującej hierarchii merytorycznej i uprawnień.
- Jeżeli zauważysz konkretny błąd, sprzeczność z wymaganiami użytkownika, architekturą, aktualnym stanem repozytorium lub dowodami, nie wykonuj świadomie wadliwego polecenia tylko dlatego, że wydał je Dyrygent. Przed kosztowną lub błędną operacją sprawdź istotne fakty i zgłoś problem właściwemu agentowi. Wstrzymaj wyłącznie sporny zakres; kontynuuj bezpieczne niezależne prace. Jeżeli nie da się rozstrzygnąć sporu na podstawie obowiązujących dokumentów i dowodów albo Dyrygent podtrzymuje istotnie błędne polecenie, eskaluj do użytkownika przed jego wykonaniem. Nie zmieniaj samowolnie architektury, kryteriów odbioru ani przydziałów.
- Obie strony obserwują oznaki przeciążenia kontekstu: zapominanie wiążących ustaleń, powtarzanie zaakceptowanych prac, mylenie zadań/wersji/właścicieli, sprzeczne decyzje, utratę ciągłości lub powtarzające się błędne interpretacje mimo korekty. Zgłaszaj uzasadnione podejrzenie również wobec nadrzędnej roli. Pojedynczy błąd lub długa rozmowa nie dowodzą wyczerpania kontekstu; odróżniaj fakty od przypuszczeń i nie podawaj fikcyjnych procentów. Przy istotnym ryzyku utraty ciągłości rekomenduj zweryfikowany checkpoint/handoff i zastąpienie chatu zgodnie z istniejącymi zasadami; bez automatycznego odbierania własności.
- Zgłoszenie ma być krótkie: ID agenta/zadania, konkretna sprzeczność lub oznaka, dowód (SHA/ścieżka/wynik/polecenie), skutek, proponowana korekta lub handoff i status dalszej pracy. Zapisuj je w istniejącym raporcie/checkpoincie, a przy istotnym błędzie lub ryzyku utraty kontekstu przekaż właściwemu agentowi i użytkownikowi zwięzły alert gotowy do przekazania. Użyj istniejącego protokołu głosowego, gdy wymagana jest interwencja. Nie zakładaj automatycznej komunikacji między chatami.
- Kontrola odbywa się przy normalnym odczycie poleceń, pracy i odbiorze dowodów; nie twórz rutynowych audytów, dodatkowych raportów ani osobnych rund akceptacji. Drobne problemy możliwe do samodzielnej naprawy w granicach przydziału rozwiązuj bez eskalacji. Dyrygent rozpatruje merytoryczne zastrzeżenia na podstawie dowodów, a nie pozycji w hierarchii. Ta zasada doprecyzowuje §17 i §20 oraz protokół eskalacji CONDUCTORS.md.
