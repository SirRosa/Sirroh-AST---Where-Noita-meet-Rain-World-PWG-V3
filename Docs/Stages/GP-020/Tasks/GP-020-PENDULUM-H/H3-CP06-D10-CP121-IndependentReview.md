# GP-020-PENDULUM-H-3 CP06 — independent CP121 F1/F2 correction reception
2026-12-03 | FINAL_DELIVERY | CP121_F1_F2_ACCEPTED_OFFLINE_SCOPED / CP05_TWO_CONTRADICTIONS_CLOSED / B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / B2_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT.

## Exact provenance
Own branch work/gp-020-pendulum-hybrid, parent f8c2c071faa9ae128022dd092818e3b73d3f68bb, CP05 review blob 49378cbb41292fab0c921f22880d6775b8238d30. User-directed bounded review of the two CP05 findings only, DEC034/035 unchanged. D10 sole integration owner. CP121 tested source 898bb098131e58b90b857fd91b5a7639a7a7d110; final report commit f86661e2d2ce66bd980197d14e3b0a88473f97b5, J3-D10-Checkpoint121.md blob e947024255c16fb09ec585be6ad071f765900ab8. Independently fetched exact commits: source changes verifier/test/README/workflow and new checkpoint; final report changes checkpoint only. Exact verifier blob a4ec517edfd6483fc657bab05772d323b183393a and tests 890cb1a366333991bc3ab063de4d2486cebd2b9e from source commit. README 00d26369a5493dfa9b8849052c5117febc158799 and workflow a14faea75acaab43cf22a35388102c4386a911da per report/diff.
CI 47170778045 API completed SUCCESS at exact 898bb098 source head; independently read actual logs for Ubuntu job144483213135 Python3.12.3 and Windows job144483212646 Python3.12.10. Exact checkout and verifier/test hashes match, 3/3 named tests passed on each: test_cp121_zero_noncandidate_count, test_cp121_dependency_subject_collision, test_complete_239_supplementary. No full-suite replay or new CI run.

## Independent execution and results
In isolated assistant Linux container, reconstructed the exact CP121 verify.py from the retained CP05 byte-verified CP120 file (Git blob a6d6684c213be5da5350fbe4965a651aa2becac9) by applying only the five uniquely matched literal edits shown in exact source diff. Verified resulting Git blob a4ec517edfd6483fc657bab05772d323b183393a, 18441 bytes, BEFORE importing. Python3.13.5, python -B, no owner test module imported. Reused only definitions of independently authored CP05 fixture helpers, cut before prior suite's execution; updated synthetic dependency subject creation using standard JSON encoding independent of verifier helper. No CP120/119 tests rerun. No declared Windows path accessed. Fresh deep copies of synthetic certificates; independently serialized and pinned exact manifest bytes per test. Fictional data only, no evidence of real graph/physical identity.

All 9/9 independent targeted cases matched expected result:
| Case | Actual gate/result |
|---|---|
| F1: both objects declare zero noncandidate actions with full scope and includes_non_candidate=true | path_families BLOCKED: noncandidate actions: integer |
| F1: only manifest zero | path_families BLOCKED: prefilter scope/count contradiction |
| F1: only certificate zero | path_families BLOCKED: prefilter scope/count contradiction |
| F2: two colliding ordered pairs share legacy delimiter proof | rule_dependency_provenance BLOCKED: proof scope mismatch |
| F2: share first pair's canonical proof ID | rule_dependency_provenance BLOCKED: proof scope mismatch for second pair |
| F2: share second pair's canonical proof ID | rule_dependency_provenance BLOCKED: proof scope mismatch for first pair |
| F2: swap distinct canonical proof IDs | rule_dependency_provenance BLOCKED: proof scope mismatch |
| F2: correct distinct canonical proofs | DECLARATIONS_CONSISTENT_REVIEW_REQUIRED; all five declaration gates OK |
| F2: old certificate v1 with otherwise corrected proofs | structural_identity BLOCKED: unsupported or missing certificate schema |

Eight rejected cases produce INCOMPLETE_NOT_READY. In seven nonstructural rejection cases and one positive case, declared max239 UTF-16 (238 codepoints with one supplementary character), margin20, arithmetic gate OK; v1 structural rejection leaves arithmetic not evaluated. All nine retain b0_admitted=false, build_qualified=false, runtime_ready=false, physical_completeness_verified=false, independent_b0_required=true. No admission. No local execution of full suite, no prior CP119 or CP120 review repeated. Owner test count 3/3+3/3 separate from independent 9/9.

## F1/F2 reasoning and compatibility
F1: both non_candidate_count fields now require actual int >=1; prefilter fields must match, includes_non_candidate=true remains mandatory and count <= total. Zero with matching declarations no longer passes; one-sided zero also fails. This is the exact changed-risk issue from CP05, not proof of actual complete target.

F2: distinct ordered pairs ("source","rules->x") and ("source->rules","x") had identical old concatenation "source->rules->x". Independent expected literal subjects '["source","rules->x"]' and '["source->rules","x"]' match actual dependency_subject outputs and are distinct. Canonical JSON two-string ordered array with ensure_ascii=True and separators=(",",":") preserves pair boundaries and order, including delimiter characters inside IDs. Each coverage edge's witness must have matching kind and exact subject; shared or swapped proof IDs across these pairs now reject. Positive distinct proofs pass without B0. Schema change explicit: certificate v2, manifest v1 unchanged. Old v1 not silently accepted/migrated; old certificates must be reissued with pair-bound evidence and independently pinned manifest, not relabeled. Compatibility decision documented in CP121, not an H-3 change. Independent control only establishes corrected declared pair binding, not authenticity or sufficiency of evidence bytes.

## Disposition
ACCEPTED_OFFLINE_SCOPED for exactly CP05 F1/F2 at verifier blob a4ec517edfd6483fc657bab05772d323b183393a; both recorded CP05 contradictions closed. CP120 previously accepted limited scope preserved; no new claim of broader verifier correctness beyond these corrections. No new baseline, physical path/graph completeness, ownership/restore, or native admission. B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / B2_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT remain. D10 sole integrator. No H02/B043 or R03/H04, UE/UBT/compilation, Tester, slot, queue, source changes or CP119/120 repetition. No user action required. Only this report on own branch. FINAL_DELIVERY for this exact review.
