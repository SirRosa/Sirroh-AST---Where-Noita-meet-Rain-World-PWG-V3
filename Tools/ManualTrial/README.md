# Wspólny panel prób ręcznych PWG

**Narzędzie:** `Tools/ManualTrial/trial_panel.py` (Python 3 + Tkinter, bez dodatkowych pakietów).

Panel nie steruje grą, nie zamyka procesów i nie nadaje PASS na podstawie zaznaczeń.
Operator potwierdza obserwacje, opcjonalnie wpisuje komentarz (UTF-8, wielowierszowy)
i wybiera „Zakończ próbę i zapisz wynik”. Esc działa tylko w aktywnym oknie panelu;
zamknięcie panelu działa identycznie. Nie używać Alt+F4 na oknach gry.

## Podłączenie do istniejącego runnera

1. Dodaj katalog `D:/PWG/Tools/ManualTrial` do ścieżki importu. Wczytaj własny JSON
   z etykietami i aktywnymi polami w kolejnych fazach (przykład: [beam.example.json](beam.example.json)).
   Etykiety, etapy i kryteria należą do konfiguracji danej próby, nie do modułu.
2. Przydziel nowy katalog wyników i unikalny identyfikator run. Utwórz panel:
   
   ```python
   from trial_panel import StopMenu, durable_bytes, split_log
   panel = StopMenu(out, run, config)
   panel.set_stage("VISUAL", "Sprawdź widoczność")
   # W pętli istniejącego obserwatora:
   panel.pump()
   if panel.stop:
       status = "STOP_OPERATOR"  # zakończ obserwację, nie uznawaj za PASS
   ```
3. Przed zamknięciem gry zachowaj próbki, pełne dotychczasowe logi i ich hashe.
   Przekaż rzeczywisty wynik do `panel.seal({"run": run, "status": status, ...})`.
   Powoduje zapis `before-close.json` razem z komentarzem, zaznaczeniami, żądaniem i
   identyfikatorem. W przypadku nieudanej operacji zapisu nie deklaruj odbioru.
4. Dopiero potem zamknij wyłącznie własne procesy według zatwierdzonego runnera.
   Zachowaj także końcowe logi, sprawdź ich prefiksy i wynik sprzątania.
   Zapisz finalny wynik poprzez `panel.finish_result({"run": run, "status": status, ...})`
   i wywołaj `panel.close()`. Komentarz zostanie przeniesiony bez zmian, także przy FAIL/STOP_OPERATOR.

## Dowody

- `operator-observations.json`: bieżące pola, komentarz, etap, historia zaznaczeń.
- `operator-stop.json`: zapis żądania stop z aktualnymi polami i komentarzem przed zakończeniem.
- `before-close.json`: zapieczętowany wynik przed zamknięciem procesów.
- `runtime-result.json`: finalny werdykt wraz z tym samym komentarzem i wynikami sprzątania.

Test rzeczywistych kontrolek panelu (bez uruchamiania gry):
```powershell
python D:/PWG/Tools/ManualTrial/test_panel.py "D:/0 Sirro/Reports/ManualTrial-NOWY-ID"
```
Opcja `--inspect` pozwala obejrzeć normalne okno przed zakończeniem.
Test używa jawnego przykładowego komentarza, nie jest dowodem rozgrywki.
