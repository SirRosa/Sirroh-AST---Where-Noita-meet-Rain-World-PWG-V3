# GP-060: proceduralna droga z jaskini, dowody z 16 grudnia 2026

**Status:** wynik częściowy, lokalny build developerski w `D:/PWG`; źródła kandydata są na gałęzi roboczej; nic nie zostało scalone do main.

Zachowano zaakceptowany wariant 3367/128–10 jako domyślną bazę. Nowa reguła generatora działa wyłącznie w podglądzie deweloperskim po jawnej fladze. Tworzy podparte stopnie i sprawdza istniejącą kapsułą obie strony drogi w rzeczywistej kolizji z pełnym halo. Nie zmieniono ruchu AST ani zapisów. Wynik walidatora geometrii nie zastępuje przejścia w grze.

| Układ | Wynik |
| --- | --- |
| 3367 | **Pełne przejście w grze:** zejście istniejącym wejściem, cztery skoki zwykłym sterowaniem do powierzchni. Pozycja końcowa x=1535.973 cm, stopy z=−460.007 cm. Pole `345976f846c66809`, 2529 konturów, oba kierunki 64/64 w walidatorze. Próba `d00d1bab`, 9/9 warunków, exit 0. |
| 5150 | Uruchomienie w grze, kolizja i stabilna pozycja startowa. Pole `6cb874195761fe5d`, 672 kontury. Próba `84d650be`, exit 0. Powrót w grze niewykonany. |
| 1415 | **Trasa w obie strony w grze** od startu na korytarzu do powierzchni i z powrotem do dolnego wnętrza. Trzy skoki do x=−698.969 cm, stopy z=209.993 cm; zejście do x=−242.994 cm, stopy z=−60.007 cm. Zwykłe sterowanie, bez przenoszenia postaci. Próba `c5899cc8`, 10/10 warunków, exit 0. Pole `597cbd1291713b47`, 2399 konturów; pierwotne zachodnie wejście nie jest objęte tym przebiegiem. |
| 11, 722 | Deweloperski wariant uczciwie odrzuca te układy: brak drogi przechodzącej obecne wymagania walidatora. To nie jest PASS. |

Build Unreal Editor Win64 Development: `GP060-DEC006-GeneratedEgressRoute2-Build.log`, exit 0. SHA-256 badanego DLL (3367 i 1415): `9b69ea65ec801d58512694dac04af6c85bed161ec1a6542f709f2bb6712c46b7`. Lokalne surowe logi i result.json: `D:/PWG/Saved/ChatGPT/PWGv3/GP-010`, według końcówek prób powyżej. Wersja bez zapisu ma osobny tryb sterowania wyłącznie przez gracza.

Następne: odbiór grywalności i oprawy przez Pawła oraz dalsze karty etapu. Dla 11/722 prototyp dwóch odcinków z wymaganym istniejącym środkowym lądowaniem nie znalazł kandydata. Kolejna metoda powinna zaplanować podpartą drogę już podczas układania galerii, nie poluzować warunków odrzucenia. Brak odbioru całego parkouru AST, trwałości lub multiplayera.

## 21:27 CET — destrukcja i dekoracje na pełnym polu 3367

Próba `77c79db5` (10/10, exit 0, bez zmian chronionych zapisów): F10 usunęło 18 komórek faktycznej podpory. Jej uchwyt 1369 wymieniono na 3801, postać w ruchu fizycznym spadła z 95.993 do 75.998 cm i stanęła. Widok oraz oprawa odbudowane przy transakcji 2. Ta konkretna operacja pod stopami nie przecinała rośliny i prawidłowo zachowała liczbę ozdób.

Przekazanie istniejącej oprawy na wszystkie 12 właścicieli, bez dodatkowej kolizji: 44 źdźbła trawy, 36 korzeni, 23 kamienie, 19 grzybów (122, w tym 58 w głębi i 59 poza dawnym centralnym zakresem w teście geometrii). Oryginalny wariant 10 właścicieli nie zmienia się. Oddzielny test logiki na tym samym polu usunął jedną komórkę zewnętrznej podpory trawy: 122→121, usunięto tylko tę ozdobę, bez przelosowania pozostałych. To nie jest jeszcze próba zapisu i ponownego wczytania.

Dokładny DLL dla `c5899cc8` i `77c79db5`: `6b19a05cedd86d58a16472edce8ec60a6d24211e2a796013217bd3d93e51ae9c`. Build `GP060-DEC006-DescentAndBasinDecor-Build.log`, exit 0. Wariant no-save, bez multiplayera lub zatwierdzenia artystycznego.

## 21:39 CET — poprawka wstawania po kucnięciu

Na pełnym 3367 drugie C ujawniło rzeczywiste zakończenie z powodu `terrain_stance_clearance`. Sprawdzenie większej kapsuły korzystało z małego widoku sieciowego zamiast już opublikowanej, lokalnej geometrii podglądu. Poprawka wybiera istniejący dokładny widok jaskini dla wariantu lokalnego, z pełną kontrolą właściciela, sąsiedztwa i ramki, i nadal sprawdza większą kapsułę. Mechanika C, limity ani zabezpieczenia nie są pomijane.

Poprawiony build w próbie `47974721`: dwa zwykłe naciśnięcia C, natywny rozmiar kapsuły 86→60→86 cm, kolejna klatka po wstaniu, brak odmowy terenu, zapisy bez zmian, 11/11 markerów i exit 0. To jest próba na otwartym miejscu startu, nie odbiór wszystkich niskich przejść. DLL `dc04aad4630b2fd13fdb725c89b28fda0d93bdbc602346c084523f8cb33d7365`; build `GP060-DEC006-EgressStanceBoundField-Build.log`.

Pomiar przygotowania widoku: na tym samym wcześniejszym DLL i 3367 skan zasobów Unreala w tle skrócił odcinek od załadowania mapy do gotowości z 11,024 do 6,631 s, ale cały start wyniósł odpowiednio 54,422 i 55,516 s. Brak dowodu szybszego całościowego startu; bez zmiany domyślnych ustawień. To porównanie trybu developerskiego, nie czasu dołączenia w gotowej grze.
