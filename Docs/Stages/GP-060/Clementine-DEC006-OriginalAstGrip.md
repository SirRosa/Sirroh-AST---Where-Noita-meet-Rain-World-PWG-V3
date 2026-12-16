# GP-060: rzeczywisty chwyt na aktualnym terenie, podciągnięcie otwarte

16 grudnia 2026. Runtime i mapa z `cc4967b8736a8764d665857f004d8add1db5c03d`, DLL `dc04aad4630b2fd13fdb725c89b28fda0d93bdbc602346c084523f8cb33d7365`, lokalny wariant bez zapisu, 3367/128–10 — `345976f846c66809`, 2529 konturów i 12 właścicieli.

W próbie `ad44bdaf` oryginalny sygnał wejściowy AST wybrał chwyt. Natywny ruch i oryginalna animacja doprowadziły do rzeczywistego, widocznego zwisu na około x=602,32 cm z=−207,86 cm. Stabilny chwyt utrzymywał się przez kolejne sekundy. Próba nacisnęła Spację po potwierdzonym chwycie. `GP040_HANG_REFUSE reason=landing` odrzuciło przejście: nie było podciągnięcia ani wejścia w chód na górnej półce. Launcher prawidłowo zgłosił brak pełnego wyniku (exit 4 mimo normalnego końca procesu). Kamera, kolizja, natywny chwyt i niezmienione zapisy są potwierdzone.

Oddzielna kontrola geometrii: stopnie wygenerowane do skakania w 3367 mają szerokie podparcie stania, ale tuż niżej brakuje miejsca na kapsułę w pozycji zwisu. W 5150 sprawdzono statycznie dwa końce na półce x=−2360/z=−230; nie znaleziono jednak podejścia z normalnego miejsca startu w sprawdzonych zwykłych skokach. Nie oznacza to braku wszystkich możliwych dróg ani odbioru 5150.

Nie zmieniono istniejącego ruchu, chwytu, zabezpieczeń ani podglądu zaoferowanego Pawłowi. Następny krok: wybór lub przygotowanie dostępnej półki w generatorze bez łaty dla jednego seeda; ta półka ma obsłużyć zarówno prawdziwy zwis, jak i pełne podciągnięcie. Nie powtarzać sprawdzonych skoków, destrukcji ani kucania.
