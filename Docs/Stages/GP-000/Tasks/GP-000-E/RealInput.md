# GP-000-E — RealInput
E1, baseline 20261128-GP000A-01, snapshot ca14293490b0e331a1e52a6b321c9ac983123d85. RHI D3D12/SM6, 1280x720 windowed. Nie PIE, nie NullRHI, nie wywołania funkcji w zastępstwie akcji. Harness E/input_e.py Win32 keybd_event/mouse_event, sprawdzenie PID, HWND i foreground przed/w trakcie wejścia, zrzuty klienta 1280x720; klawisze zwalniane w finally. Raw w E, nie w GitHub.

## E-D00b — PASS (sam start menu)
Host PID 26412 HWND 2231270, Client PID 7692 (osobne okno UnrealWindow); dwa niezależne procesy UnrealEditor.exe -game, explicit /Game/Levels/L_MainMenu, -UserDir="<E>/isolated/Host" i Client, -DisablePlugins=LudusAI -log -SCCProvider=None -windowed -ResX=1280 -ResY=720 -WinX=20 -WinY=40 -MULTIHOME=127.0.0.1 -Port=17777 -csvGpuStats. **Bez -abslog**. Każdy log rzeczywiście w swoim Saved/Logs/AST_V1_18.log, 905 modułów na PID, Ludus niezaładowany, bez reparse, zero save w obu na bramce. Host menu complete 14:32:15.392; Client 14:33:25.956 UTC; GameModeBase. Nie są to role sieciowe, oba startowały standalone.

## E-BASE — BLOCKED: pełny protokół nieukończony; przejście menu z pomocą użytkownika
- 14:33:40.442 UTC monitor: oba namespace puste.
- 14:33:44.634–45.113: pierwsza akcja harnessu wyłącznie zrzut Host-menu-01.png; obraz kreatora, nazwa Test, czarny preview. Brak wejścia klawiszy/myszy z harnessu do 14:34:33.619.
- 14:33:53.758: SirrohCharacter.sav 2548 B w Host. 14:33:58.594 Browse gameplay, 14:33:59.469 pierwszy PWGv2_Test.sav 2539314 B. Client nadal pusty. Użytkownik po zakończeniu E1 potwierdził, że sam utworzył postać i świat Test, a następnie wszedł do gry, aby pomóc wykonawcy. Nie przypisujemy tych akcji harnessowi. To realna, ręczna ścieżka UI z pomocą użytkownika, nie samodzielna nawigacja agenta. Świat Test, seed 1650571932, nie wybrany przez wykonawcę i nie S1/S2/S3.
- 14:34:33.619–36.297: klik, Ctrl+A, tekst GP000EHost, klik; ekran był już gameplay, dlatego ta sekwencja nie dowodzi stworzenia profilu/menu/world. Nie powtarzać ślepo.
- 14:35:04.261 NumPad7, zrzut idle; 14:35:04.758–06.767 D hold 2.009 s; NumPad7 i zrzut right, 14:35:07.433–07.536 Space 0.103 s; 0.15 s wait, zrzut jump; 1 s wait, NumPad7 i zrzut land. PID i foreground potwierdzone. Contact sheet widocznie pokazuje przesunięcie tła/postać w ruchu, fazę nad ziemią i powrót na powierzchnię. Ground log 14:35:04.270 Walking floor=1 component_0, 14:35:06.774 Walking floor=1 component_2, 14:35:09.269 Walking floor=1 component_2, normal=(0,0,1), penetration=0, hulls=162. D/Space/NumPad7 pozytywne obserwacje skorelowane czasowo; brak 3 powtórzeń, vX/XYZ/capsule measured i gwarancji wyłączności wejścia — nie pełne PASS B01/B02.
- Stop po rozpoznaniu niezgodności timeline (wówczas nie znano źródła wejścia; później potwierdzono pomoc użytkownika); 14:35:30.128 UTC oba nasze procesy zakończone, brak UE, wejścia zwolnione; stop-game.flag. Nie wykonano rejoin/restart/controlled new world/MP/perf CSV. Nie interpretować wrapper PASS_SCOPED jako zaliczony gameplay.
- E-B00: world/GM i skonfigurowane CDO z E-C00; Spawn X=0 Y=0 surface Z=600 actor Z=689; native NumPad7 rzeczywiście raportował Walking. D, Space rzeczywiście korelują z obrazem. Pozostałe side keys z B są configured (A/D, Space, W/S, Sx2, C, E, I, 1–3, F/Q itd.), nie ustalono aktywnego IMC/priorytetów, FKey opaque z X2 ani klasy instancji/capsule/mover settings; nie zgadujemy native bindów. Capsule R30 HH86 configured z B, nie pomiar.

## Dowody
- game-ready-private.json 7509b563c62ef5ba1aed8ccaf0658c0ec257336f2da5f30cbd29a5632c021290
- game-save-timeline-private.json 7e4d49cdebb19931f8d1d854f1bf5a47a663c0472c4227575f2cae2135d9657d
- input-events-private.jsonl 9daa818309770f119a6e37fb9be062c31350d3cd3e83ee52dcac51630649cea7
- Host-menu-01.png c8726ecbc483aa026a2db6e0fc4c92d6461112781bb092edf41c275b756e0269
- Host-profile-01.png bfb85299403f8dfe085be4dacc46f8cb0a8e1ec00ed4578605686b37384f26f5
- Host-idle-01.png d8653a586a3f6a00eb90f34a5c0b24845f4c07b0596b63c9aca73f72d6dc85cf
- Host-right-01.png cf50148d1e6ea367052582bdd44c46645087ade45fe895e27feaccf0af778ae7
- Host-jump-01.png e8074823e80e1cf7eb5da1093d21d45bccf2e3e473164d3faf799de2280837d7
- Host-land-01.png 98e7370a2715b3c3166f835c84b129cf34e8a6528e14efb75e0af498e22eaf4c
- Screens w E/screens, native logs w obu izolowanych Saved/Logs. Nie publikować obrazów ani save.

## Doprecyzowanie po E1
Cztery widoczne okna były zamierzoną konsekwencją startu dwóch procesów z -log: każdy miał okno gry i ConsoleWindowClass tego samego PID. Nie uruchomiono czterech instancji gry. Samodzielna nawigacja przez kreator nie została zaliczona; przejście zapewnił użytkownik. Harness potrafił wysyłać rzeczywiste wejścia do zweryfikowanego HWND i przechwytywać klatki, lecz opóźnienie zdalnego odczytu obrazu utrudniło nawigację. W E2 odświeżać obraz i stan okna przed każdym krokiem UI; nie zakładać sukcesu bez dowodu. Użytkownik potwierdził brak widocznej postaci w kreatorze, zgodny z czarnym preview i LogSirrohUI; naprawa poza zakresem.
