# GP-040-A15 — CP205 / NP:131 comparison
2026-12-08, DEC-040-018. Base 05f7bcc7a6dc645833781293ebd150001da2f102 (CP203).
Status: DIAGNOSED failure mechanism, root trigger not yet isolated. CP204 FAIL_RUNTIME, no Vault acceptance.

## Evidence (UTC from role logs)
| Event | CP202 | CP204 |
|---|---|---|
| Client welcome | 14:23:25.958 | 14:35:27.899 |
| Client map load | 0.596 s | 2.451 s |
| Host join success | 14:23:28.287 | 14:35:32.969 |
| First AP install | 14:23:28.392; frame185, confirmed4978 | 14:35:34.183; frame7, confirmed5608 |
| Rollback ahead of PendingFrame0 | 5011 | 5642 |
| Initial C0 AP/C1 SP rig preparation | 14:23:28.462/.465 | 14:35:34.276/.280 |
| First interpolation failure | frame186 14:23:28.496, LastWritten5011 To5016; subsequent 5017/5018 | frame8 14:35:34.401, NP:131 |
| Replacement AP C2 boot | latest_sp5021 interp5021 | latest_sp5878 interp5812 |
| Fixture | 14:23:31.926 | 14:35:40.129 |
| First J3 paced send | 14:23:32.175 | 14:35:40.370 |

UE NetworkPredictionService_Interpolate.inl:131 in fixed interpolation Reconcile: LocalFrame=ClientRecvData.ServerFrame; ToFrame=TickState->Interpolation.ToFrame; ensure ToFrame==INDEX_NONE || LocalFrame-ToFrame<Frames.Buffer.Capacity(). CP204 violates that invariant during initial AP/SP startup, before reset, terrain fixture, TX1 and any gait input. Later C2 boot shows SP backlog 66 ticks (~1.1s at 60 Hz), not the exact assertion operands. CP202 recovered from smaller interpolation faults; it was not free of NP faults. Both have owner gate admitted=0 reason=2 before action. CP203 diff introduces only harness gait audit/capture in Probe11 and Runtime32; neither that capture nor a Vault start was reached by CP204. J3 pacing cannot explain the earlier ensure. Host input starvation occurs around startup in both; subsequent CP204 stall and gaps can be effects of ensure reporting, not proof of cause. Exact SP instance, buffer capacity at failure, operands and source of initial divergence remain unproven. Do not patch base NP, enlarge buffer, suppress ensure, change timing policy or claim stable startup.

Pre-network combat warmup 344/344 both, 3713.853 vs 4971.321 ms. Hypothesis to discriminate: initial join/actor readiness and interpolation clock lag before reset, not live Vault logic. Inspect existing traces, then (after pilot grants slot) run one startup-only observation with unchanged CP203 binary and identical net configuration, record first AP/SP receive/interpolation frames before any reset/action; compare actual cold/warm startup and ensure. No physical input automation.

## Gait
CP202 client x/vx in cm and cm/s: -283.50/172.668, -273.88/207.101, -253.99/263.840, -235.01/298.169, -203.17/331.175, -180.49/344.876, -157.09/354.293, -127.15/362.059. Front x40: at vx298.169 reach275.01 exceeds old235 max; at reach167.15 vx362.059 outside 150/300. Actual authored walk165/run375/sprint585 reported by existing AST bridge. CP203 read-only Probe11 audit uses165/375 ±5 and max reach300, no motor admission expansion. CP204 never reaches it. No actual selected PoseSearch row/time yet. Keep old CP195 fixture proof separate; obtain real row/start and natural speed; rederive lead envelope/landing/tail proof from actual authored selection rather than replacing constants or admitting unproven rows.

## Provenance
CP202 host SHA256 CB613CBFD574710B14722E31E0355C4B41A9D2DE941608459F7D6E3BDF605BA1
CP202 client SHA256 6089A8368A6D9EB71FEEC36ED22CBE85E50BEFA01F30DF36508FE803E8E25E85
CP204 host SHA256 875B7166F787C4820F0A8386836051D348D5C3F060895BC3DF1A94E9C9F30890
CP204 client SHA256 E75C9019F97FDA7A77421CE108185C0F7C812E96641A919CE0C222B568836137
CP203 DLL pin 1c88b19809cc400e49c44a333edbc49a74d6b685c236bfa4789638b3ece39ca6.
No production code or local project changes. CP78 and NeoStack denials respected. UE/BUILD not started by A15: pilot handover not yet confirmed in this chat. W40-5 remains unaccepted.
