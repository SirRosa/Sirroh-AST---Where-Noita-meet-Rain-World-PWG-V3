# GP-020-PILOT-BASELINE-VISINPUT-01

Status: REQUESTED, HOLD do 2026-12-04T04:30:00Z (05:30 czasu polskiego). Nie podejmować przed tym terminem. Wniosek nie jest rezerwacją slotu ani dowodem uruchomienia. Zleciła Clementine w zatwierdzonym przez Pawła pilotażu §29 AGENTS.md, main 258f7c2b2b81af6049a3bc3e635c4710487705a2 do 2026-12-05T04:30:00Z. Właściciel: Tester 03. Jedno wykonanie, bez samodzielnego retry.

Cel: rzeczywisty obraz domyślnej sceny ShowcaseMap oraz odpowiedź gry na pojedynczy, udokumentowany ruch lub skok przy rzeczywistym wejściu. Testuj bez dodawania zmian na lokalnej, już skompilowanej kopii D:\PWG (UE 5.8.1 CL56057345, standardowy build Editor Win64 Development); bez kolejnego buildu, MP, R03/H03/CP127. NullRHI 900 klatek to punkt odniesienia, nie zaliczenie obrazu ani wejścia. Piny SHA-256 kopii i istniejących logów:

- `D:\PWG\AST_V1_18.uproject`: `aaa5be7814ab24de85e659666d05e33a02d45c48ff3a132ffade9c9703c1ef60`
- `D:\PWG\Binaries\Win64\UnrealEditor-AST_V1_18.dll`: `f4d5f7c1091fe8dacde0838b61ee72453363a55e1aa37597bc379f36b477a629`
- `D:\PWG\Binaries\Win64\UnrealEditor-Sirroh_Reimagineg_v3.dll`: `c2b856b30e7810b65177a6c7a84b137c739b732d9be9c14d46c84d4e43869dfd`
- `D:\PWG\Saved\DotBaseline\UBT.log`: `1beedcdad3c2dec7a9cc39eda9adbf5e9dd0e52fdf2a4660dd0dc48eebfa4ccf`
- `D:\PWG\Saved\DotBaseline\GameSmoke.log`: `3ee8bf9c436ed9af23c96de2ae056436153332b31f59d4acdbbd3251f7b7b808`

B0: sprawdź unikalne ID, kolejkę, piny i wersję, rzeczywiście wolny wspólny slot UE/BUILD, brak ingerencji w obecną pracę użytkownika, budżet §28 i narzędzie dające faktyczny obraz/wejście dla własnego okna bez przejmowania fokusu użytkownika. Jeśli do wejścia niezbędny jest aktywny fokus, użyj go tylko gdy da się to zrobić bez zakłócenia pracy użytkownika; w przeciwnym razie raportuj konkretny STOP albo zgłoś krok do wykonania zgodnie z §27. Bez zatrzymywania cudzych procesów i bez użycia oryginału/backupów.

Wynik: dowód renderowanego obrazu oraz wejścia i jego skutku, najlepiej PRE/INPUT/POST powiązane z PID/logiem, wynik każdego kryterium oddzielnie. Brak dowodu = NOT_RUN / niepotwierdzone kryterium, nie domniemaj PASS. Zachowaj wyłącznie małe dowody zgodnie z §28, używaj tylko dozwolonych nowych zapisów roboczych tej próby, zamknij własny proces i zwolnij slot. Checkpoint do 15 minut; jeśli jest konkretny STOP, wskaż właściciela, warunek wznowienia i najkrótszą dopuszczalną alternatywę, nie zastępuj próby kolejnym raportem hipotetycznym.
