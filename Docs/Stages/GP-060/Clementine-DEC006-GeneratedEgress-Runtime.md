# GP-060: proceduralna droga z jaskini, dowody z 16 grudnia 2026

**Status:** wynik częściowy, lokalny build developerski w `D:/PWG`; ten commit dodaje raport, nie dostarcza źródeł kandydata i nie scala do main.

Zachowano zaakceptowany wariant 3367/128–10 jako domyślną bazę. Nowa reguła generatora działa wyłącznie w podglądzie deweloperskim po jawnej fladze. Tworzy podparte stopnie i sprawdza istniejącą kapsułą obie strony drogi w rzeczywistej kolizji z pełnym halo. Nie zmieniono ruchu AST ani zapisów. Wynik walidatora geometrii nie zastępuje przejścia w grze.

| Układ | Wynik |
| --- | --- |
| 3367 | **Pełne przejście w grze:** zejście istniejącym wejściem, cztery skoki zwykłym sterowaniem do powierzchni. Pozycja końcowa x=1535.973 cm, stopy z=−460.007 cm. Pole `345976f846c66809`, 2529 konturów, oba kierunki 64/64 w walidatorze. Próba `d00d1bab`, 9/9 warunków, exit 0. |
| 5150 | Uruchomienie w grze, kolizja i stabilna pozycja startowa. Pole `6cb874195761fe5d`, 672 kontury. Próba `84d650be`, exit 0. Powrót w grze niewykonany. |
| 1415 | Uruchomienie w grze wariantu z innym podejściem, kolizja i stabilna pozycja startowa. Pole `597cbd1291713b47`, 2399 konturów, oba kierunki 48/48 w walidatorze. Próba `b5d91049`, 7/7 warunków, exit 0. Powrót w grze niewykonany. |
| 11, 722 | Deweloperski wariant uczciwie odrzuca te układy: brak drogi przechodzącej obecne wymagania walidatora. To nie jest PASS. |

Build Unreal Editor Win64 Development: `GP060-DEC006-GeneratedEgressRoute2-Build.log`, exit 0. SHA-256 badanego DLL (3367 i 1415): `9b69ea65ec801d58512694dac04af6c85bed161ec1a6542f709f2bb6712c46b7`. Lokalne surowe logi i result.json: `D:/PWG/Saved/ChatGPT/PWGv3/GP-010`, według końcówek prób powyżej. Wstępny launcher manualny przygotowany, jeszcze nie uruchomiony.

Następne: potwierdzić drugie pełne przejście, a dla obecnie odrzucanych układów zastąpić dalsze próby prostej rampy planowaniem połączonych odcinków już przy generowaniu jaskini. Nie dopasowywać ruchu AST do złej geometrii, nie deklarować odbioru oprawy, destrukcji w tym wariancie ani multiplayera.
