# GP-000-E — BaselineMetrics (częściowe, rzeczywiste)
E1, UE 5.8.1 CL 56057345, AST_V1_18Editor Win64 Development. CPU Ryzen 7 5800H (8c/16t), RAM system 29909643264 B, NVIDIA RTX 3060 Laptop GPU driver 591.59, D3D12 SM6/PCD3D_SM6, raytracing=0, actual RHI texture pool 3292 MB (70% of reported 4703 MB). Windowed 1280x720 w obu procesach, device profile WindowsEditor. Effective scalability/VSync/FPS cap nie zmierzone. Host gameplay z Client pozostającym w menu, monitor polling, możliwy wpływ drugiego procesu i DDC/monitor. Nie porównywać do czystego SP. World Test seed 1650571932, 6 regions, 4160m, start surface X0/Y0/Z689, nie S1–3. Przejście menu wykonane ręcznie przez użytkownika przed wejściem harnessu (potwierdzenie po runie); brak kontrolowanej cold/warm pary. Nie twierdzimy, że zebrano reprezentatywny baseline FPS.

## Native log metrics
| Event | n | Time (ms) | Kontekst |
|---|---:|---:|---|
| Host menu LoadMap | 1 | 1592.751 | RHI |
| Client menu LoadMap | 1 | 2159.035 | Host w menu |
| Host gameplay LoadMap | 1 | 22239.156 | inicjalizacja world + spawn |
| Chunk 0 | 1 | 1463.6 | async collision=0; terrain 19.4, veg 40.4, underground 1229.3, POI 174.4 |
| Chunk -1 | 1 | 226.0 | async collision=0; 13.4,8.9,134.7,68.9 |
| Chunk 1 | 1 | 239.1 | async collision=0; 12.9,4.8,143.5,77.9 |
| Chunk 2 | 1 | 217.0 | async collision=0; 13.5,6.7,130.2,66.6 |
| Chunk -2 | 1 | 258.8 | async collision=0; 13.5,7.1,151.4,86.8 |
| Chunk -3 | 1 | 178.8 | runtime async collision=1; 3.0,14.8,93.1,67.9 |
| Ground before D | 1 | 19.98 | native PWG_GROUND frameMs, sweepAvg 0.0115 ms |
| Ground after D | 1 | 24.56 | frameMs, sweepAvg 0.0139 ms |
| Ground after jump | 1 | 23.32 | frameMs, sweepAvg 0.0251 ms |

Initial 5 chunk durations measured 2404.5 ms sum, not GPU/frame latency or entire load time. Native 3 frameMs samples are on-demand snapshots (n=3) and not a continuous frame series; do not infer FPS/p95/p99/hitch distribution. Sweep sample count per diagnostic unknown, not per-frame sampling. All floor samples hulls=162, normal Z=1, no penetration. Chunk -3 runtime event observed while D held; not validated seam/stream eviction. Chaos "Input trimesh contains 8 bad triangles" repeated in logs; runtime impact unknown. Client startup texture derived-data memory estimate > available limit logged.
Actual SaveGame size: profile 2548 B; first world 2539314 B; final world 2539812 B. Time between poll observations is not save duration; one logged failure (Report). No validated save/load/rejoin timing.

## Missing
Raw continuous frame series n=0 (no CSV in either Saved/Profiling); p50/p95/p99 frame times, hitch histogram, CPU game/render, GPU time, RAM/VRAM workload series, actor/component active counts, async cook/queries full series, net RTT/bytes/packets/tick and save/load/join duration = NOT_MEASURED. No fabricated threshold. E/perf_e.py prepared but no valid dataset; next E iteration warm-up and 3 matched runs, explicit settings, separate SP/MP.
Raw Host log SHA a5272f7aedc72f563b77cd347fa81a889bd602f10678c250593ceb982340dd19; Client log 0b262a8e3c71bccdbadcf38ea8ef1339a1b463dd4c4e24502cb502cd37e068d2. E/Host-runtime-extract-private.txt, Client-runtime-extract-private.txt, final-evidence-private.json.

