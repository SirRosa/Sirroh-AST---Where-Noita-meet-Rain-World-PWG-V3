# GP-060: status integracji jaskini z PWG

Stan o 15:07 CET, 16.12.2026. Gałąź robocza `work/gp-060-clementine`; kod nie jest scalony do `main`.

## Co da się ocenić

| Zakres | Wynik i granica dowodu |
|---|---|
| Kształt | Zaakceptowana przez Pawła sylwetka, seed 3367, 128/10, hash `bad74e9eb43756ef`. Bez rozbudowy zakresu, podmiany geometrii czy łaty lądowiska. |
| Natywna kolizja | `da516016`: w Unreal zachowana kolizja pod wejściem (341 odcinków, bez podniesienia limitu 512), start postaci na podłożu i zgodność obrazu z polem. |
| Ręczne przejście | `a80afdb4`, sesja `GP060-ManualCave-3367-128-192039f2`: realny ruch gracza, zejście >8 m, postój i ruch w obu kierunkach na dole. Nie potwierdzono powrotu. Próba solo nie włączała istniejących chwytów AST. Kucnięcie 86→60 cm wywołało `GP020D32_STANCE_UNALIGNED` i zamknięcie gry przez silnik, choć zewnętrzny program odczytał 0. Zapisów nie zmieniono. Nie oznaczać jako odbioru rozgrywki. |
| Wspólne źródło terenu | `0445e667`: istniejące host i klient 040 otrzymują tę samą procedurę wyboru danych terenu; brak drugiego właściciela fizyki, animacji lub replikacji. Pierwsze otwarcie pary dało gotowe mapowania wejścia, ale **nie aktywowało terenu** przed natywną kontrolą bez zapisu. |
| Chwyty i zmiany terenu poza Unreal | `b4f49cef`, `682baa4d`: niezależnie przygotowane pola zgadzają się. Istniejące zapytanie o geometrię zwraca 59 zgodnych kandydatów na wypukłe krawędzie pod ziemią. Kodek zapisu 050 przenosi zmianę jednej komórki; odrzuca zły seed i uszkodzony rekord. To nie jest rzeczywisty chwyt ani zapis/odczyt sesji w grze. |
| Para po poprawce rozruchu | `682baa4d`: wspólny build skompilowany; istniejąca natywna próba no-save jest użyta również dla pary 060. Logi obu ról potwierdziły kontrolę bez zapisu. F9 rzeczywiście wykonano na hoście; silnik odmówił przed publikacją. Domyślna scena MP wskazywała stary wzorzec, więc launcher został ustawiony na wspólny renderer z generowaną geometrią. Następna rzeczywista próba trwa, brak PASS chwytów. |

## Jak zweryfikować

- Porównanie gałęzi z `main`: przede wszystkim `G6TerrainSource.h`, użycie w `Runtime32.inl` i dokładny zakres decyzji w `J3ScaledFixtureUE.h`. Bez zmiany opcji zwykłe 040/050 działa po starej ścieżce.
- Kod do odtworzenia: `Tools/GP-060/GuidedFoundationContractProbe.cpp` (C++20 i katalog Public wtyczki) oraz `Tools/GP-060/PairedFoundationProbe.py` (natywny Unreal, wyłącznie lokalny host i klient). Natywny test: odczytać potwierdzenia obu ról, aktywować teren na hoście i wymagać zgodnego pola/obrazu oraz rzeczywistych wpisów katalogu AST. Nie uruchamiać prób wspinania zamiast Pawła.
- Dowody natywne: `UE.log` obu ról, nazwa sesji zapisana przez launcher i `result.json`. Nie wystarczy wyjście procesu 0, otwarte okno ani brak czerwonego komunikatu. Nie publikować prywatnych danych logowania.

## Otwarte do faktycznego odbioru

1. Obie strony przyjmują dokładnie ten sam teren i istniejące mechaniki AST. Faktyczną grywalność i wspinaczkę ocenia Paweł.
2. Poprawić kucanie na wspólnej ścieżce fizyki, bez wyłączania kontroli postawy.
3. Natywna mutacja i zapis/odczyt jaskini w dotychczasowym formacie. Ponowne dołączanie odłożone do 070 nie jest zaliczone przez te próby.
