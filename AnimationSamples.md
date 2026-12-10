# Animation Samples — PWG v3

Katalog darmowych kandydatów na animacje do przyszłego wykorzystania. Nie jest planem wdrożenia ani poleceniem dla bieżącego etapu. Docelowy szkielet: UEFN; preferowane źródła UE5 Manny/Quinn lub humanoidy nadające się do IK Retargetingu. Stan researchu: 2026-12-10. Animacje nie zostały jeszcze pobrane, retargetowane ani sprawdzone w PWG v3.

## 1. Gamma Studio — Free Animation Pack
- [Fab — pobranie paczki](https://www.fab.com/listings/8de31c5d-93bc-4bd4-9606-ca789ce91b99)
- Darmowa paczka 24 animacji mocap dla UE5, Manny/Quinn. Licencja Fab: sprawdzić warunki przy dodawaniu do biblioteki.
- `AS_M_Tense_Unarmed_OpenDoor_QuickTimeShoulder` — Door Bash, uderzenie barkiem w drzwi; połączenie ze sprintem, jeśli klip nie zawiera rozbiegu.
- `AS_M_Tense_Unarmed_OpenDoor_QuickTimeKick` — wyważenie kopnięciem, odpychanie i niszczenie słabych przeszkód.
- Injured Idle / Injured Walk — ciężkie obrażenia, osłabiona lokomocja.
- Walk Forward / Backward, przejścia B→F / F→B, Turn In Place 90° L/R — zmiany kierunku i lokomocja bojowa.
- Unarmed Gesture — NPC; Rifle Idle/Walk i ADS Idle/Walk — opcjonalnie broń palna; Walk Left/Right — mniejszy priorytet w 2D.

## 2. Kevin Iglesias — Human Throwing Animations FREE
- [itch.io — darmowe pobranie, wybierz Godot/Unreal](https://kevdev.itch.io/human-throwing-animations-free)
- [Strona autora i warunki licencji](https://www.keviniglesias.com/assets/throwingAnimationsFREE.html)
- 103 pliki, warianty męskie/żeńskie, pliki Blendera; retargeting do UEFN do sprawdzenia.
- Throw Ball / Small Stone (R) — kamień, butelka i lekkie przedmioty.
- Throw Small Thrown Weapon (R) — nóż, toporek, baza do rzutu mieczem.
- Throw Spear (R) — włócznia/oszczep.
- Throw Boomerang (R) — rzuty boczne.
- Sheathe / Unsheathe (R) — chowanie i wyciąganie broni.
- Hit Reaction, Death, Default/Combat Idle — walka; Walk/Run w 8 kierunkach (Root Motion/In-Place) — lokomocja.

## 3. Cosindra — MotionSmith (Free Throwing Animations)
- [Biblioteka darmowych rzutów](https://cosindra.ai/motionsmith/free-animations/throwing)
- UE5 Manny, FBX/GLB/BVH, Root Motion; animacje generowane przez AI. Pierwszy take oznaczony jako darmowy, wymagane konto; inne warianty mogą być płatne. Sprawdzić warunki licencji przed integracją.
- [Overhand Throw](https://cosindra.ai/motionsmith/motions/throw-overhand) — lekki kamień, butelka.
- Grenade Throw — niewielkie przedmioty, wazon.
- Knife Throw — noże i lekka broń.
- Shot Put — ciężki kamień, jednoręczne wypchnięcie.
- Baseball Pitch — dynamiczny rzut lekkim przedmiotem.
- Football Pass — przedmioty średniej wielkości.
- Fireball Throw — ewentualna magia.
- [Left-handed Overhand Throw](https://cosindra.ai/motionsmith/motions/overhand-throw-left-hand), Left-handed Knife Throw, Football Pass i Fireball Throw — warianty leworęczne (pozostałe w katalogu powyżej).

## 4. KinemIQ — darmowa biblioteka animacji
- [Pełny katalog](https://kinemiq.app/animations/) — CC0, humanoidalny szkielet, FBX/GLB/BVH.
- [Shield Dash](https://kinemiq.app/animations/shield-dash/) — szarża, alternatywna baza Door Bash po poprawieniu rąk.
- [Shield Bash](https://kinemiq.app/animations/shield-bash/) — krótkie uderzenie ciałem.
- [Overhand Throw 1](https://kinemiq.app/animations/action-overhand-throw/) i [Overhand Throw 2](https://kinemiq.app/animations/action-overhand-throw-c11/) — kamienie i lekkie przedmioty.
- Dodatkowi kandydaci z katalogu: Move – pushing, Walk – carrying, pickup_kneeling, Move – vault, Move – climb up 1 m / 2 m, Move – wall run, Hit – knockback, akcje kopnięć i miecza. Nie oznacza to zastąpienia istniejącego AST.

## 5. Mixamo — darmowa biblioteka Adobe
- [Mixamo](https://www.mixamo.com/)
- Defender — potencjalna baza szarży/powalenia (dopasowanie klipu wymaga podglądu).
- Szukać: rzuty, podnoszenie, noszenie, pchanie, walka, poruszanie i interakcje.
- FBX, humanoid; retargeting do UEFN. Użytek w grze dozwolony zgodnie z licencją Adobe; nie redystrybuować surowych animacji.

## 6. Quaternius — Universal Animation Library
- [itch.io — Universal Animation Library](https://quaternius.itch.io/universal-animation-library)
- Ponad 120 animacji, CC0; lokomocja, walka, interakcje — konkretne klipy i kompatybilność do sprawdzenia.

## 7. Rokoko — darmowe zasoby Motion Capture
- [Rokoko Resources](https://www.rokoko.com/resources)
- Dodatkowe paczki mocap do wyszukania: ruch, reakcje, interakcje, podnoszenie/rzucanie.
- Nie potwierdzono jeszcze konkretnego klipu ciężkiego rzutu; warunki licencji zależą od paczki.

## 8. CMU Motion Capture Database
- [CMU Mocap](https://mocap.cs.cmu.edu/)
- Biblioteka danych ruchu do wyszukania rzutów, podnoszenia i noszenia; potrzebna konwersja oraz retargeting. Wybrać klipy i sprawdzić warunki wykorzystania danych przed integracją.

## Rzuty — brakujące animacje i docelowe zastosowania

| Typ | Przykładowe obiekty | Kandydat |
|---|---|---|
| Light | Kamień, butelka | Kevin Iglesias / Cosindra / KinemIQ |
| Medium | Cegła, wazon | Grenade Throw / Football Pass (bazy do adaptacji) |
| Weapon | Nóż, topór, miecz | Throw Small Thrown Weapon / Knife Throw |
| Spear | Włócznia, oszczep | Throw Spear |
| Heavy | Duży kamień | Shot Put (baza jednoręczna) |
| Heavy Two-Handed | Beczka, skrzynia, duży wazon | Brak zweryfikowanego darmowego klipu |

Opcjonalna płatna referencja (nie część darmowej listy): [Kevin Iglesias — pełna Human Throwing Animations](https://kevdev.itch.io/human-throwing-animations), zawiera Throw Big Rock.

Dobierać klip do masy, wymiarów i chwytu obiektu; IK dłoni dopasować do geometrii. Fizyka i moment wypuszczenia przedmiotu pozostają po stronie mechaniki gry w płaszczyźnie X/Z. Przed użyciem potwierdzić licencję komercyjną konkretnego assetu, poprawność retargetingu, Root Motion, kontakty dłoni/stóp i zgodność z gameplayem. Repo przechowuje linki, nie surowe pliki licencjonowanych animacji.