## E2 — ciągły native UE CSV
Jeden proces SP1 PID20692, bez drugiego menu; D3D12/SM6, 1280x720 windowed, Ryzen 7 5800H, RTX3060 Laptop GPU driver 591.59. Runtime t.MaxFPS=0, r.VSync=0, sg.ResolutionQuality=100, pozostałe 10 sg.* quality groups=3. Nie jest to packaged build. Monitor bezpieczeństwa działał w tle. 
Warmup po Test LoadMap (15:15:09.083), pierwszy warm capture ~15:16:06. Warm próby 20s idle lub 10s D + 10s A, ok. 22s capture włącznie z console start/stop. Dwie pary, zbliżona trasa, nie identyczna liczba actorów/stream cache (257 -> 210). Nie trzy pełne 60s próby; G rozstrzyga dodatkowy pomiar. Cold/mixed capture od startu menu, nie czysty cold gameplay. File names Profile(20261128_<czas>).csv, raw E2/csv/Host i perf-summary-private.json. CSV parser używa końcowego dynamicznego nagłówka i pomija meta wiersze; liczba klatek zgodna z UE log.
| Capture | Seed / scenariusz | n | sec | p50 ms | p95 ms | p99 ms | max ms | >33.3ms | >50ms | >100ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|161414|Test, mixed menu + load|6960|71.313|6.630|16.644|21.477|13699.33|14|10|6|
|161606|Test idle 1|1357|21.979|16.011|17.780|20.625|50.623|2|2|0|
|161646|Test D/A 1|1239|22.012|17.194|20.246|24.232|154.497|7|4|1|
|161712|Test idle 2|1342|21.955|16.189|18.151|20.278|50.803|2|1|0|
|161739|Test D/A 2|1285|21.974|16.840|18.891|20.865|50.033|3|1|0|
|162206|847 cave/POI real input after setup teleport|515|8.836|16.865|20.471|23.673|50.834|1|1|0|

| Capture | GameThread p50/p95 ms | RenderThread p50/p95 ms | GPU p50/p95 ms | PhysicalUsedMB p50 | Actor count |
|---|---|---|---|---:|---|
|161606|16.014/17.747|8.958/10.159|5.323/5.740|9519.371|257|
|161646|17.230/20.175|9.943/11.726|5.861/6.592|9540.117|210–262|
|161712|16.205/18.274|9.345/10.884|6.137/6.673|9538.492|210|
|161739|16.831/18.933|9.750/11.088|5.977/7.160|9538.250|210|
|162206|16.838/20.588|6.787/8.092|4.409/4.788|9788.281|146|

OS RAM/VRAM separate from UE PhysicalUsedMB: E2/SP1-memory.csv 56 samples ~2s interval, PID20692 WS 9979822080–10007859200 B; private bytes 14089965568–14238273536 B; Windows GPU process counters dedicated 3906621440–4041105408 B, shared 259211264–259473408 B. 3 GPU counter instances; sums per process, not total adapter. Actual camera X ranges Test move 1 -4299.48..-648.203 (return -651.669), move2 -4326.194..-651.669 (return -681.946). 5223 warm surface frames + 515 cave, total 5738 gameplay + 6960 mixed. 
Test LoadMap 13.048050 s. 847 generated/loaded logs, full native log timestamps and chunk/cook events preserved; no fabricated aggregate chunk/cook percentile. SP2 847 reload prior cave location NOT restored, actual autosave errors; not a successful save latency sample. MP: handshake to welcome observed 15:35:40.423 -> .567 (not RTT), travel LoadMap 294.416 ms; host Join succeeded .888, client fatal 43.908, ~3.02s after host join. No steady state MP frames, RTT, packets, bytes/tick due crash. Component-level/async cook full timing series not analyzed; save latency not measured. E-PERF PASS scoped core SP, C11 full 3 comparable runs BLOCKED; MP performance blocked.
Raw index E2/final-evidence-E2-private.json SHA ad062ab8282b575c4e5ae8d2827b53a6430b899735f44281bd3f3c23dff337c9; mixed CSV SHA 9693f25c47b5585935f3cafa5bdf3b4e49c63efd44c7b565f0ca94732855ba50; all individual CSV SHA in index. Raw logs SP1 1d6758c98c7b62f2a152934460c3465a1c2aafcb5b2fcacc5446db242252d7e5, SP2 d913f06304213df17ecd8a99340809d5e08d51aa72f030cc7e736df2f11ceb2c.
