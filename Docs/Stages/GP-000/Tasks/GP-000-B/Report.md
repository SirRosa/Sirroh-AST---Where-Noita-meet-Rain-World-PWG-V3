# GP-000-B — raport dla Dyrygenta

Status: **BLOCKED — częściowy audyt statyczny udokumentowany; runtime NOT_RUN. Nie jest to VERIFIED ani zgoda na GP-010+.**

Baseline A VERIFIED: 20261128-GP000A-01, snapshot ca14293490b0e331a1e52a6b321c9ac983123d85, manifest SHA256 364be69da7161d7533ed916edc168b7b99d53719b5dfe9834a8a0ffce8a95f7f; UE 5.8.1 CL 56057345. BuildId 55116800 historyczny, zgodność DLL niebadana. Base dokumentacji 9587539e3f5bb19525edf5fa82fcb0e4be4926b5. Branch audit/gp-000-b. Main i wspólne dokumenty nie są modyfikowane przez B.

## Dowody
ReMCP online, odczyt manifestu i projektu lokalnego, bez edycji gry. Manifest SHA256 zgodny z A (PID22104). 97 source/config + 16 dodatkowych + 8 placeholder = 121 sprawdzeń plików (grupy mogą się pokrywać, nie deklaruję 121 unikalnych), 218 kandydatów assetów z manifestu MATCH. Nie pełny rehash całego projektu. 32 istniejące eksporty historyczne zinwentaryzowano; pełne dane pozostają prywatne. Porównanie 18 par asset/archiwum: 2 zgodne, 16 różne; aktualny BPC_Interaction i BP_Pushable_U_Crate zgodne z POI-v26-pendulum-and-contact.zip, starsze checkpointy inne. Eksporty grafów nie mają potwierdzonego hash powiązania z aktualnym pakietem; mtime nie wystarcza. BPC_Interaction i crate mają mtime 19.11, po starszych eksportach 13/16.11. Nie używać ich jako current graph. Nie twierdzę, że pozostałe eksporty są aktualne.

Prywatny katalog w oryginalnym projekcie: Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-B/.
- audit_b.py / static-private.json (SHA256 134551a568c06d8a257e93839b72a68fe9fa1d8529ade55de01fbc477a1843c6; PID20324)
- source_summary.py / source-summary.txt (PID1240); graph_summary.py / graph-summary.txt (PID12144)
- extra.py / extra-source-private.json / extra-summary.txt (PID14948)
- placeholder.py / placeholder-private.json (PID24992)
- archive_check.py / archive-crosscheck-private.json (PID11684)
- defaults_review.py (PID23664)
Dowody: lokalne, nie potwierdzano synchronizacji Drive. Nie publikowano third-party, licencjonowanych assetów, prywatnych danych ani surowych grafów.

Dokumenty projektu pobrane z GitHub: AGENTS, CONDUCTORS, TheGreatPlan, TheGreaterPlan, Bugs&Solutions, GP-000-DetailedPlan, GP-000-Progress, raport A. Pierwsze błędne ścieżki DetailedPlan/Progress zwróciły 404; poprawiono na root. Długie odpowiedzi częściowo obcięte przez narzędzie, użyto odpowiednich sekcji, nie deklaruję pełnego odczytu każdej linii tych dokumentów. Progress potwierdził A VERIFIED.

## Statusy
| Obszar | Status | Dowód |
|---|---|---|
| Baseline wybranych źródeł i assetów | STATIC PASS | SHA zgodne z manifestem, selektywnie |
| C++ input/movement/POI/combat/interactions | STATIC PASS w zakresie wymienionych łańcuchów | AST-Contracts.md / prywatne source summaries |
| Historyczne BP i konsumenci | częściowy STATIC PASS | graph-summary.txt; current graphs i kompletność cross-asset BLOCKED |
| Effective CDO/overrides, IMC mapping, Mover mode/prediction/root motion, GASP, cover/damage/NPC | BLOCKED | brak zweryfikowanego świeżego eksportu; brak uprawnionego slota UE |
| Y audit | STATIC PASS w zakresie zidentyfikowanych ścieżek, kompletność BP BLOCKED | Y-Audit.md |
| Macierz E | dostarczona; wykonanie NOT_RUN | Traversal-TestMatrix.md |
| Runtime/build/PIE, hitbox i zasięgi measured, multiplayer | NOT_RUN | zakaz uruchamiania; D audytuje replikację |
 
