# GP-000-X — ExportIndex (oczyszczony)

> **Aktualny stan: X2 — rzeczywisty eksport częściowy; pełny X pozostaje BLOCKED.** Wyniki X2 na końcu; treść poniżej do separatora to zachowany historyczny X1.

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


---

## X2 — 2026-11-28 (aktualizacja zastępująca decyzję STOP X1)
Run 20261128-GP000A-01; snapshot ca14293490b0e331a1e52a6b321c9ac983123d85; manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f. UE 5.8.1 CL 56057345. Poprzedni raport X1 zachowany historycznie. Prywatne dowody: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/. Surowe grafy, wartości, listy i logi pozostają lokalne.
**X2: 487 zweryfikowanych plików świeżego eksportu + 2 uzupełnienia IMC (489 plików, 487 unikalnych assetów), częściowe pokrycie.** Nie jest to kompletna lista aktywnych klas ani pełny eksport wszystkich pakietów.

| Rodzaj | Wynik |
|---|---:|
| Rekordy rejestru wybranych pakietów | 584 |
| Fresh pliki i assety | 487 |
| Tag skryptu PASS_SCOPED / PARTIAL / BLOCKED | 417 / 70 / 97 |
| Blueprint / AnimBlueprint / WidgetBlueprint / ControlRigBlueprint | 124 / 24 / 2 / 2 |
| Grafy niepuste / wszystkie | 145 / 152 |
| Nodes / connections / nodes z literalami | 21932 / 23627 / 6046 |
| Nodes z pinami / GUID | 21919 / 21932 |
| CDO próby / niepuste wybrane właściwości | 151 / 108 |
| SCS próby / niepuste szablony | 151 / 56 |
| Dependency lists / edges | 487 / 5494 |
| DataTable / niepuste CSV+rows | 19 / 17 |
| InputAction / InputMappingContext | 28 / 2 |
| Material / MaterialInstanceConstant | 59 / 10 |
| ChooserTable / AnimMontage | 36 / 112 |
| UserDefinedStruct / UserDefinedEnum | 43 / 9 |
| NiagaraSystem / NiagaraEmitter | 9 / 8 |
| World: bez ładowania, brak placed | 97 |

Tag PASS_SCOPED jest statusem technicznym skryptu, nie gwarancją pełnej semantyki: 69 rekordów ogólnych bez niepustych wybranych properties, 2 DT bez wierszy, 69 material PARTIAL (brak pełnych połączeń), 1 CDO error. 97 World BLOCKED. Dependencies rejestru nie oznaczają domknięcia tranzytywnego. 
**IMC poprawka:** stary Mappings jest deprecated od UE 5.7; lokalny InputMappingContext.h wskazuje DefaultKeyMappings.Mappings i MappingProfileOverrides. Trzeci commandlet odczytał IMC_Sandbox 37, IMC_AST 10; oba 0 profile overrides, wszystkie 47 z akcją i klawiszem, hashe eksportów i pakietów zgodne. Priorytety runtime nadal nieustalone.
 
Indeksy prywatne (SHA256):
- export-index-private.json: 952a8af55c42c6b84851e230d2bd8416823774a2b76600c316c1734131adb715
- validation-private.json: b003805c35a53ddfd67c847e8b5dc37f66f955c44f3ee28ecb03438c6380de8b
- imc-index-private.json: cc6a4ddb145e87227367c027573dbea99cbfd1325ce489ed2ced153b319cd7b4
- export2.py: 3e98c89a860dabd757a55a8ff6d677c9e3505a75ca49c554011d89a471411458

Indeksy zawierają realną ścieżkę i klasę, hash pakietu przed/po i A, narzędzie, UTC, prywatny plik/hash, scope i status. validate.py zweryfikował wszystkie 487 plików, zgodność A i hash przed/po; osobna kontrola 2/2 IMC, 47/47 action/key. Zachowano pierwotny indeks oraz osobny imc-index; nie dublować assetów przy konsumpcji. Właściciele B/C/D używają tych samych prywatnych dowodów.
