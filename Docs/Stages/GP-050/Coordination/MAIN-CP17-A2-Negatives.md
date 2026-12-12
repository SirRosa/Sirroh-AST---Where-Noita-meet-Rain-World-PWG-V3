# GP-050 CP17 — A2 initial negative channels completed

2026-12-12 01:11 CET. All four initial negative grant cases actually tested on pinned source 0e157e4a270e326e2242bd299d049bd0eae98a6d DLL cf89afd9d295fc7993746f2d1557c69649961f4c3209e9e50019679f8b3ba71e.

| Case | Runtime | Evidence |
|---|---|---|
| Missing | PASS_SCOPED | CP15 resume 7d3ac68948fa6b260fdddd051b9a345fb710e1d0 |
| Wrong profile | PASS_SCOPED | CP17 CP16 settlement 0502f2291bac7ef5475a7d0dd3a2d1c713f737d9 |
| Expired | PASS_SCOPED | CP17 CP16 settlement 0502f2291bac7ef5475a7d0dd3a2d1c713f737d9 |
| Revoked | PASS_SCOPED | Below |

Revoked actual runner52100 exit0 121.842s, host50052/client51636 exit0 faults[]. Local isolated grant had revoked=true, real client travel, native FailureReceived Error PWGv3_DEVELOPER_ADMISSION_DENIED. No reserve/attach/publish/client input ready, host remains sole inactive player. Protected saves and candidate inputs unchanged, slotReleased=true. Result SHA256 5475ec6569a9c222d9f2454426444cb5d14ed0eb8bcc2a59b024cc705425c395; host6d4eaf84098fbfb192b4faca51097574ad57f5fb4283dfc4eaf747c841a4f1ab, client e166498a07bfd0a551aba4f8853f4dde80c8283b64f57c7e97f99ac0d49001b0. Evidence D:/0 Sirro/Reports/GP-050-MAIN/CP12/20261211-GP050-D1-128-0e157e4a270e-A2-NEG-revoked/. Actual MP102 rollback and current census gate before both roles. No grant/session secrets exported.

A2 positive initial publication CP14 already accepted. All four negative initial credential cases now completed; no further duplicate runs. Explicit pre-barrier RPC/input denial, cancellation/timeout/old channel and live-domain J1/J2/J3/J4 remain open; no broad A2 or reconnect acceptance inferred.

I1E runner PID40396 launched after free census 01:11:52 under explicit operator allocation, exact MP102 gate. No production changes. Pending actual result.
