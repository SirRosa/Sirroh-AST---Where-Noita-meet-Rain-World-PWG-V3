# GP-060 — zadania i handoff wykonawczy

2026-12-11. Wszystkie karty są planem, nie wynikami testów. Wspólny kontrakt: [plan](GP-060-DetailedPlan.md); oprawa: [Visual-Spec](Visual-Spec.md). Wykonawca czyta swoją kartę i wskazany kontrakt, nie wszystkie raporty 030–050. Każda karta kończy się małą kompilowalną deltą i celowanym dowodem; brak nowego audytu bazowego.

## Kolejność i równoległość

1. G0 przypina aktualne wejścia; nie czeka na ponowną decyzję artystyczną użytkownika.
2. G1 i G2 po wspólnym kontrakcie; V1 równolegle. **IP1:** wersje, jednostki, portale i siatka artystyczna.
3. G3→G4→G5; równolegle V2/V3, następnie V4; V5 po V1/G1. **IP2:** zaakceptowana geometria i renderer z tą samą occupancy. Brak gotowego 050 nie blokuje pure generatora/oprawy, lecz blokuje finalną integrację G6.
4. G6 przez jednego integratora; D1 gdy gotowa flora. **IP3:** trwały commit i usuwanie ozdób bez odrastania.
5. I1, następnie N1 i P1 na przypiętej integracji. **IP4:** realny krajobraz i osobna ocena artystyczna użytkownika. Na wspólnej maszynie sesje runtime wykonywać kolejno; równoległość dotyczy niezależnych plików/delt, nie dwóch zapisujących edytorów.
6. A1 zamyka wyniki i przekazuje kontrakty. 070 otrzymuje portale, influence/halo i budżety; 080 graf i bazową głębokość; 140 zatwierdzone palety/gramatyki/skale i referencje. Nie implementować tych etapów w 060.

Najpierw pokazać jeden rzeczywisty organiczny fragment Gnijących Dolin z postacią, ruchem i destrukcją; wcześnie skorygować skalę/kompozycję. Następnie domknąć drugą rodzinę i corpus. Nie produkować kilkunastu biomów przed pierwszą oceną. Ta ocena nie nadaje jeszcze pełnego PASS etapowi.

## Karty

### 060-G0 — Przypięcie wejść i parametrów

- **Cel:** Ustalić używane symbole i profile bez ponownego audytu.
- **Ponowne użycie:** Descriptor/registry/renderer 030, profile/query 040, owner/transport/save 050.
- **Zależności:** brak.
- **Wynik do przekazania:** Mapa istniejących callsites, jednostki, wersje, budżety ActiveSet oraz wskazany integrator.
- **Mierzalny odbiór:** Przegląd: każdy kontrakt §3 ma istniejący symbol lub konkretną małą zmianę; zero równoległego ownera, zero deklaracji gotowego 050 bez dowodu.

### 060-G1 — Wspólne pole biomów

- **Cel:** Rodzina X i odmiana według bazowej głębokości, dwa profile geologii.
- **Ponowne użycie:** Istniejące definicje biomów i integer adresowanie.
- **Zależności:** G0.
- **Wynik do przekazania:** Pure resolver, wersjonowane profile, pas przejściowy; Gnijące Doliny i roboczy kontrast.
- **Mierzalny odbiór:** Te same próbki dla dodatniego/ujemnego X i głębokości bez ładowania powierzchni; destrukcja nie zmienia klasyfikacji; granica nie jest chunk-seam.

### 060-G2 — Portale i regionalny graf

- **Cel:** Wspólne przejścia i kierunkowy backbone z cyklami.
- **Ponowne użycie:** World RegionPlan/EdgeKey, rozmiary i capabilities 040.
- **Zależności:** G0; kontrakt G1.
- **Wynik do przekazania:** Deterministyczny plan regionu, clearance/support masks, jawne wymagane trasy.
- **Mierzalny odbiór:** Obie kolejności generacji sąsiadów i różne workery dają identyczne portale; wymagane węzły połączone; powrót sprawdzany oddzielnie od drop.

### 060-G3 — Organiczna geometria bazowa

- **Cel:** Przełożyć komory, podcięcia, warstwy i erozyjny detal na materiał.
- **Ponowne użycie:** Material Field, contour extractor, ledger/registry 030.
- **Zależności:** G1, G2.
- **Wynik do przekazania:** Bounded GeometryCandidate i dwa odrębne profile kształtu.
- **Mierzalny odbiór:** Identyczne canonical hashe przy różnej kolejności chunków; seam i narożniki bez uskoku; halo k*r pokryte; limity runów zachowane; obraz nie jest jedną podłogą/sufitem dla X.

### 060-G4 — Walidator możliwości AST

