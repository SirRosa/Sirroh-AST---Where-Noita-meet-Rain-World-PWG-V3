# GP-000-B — raport dla Dyrygenta

> **Aktualizacja B2 — aktualny wynik i korekty na końcu.** Wcześniejsza część zachowana jako historyczny raport B1; B2 zastępuje statusy oraz dane H w swoim zakresie.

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

---

## B2 — wynik iteracji na świeżych danych (aktualny)
**DOSTARCZONO / STATIC PASS_SCOPED — do niezależnej weryfikacji Dyrygenta.** Główne kontrakty i wykonywalna macierz E dostarczone. Nie jest to VERIFIED ani runtime PASS. Zastępuje ogólny BLOCKED i prośbę o osobny slot B z B1; poszczególne ograniczenia poniżej.

Baseline jak B1; X2 commit 1967098816e704fcd804ce42b25c30d6284ed3ca. Progress X2 ACCEPTED_SCOPED, CONDUCTORS §8, DetailedPlan B/E i X2, dostawy B1 i ExportIndex/Coverage B/C/D odczytane. Użyto ReMCP (prywatny istniejący X2), GitHub (dokumentacja/commit), bez MCPENROUZ/UE. D pierwszy slot; B nie potrzebuje własnego uruchomienia. Nie powtarzano 1582 package hashes ani eksportu 487 assetów.

**Dowody:** Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-B/B2/
- evidence-index-private.json SHA256 a4acf0667f006baa97121c53b89854430c129f7485188a596ec23660c3a26cfe (PID24968); zawiera SHA indeksów X2 zgodne z ExportIndex oraz lokalnych skryptów i wyników B2.
- contracts-private.json SHA256 68e39dc70cdcb55566c112b0bffa7e27a4a410ede83db4afbc2d424077f90ac4 (PID14840; 46 celowanych eksportów z SHA i baseline_match przed/po wg X2, 16298 nodes, 333 dopasowania node/pin dot. ledge/spline, nie unikalni konsumenci; 2 dodatkowe IMC).
- review.py / review-private.txt PID11584; details.py / details-private.txt PID8600 (dodatkowe wybrane classes i krawędzie); warp.py / warp-private.txt PID12276; fixtures.py / fixtures-private.txt PID12748; chains.py / chains-private.txt PID20104; actions.py / actions-private.json 28 IA PID24968. Dodatkowe skrypty rehashowały odczytywane eksporty, nie wszystkie pakiety. PID11584/8600/12276/12748/20104 exit0. Wynik PID14840 i 24968 zawiera końcowy SHA, bez osobnej obserwacji exit w pierwszym odczycie. Synchronizacja Drive niezweryfikowana; bez publikacji surowych grafów.

| Kryterium | B2 wynik |
|---|---|
| Główne kontrakty C++/BP, hierarchia, configured CDO/SCS | STATIC PASS_SCOPED; B1 snapshot + świeże X2 |
| 47 IMC mappings / 28 IA | PASS action/count/modifier/trigger scope; **47 FKey names nieczytelne**, zob. niżej. Configured priority 0/0 potwierdzony w SetupInput; effective priority E |
| RISK-002 | STATIC CONFIRMED: stored LedgeActor/Spline, closest/distance, transitions/LastSpline, type/style, IK/warp. Cover/beam/narrow i GASP osobne kontrakty. |
| RISK-001 | STATIC CONFIRMED warunkowe 2–3 adaptery C++; native ParkourActor Construction Script pracuje na spline; koszt/ilość runtime NOT_RUN |
| RISK-003 | korekta B1 utrzymana: native world warp i C++ component-relative adapter, body sim/base. Runtime rotacja/detach NOT_RUN. |
| Combat/interaction/AI/Y | STATIC PASS_SCOPED główne ścieżki; niepełne parent pushable/AI, weapon/chooser/instance |
| E-B00 i B01–20 | dostarczone z configured parametrami i obserwacją real input; wszystkie runtime NOT_RUN |
| Build, gameplay, network, isolation | NOT_RUN w B2; D/E odpowiadają za bramki |

