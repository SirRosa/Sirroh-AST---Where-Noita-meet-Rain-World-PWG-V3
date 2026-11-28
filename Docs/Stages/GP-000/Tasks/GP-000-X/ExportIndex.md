# GP-000-X — ExportIndex (oczyszczony)
2026-11-28 | run 20261128-GP000A-01 | snapshot ca14293490b0e331a1e52a6b321c9ac983123d85 | manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f.
**BLOCKED dla świeżych eksportów.** Indeks kandydatów nie jest indeksem odczytanych grafów. Zero świeżych BP/CDO/SCS/placed/DT/material exports. Nie publikować pełnych ścieżek licencjonowanych assetów, grafów lub danych zapisów.
## Indeks prywatny (jedna pozycja na plik pakietu)
W oryginalnym projekcie: `Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/export-index-private.json`
SHA256 `2257d7a56ac1c6749b8e98a6dbebdf227928982a3231b10bd5a731eca95ac3b5`.
Każdy z 1001 rekordów zawiera rzeczywistą względną ścieżkę pliku pakietu z manifestu A, grupy B/C/D/supplement, SHA256 przed/po, SHA256 z A, zgodność i datę UTC; CPython 3.11 hashlib SHA-256. Object path i class null (nie zweryfikowano AssetRegistry); brak ścieżki oraz SHA świeżego eksportu, narzędzie eksportu null, scope package hash only, status BLOCKED. Nie wnioskować o class, active references, grafie lub CDO z nazwy. Wspólny indeks deduplikuje po znormalizowanej ścieżce pliku (case-insensitive).
| Zbiór kandydatów | Liczba | Status |
|---|---:|---|
| B z static-private.json | 218 | PASS hash; export BLOCKED |
| C z asset-freshness-private.json | 414 | PASS hash; export BLOCKED |
| D z static-private.json | 149 | PASS hash; export BLOCKED |
| Dodatkowy heurystyczny filtr nazw pakietów | 481 | PASS hash; nie dowód dependency |
| Unia B/C/D/supplement | 1001 | 1001/1001 match A przed i po, 0 zmian |
| Pozostałe źródła/config/skrypty/wybrane binaria z manifestu A | 581 | 581/581 match A przed i po |
Liczby grup nie są rozłączne. Nie pełny rehash 10025 plików A, nie wykrywa wszystkich nowych plików w Content. Nie potwierdza kompletności żądań ani aktywnych klas; brak dependency expansion.
## Historyczne eksporty
B 32 rekordy eksportów, C 141 rekordów materiałów dowodowych (nie wszystkie JSON/grafy); dodatkowy przegląd JSON z Saved/POICheckpoints. 150 istniejących JSON po deduplikacji wejść, 62 z rozpoznaną strukturą graph-like, 0 z top-level kluczem package/asset/source SHA/hash. SHA samych historycznych plików zapisany prywatnie, nie dowodzi powiązania z pakietem. Nie zweryfikowano ewentualnego zagnieżdżonego lub zewnętrznego dowodu provenance, więc nie deklaruje się jego nieistnienia. Żaden historyczny eksport nie został uznany za aktualny; mtime i bieżący hash samego pakietu nie wystarczają.
`historical-provenance-private.json` SHA256 `9405cf65605364d1a01df9558530cc986f73210cc292fc7c3e903bc12e90872c` (PID 13500).
## Narzędzia
BlueprintAnalyzer 1.1.3: lokalny descriptor i deklaracje potwierdzają Node GUID, GraphName, Input/OutputPins, LiteralValues, connections, metadata, analizę zależności; brak dowodu uruchomienia z bieżącą DLL, pełności CDO/SCS/placed/material/DT oraz braku skutków ubocznych ładowania BP. Unreal Python commandlet istnieje, lecz nie dopuszczony do uruchomienia; Source/Tools: 96 skryptów .py/.ps1, skan markerów operacji, nie blanket approval. Nie znaleziono zweryfikowanej metody offline do odczytu pełnych grafów z aktualnych pakietów. Brak instalacji, builda, edycji pluginu/BP.