- **Cel:** Sprawdzić wymagane trasy na faktycznej geometrii.
- **Ponowne użycie:** Lokalny graf/query i przyjęte capabilities 040; nie nowy parkour.
- **Zależności:** G3.
- **Wynik do przekazania:** Raport per directed edge: start, landing, clearance, profil, failure reason.
- **Mierzalny odbiór:** Przypadek połączony flood-fill lecz zbyt wąski odrzucony; niedostępny powrót wykryty; żadna obowiązkowa krawędź nie wymaga nieodebranej mechaniki 130.

### 060-G5 — Ograniczona naprawa

- **Cel:** Naprawić konkretny błąd przed aktywacją bez utraty organiczności.
- **Ponowne użycie:** G2 reserved volumes, G4 verifier.
- **Zależności:** G4.
- **Wynik do przekazania:** Deterministyczny repair i bounded fallback z raportem liczby zmian.
- **Mierzalny odbiór:** Maksymalnie skonfigurowane próby, potem fallback również zweryfikowany; failure nie publikuje części; portale nie przesunięte; udział fallback zapisany dla corpus.

### 060-G6 — Przyjęcie bazy przez istniejący runtime

- **Cel:** Podłączyć zaakceptowaną geometrię do jednej domeny.
- **Ponowne użycie:** 030 initial staging/J1/derived oraz aktualne 050 F5/replica/admission.
- **Zależności:** G5; gotowe odpowiednie kontrakty 050.
- **Wynik do przekazania:** Jeden adapter GeometryCandidate→istniejący owner; version negotiation i zapis bazy.
- **Mierzalny odbiór:** Zgodne material/physics/traversal/render revision; stary job odrzucony; istniejący zapis nie nadpisany generatorem; zmiana geometry version jawnie odmówiona lub obsłużona istniejącą migracją.

### 060-V1 — Spójna siatka artystyczna

- **Cel:** Ustalić raster terenu, roślin i tła niezależny od komórki fizyki.
- **Ponowne użycie:** Aktualny renderer chunków 030 i kamera AST.
- **Zależności:** G0.
- **Wynik do przekazania:** Lokalny style pass/konfiguracja, porównanie 5/2,5 cm z prawdziwą postacią.
- **Mierzalny odbiór:** Przy tej samej kamerze profil 128/10 i 256/5 zachowuje ArtPixelCm; ruch bez pływania tekstury; integer upscale i brak globalnej zmiany AA/transformów gameplayu.

### 060-V2 — Proceduralna powierzchnia

- **Cel:** Warstwy, pory, brzegi i odsłaniane wnętrze bez gotowych PNG.
- **Ponowne użycie:** MaterialId/occupancy i renderer; Visual-Spec §3.
- **Zależności:** V1, G3.
- **Wynik do przekazania:** Versioned palette/material functions i bounded cache.
- **Mierzalny odbiór:** Ten sam adres ma tę samą geologiczną teksturę; styk chunków i biomów bez szwu; pory kosmetyczne nie tworzą alpha-tuneli; zero zależności runtime od obrazów referencyjnych.

### 060-V3 — Kandydaci i własność roślin

- **Cel:** Stabilne ekologiczne rozmieszczenie i support/influence bounds.
- **Ponowne użycie:** Integer keys, immutable jobs, accepted field i dirty closure.
- **Zależności:** G1, G3; kontrakt V1.
- **Wynik do przekazania:** Deterministyczne feature records i spatial/reverse support index.
- **Mierzalny odbiór:** Różna kolejność sąsiadów nie zmienia kandydatów; brak duplikatów na seam; stale stamp odrzucony; limity kandydatów i długości egzekwowane przed alokacją.

### 060-V4 — Gramatyki roślin

- **Cel:** Wygenerować trawę/mech, korzenie, zwisy i grzyby z parametrów.
- **Ponowne użycie:** V3 i istniejące batching/cache renderera.
- **Zależności:** V1, V3.
- **Wynik do przekazania:** Cztery bounded rodziny z rasteryzacją i niewielkim ruchem końcówek.
- **Mierzalny odbiór:** Zero aktorów per źdźbło; obie strony seam jedna własność; stabilny raster i anchor; różne warianty bez skalowania bitmap; parametry cm, caps i bytes zapisane.

### 060-V5 — Tło i atmosfera

- **Cel:** Trzy proceduralne plany, światło i czytelność zgodne z referencjami.
- **Ponowne użycie:** Kamera, lokalny renderer oraz G1 biome profile.
- **Zależności:** V1, G1; G3 dla oceny w krajobrazie.
- **Wynik do przekazania:** Batched tła, palety głębi, mgła/emit mask i maska czytelności.
- **Mierzalny odbiór:** Ruch/rebase bez skoku tła; żadna dekoracja nie wygląda jak obowiązkowa niewidzialna podpora; brak światła per grzyb; postać i landing widoczne w najciemniejszym wariancie.