### Istotna korekta X2 / minimalny brak
W 37+10 mapowaniach action/modifier/trigger są czytelne, ale wszystkie 47 key to opaque FKey z adresem i pustymi nawiasami struktury; zweryfikowano oba SHA, odczytano imc.py, który serializuje key poprzez ogólną funkcję properties. Nie wolno podawać fizycznych klawiszy z takich rekordów. **To wada formatu dowodu, nie dowód błędu inputu.** C++ side bindings znane z B1; native B00 odczytuje klawisze i aktywne priorytety. Odczyt offline z nieznanego binarnego layoutu UAsset bez zweryfikowanego parsera nie daje wiarygodnych par; nie zgadywano.

Proponowany celowany uzupełniający odczyt w już przydzielonym slocie C, jeśli możliwy bez zmiany gry / dodatkowego startu:
1. Tylko IMC_Sandbox i IMC_AST (ścieżki z imc-index). Dla każdego DefaultKeyMappings.Mappings zachować kolejność/action, z FKey odczytać FName lub zweryfikowaną nazwę przez dostępny reflected accessor/export-text/Kismet input key display function; jeżeli API nie ujawnia nazwy, read-only widok edytora IMC w E. Dodatkowo Hold threshold dla czterech IA_InventorySlot, modifier swizzle order/deadzone jeśli dostępne. Wymóg: 47 par z czytelną nazwą, nie repr. Nie uruchamiać nowego UE tylko dla tej czynności bez koordynacji.
2. Jeśli C już odczytuje placed pawn/GM: rozwinąć dokładnie CharacterMover_GEN_VARIABLE CommonLegacyMovementSettings_0 i StanceSettings_0, pięć movement mode subobjects w SandboxCharacter_MoverBase; rzeczywiste wartości jump/gravity/max speed/stance, root motion mode i linked AnimClass. Nie traktować CDO mode class jako instanced override. Brak do E-B00/B01–13.
3. PullPushObject_C (parent BP_Pushable_U_Crate) i AST_AI_Component_C (SCS template BP_SirrohCharacter, dokładny package z istniejącej referencji, nie nazwa zgadywana). Celowany graph/CDO/SCS jeśli obecne w AssetRegistry; nie wszystkie weapon/loot/AI warianty. Jeśli brak/ryzyko ładowania, E-B18/19 obserwuje behavior, GP-130 przed implementacją doprecyzowuje. W tym samym slocie C może zweryfikować obecność F2/F4/F5 beam/narrow/pendulum/ledge; brak placed nie blokuje B2.
4. Metoda jak X2: pre/post package SHA vs A, hash eksportu, read-only bez compile/save/PIE. Nie wymaga pełnej analizy chooser rows/anim notify assets: E-B05–13 obserwuje faktyczny wybór/montage i przerwanie; GP-020/040 musi ustalić root motion/chooser outputs przed adapterem. B nie rezerwuje slota i nie blokuje audytu na tych brakach.

**Handoff:** rekomenduję akceptację B2 w zakresie głównych kontraktów i wykonalnych testów E zgodnie z CONDUCTORS §8; Dyrygent weryfikuje próbki fresh graph links, RISK-002, wartości CDO/SCS i defekt FKey. E pozostaje WAITING do dopuszczenia D i pozostałych kryteriów; nie nadaję VERIFIED. Przekazać C minimalny odczyt, jeśli możliwy, inaczej E-B00. W żadnym wypadku nie zastąpić testu real input samą dokumentacją. Nie zmieniono gry, BP/config/map, engine, zapisu ani backupu DEC-013; nie uruchomiono UE, nie ingerowano w cudzą sesję, nie klonowano; lokalne zapisy tylko B2 evidence. Nie pełny rehash projektu po B2 (równolegle D/C); nie twierdzę o ich operacjach. Nie rozpoczynać GP-010+.