## Wnioski i ryzyka
RISK-001: kod POIKitBlock potwierdza warunkowe 2–3 adaptery AST na kwalifikujący się blok; nie koszt i nie liczba aktorów w runtime. RISK-002: bezpośrednia zależność bieżącego C++ od BPI/Actor/Spline i historyczny wielografowy indeks; zmiana jednej funkcji nie rozwiązuje kontraktu. RISK-003: **wymaga korekty historycznej hipotezy** — bieżące POIMovingTraversalComponent tworzy component-relative warp anchors i Mover based sync dla hanging, POIPushTraversal utrzymuje stabilną krawędź, body ma symulację; brak zamrażania w sprawdzonych metodach. Runtime nadal NOT_RUN. v2 Y jest aktywnym wymiarem gameplay przez lane, traversal, interaction, ragdoll, query/normal/clearance i combat. GP-020/040/130 wymagają adapterów/nowych providerów, nie globalnego zerowania Y.
 
## Prośba o slot (nie uruchomiono)
Potrzebny dedykowany slot eksportu read-only z autoryzacją Dyrygenta, bez równoległego B/C/D. Szacunek zajęcia sesji 20–45 min (planistyczny, nie obietnica; zależy od startu UE, liczby assetów i dostępności exporterów). W pierwszej kolejności 1) IMC_Sandbox, IMC_AST oraz wszystkie referencjonowane IA, mapping priorities; BP_PWGGameMode i BP_SirrohCharacter z pełną hierarchią SandboxCharacter_MoverPlayer_Ragdoll/Player/Base; CharacterMover effective mode classes/settings, Capsule, AnimClass, root motion, IK/Chooser/Montage, SCS i map instance overrides; 2) BPC_ParkourSystem, BPI_ParkourActor, ParkourActor, S_LedgeInfo, AC_TraversalLogic/GASP, beam/narrow BP, powiązane Choosers i warp/notify/anim consumers; 3) BPC_Interaction, BP_Pushable_U_Crate, BPC_MeleeCombat, BPC_Inventory, BPC_DamageSystem, BPC_CoverSystem, BPC_StateManager, AST_AI_Component, BP_InteractionActorBase, weapon/projectile/loot/AI assets referencjonowane przez te klasy. Rozszerzyć o konkretne referencje z AssetRegistry, nie zgadywać ścieżek. 
 
Metoda: przed/po SHA256 pakietów + manifest, identyfikacja asset path/class i package hash w każdym eksporcie, wersja narzędzia i timestamp. Istniejący exporter/analyzer najpierw sprawdzić read-only; w autoryzowanej sesji odczyt CDO/SCS/instance overrides i grafów wraz z pins/links/GUID/literals i references. Jeśli narzędzie wymaga zapisu/compile BP, zaniechać; żadnego save map/assets, nie zmieniać ustawień gry. Evidence wyłącznie prywatnie. Jeżeli nie da się potwierdzić efektywnych instancji bez PIE, przenieść pomiar do E po uzgodnieniu z D. Nie uruchamiać builda ani PIE dla B.

## Handoff
Dyrygent: zreviewować cztery pliki i dowody, przydzielić slot na uzupełnienie B albo oznaczyć jawne BLOCKED i przenieść konkretne runtime checks do E zgodnie z zależnościami. Przekazać GP-020/040/130 dopiero po akceptacji baseline; D zajmuje się siecią i zapisami. Nie zmieniano gry/config/BP/map/engine/save, nie klonowano projektu, nie inicjalizowano git w root, nie odczytywano ani nie modyfikowano backupu DEC-013. Jedyny lokalny zapis: prywatny katalog dowodów B i skrypty odczytowe. Nie wykonano kolejnego zadania.
