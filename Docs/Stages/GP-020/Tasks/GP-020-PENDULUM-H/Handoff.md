# GP-020-PENDULUM-H | H0/H1 initial implementation
DEC-019, base 6af7af4a50a7370fc9a089490c3ab26c994c65f9 (CP68). Own branch work/gp-020-pendulum-hybrid; no host slots, no shared changes. H0 delivered descriptor and ownership below, H1 implemented, CI pending. No native parity, MP, deployment or UBT claim.

## Intent / owner / evidence
| Intent | Existing owner and contract | Proof scope |
|---|---|---|
| Swing, load, collisions | World32 boxes, hinges, pair and shared step | H1 actual offline tests: mass/inertia, local closure, gravity, energy, reaction force and contacts |
| Push, two players, wall wedge | World32 finite Drive and real capsules; AST input -> existing Mover on H2 | H1 portable tests; real AST/MP pending |
| Pull, grab/release | AST semantic authorization, existing owner/D7 joint runtime; PPT compliant attachment reference | NOT_RUN; no replacement state machine or joint transport |
| Moving support/jump | World32 ground/pointVelocity, Mover output once | H2 pending; no doubled base motion |
| POI/traversal | existing AST/GP-040, local point + identity | NOT_RUN dependency |
| Anchor loss | GP-030 geometry transaction + D7 common tick/history | H3 BLOCKED shared topology change; no fake anchor |
| Replay and authority | World32 snapshots, Coordinator/Session/JointRuntime, D7 receipt | H1 local replay only; v1 full-contact admission refused |

New explicit authored fixture: 300cm long x 10cm wide uniform rod, 200x60cm uniform payload; 3/60kg reference from original, friction .4 chosen as editable initial trial, no Chaos coefficients copied. Anchor static mask zero, rod/payload real rotating box, adjacent collision off, explicit local anchors, SI inertia m*(halfWidth_cm²+halfHeight_cm²)/30000. X/Z to Box2D x/y, positive solver angle maps to negative UE +Y right-handed rotation. Geometry is a deliberate compact walkable payload, not native asset matching. Zero explicit damping/motor/spring/limits compatible subset only. Thresholds in tests are initial engineering sanity gates, not product SLA; comparison thresholds require GP-023 before target campaign.

PPT reference: main GP-020-E ResearchReport.md §6 Chain and pendulum, §4 GrabObject, §6 Grapple: local hinges and adjacent collision suppression, semantic grab independent of passive contacts, visual cable not second solver. No vendor assets copied. Original PENDULUM diagnostic owner untouched; tests use existing World32 probes and actual native readback only, no runtime diagnostic implementation.

## D7 / PENDULUM exchange — concrete incompatibility
CP68 JointedSeed32.h blob 4bd38522c8f00e40732d268c07995bf4d49e3ec9: NativePendulum branch of valid() requires rod.noContacts=true. Full-contact H descriptor intentionally cannot appendV1. Explicit rod-noncontact compatibility fixture is separate, never a full-contact claim. AuthorityReceipt32::capture calls valid(s), so same issue at receipt. Wire Body already carries noContacts; proposed separate hybrid assembly capability with explicit validator and registry/admission review, no relaxed NativePendulum checks or old-peer silent fallback. D7 sole integrator; full-contact initial admission, generation/feature provenance and later detached 2/1 topology need review. No patch to production at this checkpoint. H1 tests actual full-contact world via existing World32 and existing snapshot/replay, and valid legacy fixture separately. No independent sync system. 
Next: inspect actual CI logs exact SHA, correct genuine failures, prepare exact D7 seam delta plus earliest safe H2 candidate. Runtime not yet ready for Tester queue; resource authorization pending. No local or production changes. Rollback: branch-only additions, pinned CP68 unchanged; delete/revert new files only after review. No new world or restart needed for offline; eventual UE isolated fixture requires Tester build and fresh session, no production save change.
