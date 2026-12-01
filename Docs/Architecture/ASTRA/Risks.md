# Ryzyka, hipotezy i decyzje produktu

**NIEWIĄŻĄCE: rejestr roboczy do dalszej weryfikacji.** Nie oznacza zgody na uruchomienie pracy. ID R pozostają trwałe. Hipoteza nie staje się decyzją A przez wpisanie jej tutaj.

| ID / priorytet | Niepewność lub problem | Najtańszy rozstrzygający dowód / właściciel |
|---|---|---|
| R-01 / krytyczny | Nieustalone docelowe liczby graczy, RTT/jitter/loss i dopuszczalne opóźnienie | Użytkownik określa zakres produktu przed końcowym SLA GP-020/070. Wykonawca przygotowuje małą macierz: lokalny MP + uzgodnione profile sieci. Nie przyjmować 25cm jako uniwersalnego miernika. |
| R-02 / krytyczny | Brak budżetu pełnej gry i referencyjnego sprzętu po optymalizacji | Pomiar host+client/server, p95/p99, RAM/commit, bandwidth; alokacja budżetu między moduły. Raport microbenchmarku nie zastępuje tej próby. |
| R-03 / krytyczny | Koordynacja ticku i closure predykcji z faktycznym AST/NP | Physics §5 krok 3, dwa Pawn i lifecycle, przed rozbudową świata. D/normalny ChatGPT; eskalacja tylko po minimalnym dowodzie sprzeczności. |
| R-04 / wysoki | Native hooks i MakeSeed nie obsługują pełnej ścieżki Pendulum | Mały review patch + descriptor/joint protocol; konkretną zmianę shared zatwierdza użytkownik zgodnie z obecnymi regułami. Brak potrzeby powtarzania zgody na sam audyt. |
| R-05 / wysoki | Planar ragdoll/recovery i root motion nieudowodnione | Minimalny rig istniejącej postaci, dwie role, knockdown→kontakt→recovery. Nie pełna biblioteka active ragdoll. |
| R-06 / wysoki | Patologiczny kontur i connectivity po destrukcji | Checkerboard, cienki most, diagonalny styk, duży rozłam przez seam; pomiar czas/bajty/kształty. Wybór cell/chunk size na tej podstawie. |
| R-07 / krytyczny | Transakcja terrain↔body↔loot może duplikować własność po crash | Fault injection w kolejnych fazach journal/commit, snapshot+delta+reconnect; GP-050/100. |
| R-08 / wysoki | Regeneracja: rzeczy gracza, claims, cooldown i ratunek nieustalone | Decyzja użytkownika przed GP-090/130: co chronione, jak długo, los luźnego lootu/budowli, nagrody, polityka ratunku. Do tego czasu żadnego kasowania. |
| R-09 / wysoki | Nieskończona eksploracja i chronione regiony rosną na dysku | Soak/syntetyczny profil zapisów, alarmy i polityka pojemności zatwierdzona przez użytkownika. Nie obiecywać stałego rozmiaru danych. |
| R-10 / wysoki | Czas świata offline: zamrożenie vs symulacja uproszczona | Użytkownik zatwierdza zachowanie; próbka reentry płynu/ognia po długim czasie, bez nieograniczonego catch-up. |
| R-11 / wysoki | Woda CA nie spełni naczyń połączonych/ciśnienia | U-rurka i śluza przed efektami; porównanie modeli ciśnienia i budżetu GP-110. |
| R-12 / średni | Snapshot Box2D eksperymentalny i platform-sensitive | Przypięte buildy, restore failure, user data, cross-process correction; natywne bajty nie są save/wire format. |
| R-13 / wysoki | AUTO pilot niewykonany, zasoby niewystarczające | Po pauzie istniejący P/R i aktualny resource admission; bez nowego frameworka, bez zaniżania limitów RAM dla pozornego PASS. |
| R-14 / średni | Zdezaktualizowane nagłówki progress sugerują dawny slot/status | Dyrygent utrzymuje pojedynczy aktualny indeks; historycznych decyzji nie usuwa. Audyt nie przejmuje slotów. |
| R-15 / wysoki | Brak kompletnego kodu/assetów AST w publicznym repo | Celowany prywatny odczyt dokładnej klasy/Blueprinta przy zmianie; nie masowy eksport wszystkich assetów, nie publikować licencjonowanych danych. |

## Hipotezy wyraźnie niepotwierdzone

H-01: dominujący błąd widoczny w MP04 wynika z wieku prezentowanego stanu. D2 reanaliza wspiera tę hipotezę, ale nie rozstrzyga wszystkich role/tick i nie usuwa problemu płynności.
H-02: cztery pełne odświeżenia kontaktów wystarczą dla docelowych mas, prędkości i konturów. Udowodnione tylko w zakresie prób D, nie całego przyszłego świata.
H-03: istniejące seam Mover/NP wystarczą bez zmiany silnika. Preferowane i prawdopodobne, ale wymaga próby na faktycznej wersji projektu.
H-04: zamrożenie zimnych regionów jest akceptowalnym uproszczeniem świata. To propozycja produktu, nie fakt.
H-05: wybrana rozdzielczość siatki zapewni wystarczającą jakość wszystkich faz. Nie ustalono jeszcze rozdzielczości ani budżetu.

## Kiedy potrzebna jest interwencja użytkownika

Teraz: dokumentacja może zostać opublikowana zgodnie ze zleceniem; nie trzeba dodatkowej zgody. Wznowienie GP-020 pozostaje osobną decyzją po optymalizacji komputera.
Przy kontynuacji: wyłącznie konkretny zakres zmian shared wymagany przez istniejące reguły; docelowe SLA/zakres multiplayera; polityki regeneracji, ochrony, offline i ratunku w odpowiednim etapie.
Później: każda udowodniona konieczność odstępstwa od decyzji A, zmiany celu gry albo integracji produkcyjnej. Rutynowe wybory implementacji mieszczące się w SPEC nie wymagają decyzji Astry ani użytkownika.
