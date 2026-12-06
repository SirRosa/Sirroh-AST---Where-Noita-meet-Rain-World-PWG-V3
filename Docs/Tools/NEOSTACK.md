# NEOSTACK — decyzja w 30 sekund

NeoStack 4.0.17 / UE 5.8.1 / D:/PWG. Stan: 107 domen Lua + 255/255 akcji UE dopuszczonych. MCP działa. **Nie czytaj pełnego API. Nie uruchamiaj UE tylko po to, żeby poznać nazwy funkcji.**

1. Wybierz zadanie z tabeli. Otwórz tylko wskazany plik. Znajdź nazwę funkcji.
2. Jest pasująca funkcja? Otwórz [START](NeoStack/START.md) jeśli nie znasz transportu; pobierz tylko jej sygnaturę (Lua help/asset help albo UE describe). Wykonaj w przydzielonym zakresie.
3. Brak? Jeżeli lista metod jest zależna od assetu, sprawdź tylko jego help. Jeżeli nadal brak, użyj zwykłego ReMCP/native UE/C++; nie badaj innych domen bez potrzeby.

| Potrzebuję | Otwórz tylko |
|---|---|
| Blueprint, graf, węzły, piny, zmienne, RPC, komponenty BP | [01-blueprint](NeoStack/01-blueprint.md) |
| Asset Registry, wyszukiwanie, import, zależności, zapis assetów | [02-assets](NeoStack/02-assets.md) |
| Mover, locomotion, input, kamera, chooser | [03-mover](NeoStack/03-mover.md) |
| AnimBP, animacje, montage, blend, PoseSearch, Sequencer | [04-animation](NeoStack/04-animation.md) |
| RIG, Control Rig, IK, retarget, skeleton, LiveLink | [05-rig](NeoStack/05-rig.md) |
| Mapy, level, aktorzy, komponenty, streaming, HLOD, navmesh | [06-world](NeoStack/06-world.md) |
| Terrain, landscape, PCG, geometria, fracture, woda, foliage, Paper2D | [07-terrain](NeoStack/07-terrain.md) |
| Mesh, kolizje, LOD, Nanite, physics asset, ubrania | [08-mesh](NeoStack/08-mesh.md) |
| Materiały, tekstury, Niagara/VFX, RVT | [09-render](NeoStack/09-render.md) |
| GAS, efekty, AI, StateTree, Behavior Tree, EQS, SmartObjects | [10-gameplay](NeoStack/10-gameplay.md) |
| DataTable, curve, struktury, enum, lokalizacja | [11-data](NeoStack/11-data.md) |
| UMG, widget, HUD, UI, binding, animacja UI | [12-ui](NeoStack/12-ui.md) |
| Dźwięk, MetaSound, SoundCue, WaveTable, dialog | [13-audio](NeoStack/13-audio.md) |
| Testy UE, PIE, replay, wydajność, logi, screenshot | [14-test](NeoStack/14-test.md) |
| Reflection, klasy/properties, Python, pliki, config, source control | [15-native](NeoStack/15-native.md) |
| Katalog UE, skills, integracja MCP, guided check, generowanie | [16-tools](NeoStack/16-tools.md) |

**NIE NeoStack:** Git/commity, C++/build, sieć i rzeczywisty MP, własny runtime terrain PWG → terminal/ReMCP/tester. NeoStack tylko tam, gdzie API edytora daje konkretną korzyść.
**Zasady:** slot UE/BUILD, zakres przydziału, nie zmieniaj pozostałych projektów/engine/zapisów, nie obchodź odmów. 107/255 to katalog/uprawnienia, nie test każdego wywołania. Stan i dowody: [raport wdrożenia 2c7dd832](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/2c7dd832c9d46aca85d5851d05552c607a0da45b/Docs/Tools/NEOSTACK.md).
**Gdzie:** lokalnie D:/0 Sirro/Reports/NeoStack/NEOSTACK.md; na GitHub Docs/Tools/NEOSTACK.md (gałąź analysis/neostack).