### 060-D1 — Reakcja oprawy na destrukcję

- **Cel:** Aktualizować zależne ozdoby bez odbudowywania materiału i odrastania.
- **Ponowne użycie:** 050 commit/dirty closure i dependency lifecycle 040; V3 index.
- **Zależności:** G6, V2, V4.
- **Wynik do przekazania:** Unieważnianie/clip dekoracji i fresh-cut shading; odtworzenie po load.
- **Mierzalny odbiór:** Zniszczenie anchora usuwa zwis, przecięcie nie zostawia pozornego mostu; dalsza kępa nie przelosowana; reload/join nie przywraca usuniętej podpory ani świeżej trawy; spóźniony worker nie wskrzesza starego wyniku.

### 060-I1 — Dwie rodziny i przejście

- **Cel:** Złożyć pierwszy reprezentatywny krajobraz do oceny użytkownika.
- **Ponowne użycie:** G/V wyniki i obecny AST input/animations.
- **Zależności:** G6, V2, V4, V5, D1.
- **Wynik do przekazania:** Powierzchnia/podziemie, granica rodzin i przypięte kadry/film.
- **Mierzalny odbiór:** Gnijące Doliny i kontrast różnią się geometrią, rytmem i roślinnością; realny ruch i kopanie w tej samej scenie; ocena artystyczna użytkownika jawna, nie zastąpiona hashem.

### 060-N1 — Organiczny świat w MP i po restarcie

- **Cel:** Sprawdzić nowe wejście generatora na istniejących ścieżkach 050.
- **Ponowne użycie:** MP, delta/resync, JoinNew, ReconnectExisting, F5 fresh restart z 050.
- **Zależności:** I1; wymagane ścieżki 050 odebrane.
- **Wynik do przekazania:** Pięć krótkich wyników: zwykły MP, resync, reconnect, pierwszy join, restart.
- **Mierzalny odbiór:** Host/AP przechodzą ten sam zniszczony otwór; nowy principal otrzymuje aktualny teren; po restart zgodny materiał i brak odrostu; kosmetyczna jakość nie zmienia fizyki; produkcyjne auth poza zakresem.

### 060-P1 — Koszt i jakość

- **Cel:** Zmierzyć rzeczywistą ścieżkę i ustalić bounded poziomy dekoracji.
- **Ponowne użycie:** Istniejące liczniki/harness; nie nowy framework benchmarków.
- **Zależności:** I1.
- **Wynik do przekazania:** CPU/GPU p95/p99, pamięć/cache/upload, draw calls, queue depth i ustawienia jakości.
- **Mierzalny odbiór:** Ruch i seam destruction nie powodują nieograniczonego wzrostu kolejki; limit egzekwowany; niższa jakość usuwa tylko kosmetykę; wynik odniesiony do przypiętej maszyny i bazowego budżetu, nie arbitralne PASS FPS.

#### Do zrobienia: przyspieszenie wczytania świata u klienta (Paweł, 16.12.2026)

- Priorytet bez zmian zgodnie z DEC-060-004: najpierw działające AST, kucanie i stabilna próba dla Pawła. Dalsza optymalizacja po potwierdzeniu podstaw; koszty, które faktycznie blokują tę próbę, usuwać w ramach tej integracji.
- Mierzyć osobno rzeczywisty czas generacji, transferu i odtworzenia u klienta oraz czas od wejścia do pierwszej możliwej rozgrywki. Porównywać na tym samym buildzie/scenariuszu, na obecnym wycinku oraz później na większym reprezentatywnym obszarze; podać liczbę bajtów i tempo wraz z rozmiarem obszaru.
- Klient ma dostać używalny obszar początkowy bez czekania na całą resztę świata. Reużyć istniejące porcjowanie/prioritet danych i przesył zmian, bez pogorszenia zgodności host–klient, kolizji, chwytów ani trwałości. Nie wznawiać odłożonych Late Join/Reconnect z 070 i nie zmieniać zatwierdzonego kształtu.

### 060-A1 — Bramka A i przekazanie

- **Cel:** Połączyć dowody bez rozszerzania ich zakresu.
- **Ponowne użycie:** G4/G5/I1/N1/P1 oraz zaakceptowana baza 030/040/050.
- **Zależności:** I1, N1, P1.
- **Wynik do przekazania:** Krótki handoff do 070/080/140, accepted style config i lista ograniczeń.
- **Mierzalny odbiór:** 20 przypiętych seedów generacji (w tym ujemne adresy, narożniki, styk biomów, studnie/cykle); minimum 4 realne trasy AST: powierzchnia→jaskinia, pion+powrót, styk biomów, destrukcja+nowa krawędź. Oddzielne G/V/D/N/P; użytkownik odbiera V i etap, brak twierdzenia o każdym seedzie.

