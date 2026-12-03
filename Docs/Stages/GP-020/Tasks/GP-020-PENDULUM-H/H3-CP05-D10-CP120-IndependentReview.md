# GP-020-PENDULUM-H-3 CP05 — independent CP120 declaration-validator review
2026-12-03 | FINAL_DELIVERY (bounded independent review) | CP120_BOUNDARY_ISOLATION_AND_NO_ADMISSION_ACCEPTED_SCOPED / CP120_FULL_DECLARATION_VALIDATOR_RECEPTION_BLOCKED_TWO_CONTRADICTIONS / B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT.

## 1. Exact pins and scope
Own HEAD 578fbd9a13a16e75db7f2ea0975c98e3607f0d97 (CP04). DEC034 3784cd79bba8df2230f3511cf9b5c5e055dc1ed6, blob 28187d3592298df87e3a224d32bfe76ffa311a54 as cited in CP120; DEC035 a524388fabd85e5711823345798a2148198ebe76, GP-020-Progress.md blob f0a020e9f401440f236ea08fb8ff9966cc04ca46 contains both decisions, read. Review only new CP120 verifier. Exact code/test commit c888225f7e4d1421831abd6eabdd4d356e8d5cdc, final delivery abed75cb0eb78367bd1d0430630c96c9b5ddea76. Independent Git compare confirms abed is one commit ahead and changes ONLY J3-D10-Checkpoint120.md, blob dfd1282d15acc86028c0c451bb0ba4d66ce34385. Correct orientation: source tested at c888, report at abed. Both exact verify.py blobs match.
- Tools/GP-020/D/FreshBaselineEvidence/verify.py a6d6684c213be5da5350fbe4965a651aa2becac9
- test_verify.py af4275136cbfeb0e812bf22ee837f57f7ab5cf25
- README.md affdc2cda14dfcac3a1c515402ddca465ddd1db6
- .github/workflows/pwg-fresh-baseline-evidence.yml def0beb143faf89ae162784f269f837c784878fe per source checkpoint.
CI 47167817378 API confirmed completed SUCCESS at exact c888 source commit. Read original job logs 144472646465 Ubuntu Python3.12.3 and 144472645934 Windows Python3.12.10, exact checkout/code/test blob hashes, 30/30 named tests ok on each, actual CP119_DOCUMENT_ONLY INCOMPLETE_NOT_READY pin 1d4ce9db9d6530b73229b59e55f5e8585ce8fcc7 in each. No rerun of CI or old suites; no CP119 re-audit or raw evidence acquisition. H02/B043 separate, not performed during this prioritized review.

## 2. Independent targeted execution
Fetched complete exact GitHub verify.py; transcribed into isolated assistant Linux container and verified git hash-object = a6d6684c213be5da5350fbe4965a651aa2becac9 BEFORE executing Python -B. No paired host read, no declared Windows path accessed, no UE/UBT/build/graph generation or import of owner test runner. Authored independent synthetic fixture, not owner fixture: Q:\H3\Private root, readonly Q:\H3\SDK, mutable Q:\H3\Log; ten mandatory input groups with separately named input-identity/group-closure proofs, two explicit dependency edges source→dependencies and target→rules, eleven families with exact counts and separate derivation/closure references, prefilter full_target_before_module_filter with action_count7/non_candidate_count2, private six proof references, external readonly/mutable proof references, one supplementary U+1F680 at end of longest path. SHA256s synthetic by design, manifest external pin calculated from exact serialized manifest bytes for each fixture. One case changes both manifest and certificate and recomputes the test pin to model an independently supplied new manifest; this does NOT bypass the actual external-pin rule. No real evidence or physical completeness claimed. Independently counted longest path 238 codepoints/239 UTF-16LE units before invoking validator.

19 selected cases, **17/19 expected dispositions**. 17 passed controls (one positive, sixteen rejection controls); two newly found false positive DECLARATIONS_CONSISTENT_REVIEW_REQUIRED dispositions. Every one of all19 actual reports retained b0_admitted=false, build_qualified=false, runtime_ready=false, physical_completeness_verified=false, independent_b0_required=true. This distinction is essential: false declaration consistency, NOT actual B0 admission.
| Synthetic case | Observed | Result |
|---|---|---|
| Positive239 supplementary | DECLARATIONS_CONSISTENT_REVIEW_REQUIRED, max239 margin20, all five declaration gates OK | PASS |
| 240 supplementary | INCOMPLETE_NOT_READY, max240 margin19, path_budget BLOCKED | PASS |
| Missing dependency coverage row | missing/extra dependency edge | PASS |
| Unreferenced declared dependency | unreferenced dependency input | PASS |
| Dangling dependency edge | dangling/self dependency edge | PASS |
| Missing rule input coverage | missing/extra input identity | PASS |
| Missing dependencies group closure | missing/extra group closure | PASS |
| Unclosed unity_pch family at239 | unclosed path family; budget alone OK | PASS |
| includes_non_candidate=false | prefilter must include noncandidate actions | PASS |
| Missing private absence field | private isolation: fields | PASS |
| Missing private verification reference | missing proof private-verification | PASS |
| Missing external mutable ownership | missing proof external-ownership | PASS |
| Missing external mutable rollback | mutable namespace: fields | PASS |
| External rollback using private proof | proof scope mismatch | PASS |
| Readonly external write | isolation_restore BLOCKED, also input readonly mismatch | PASS |
| Historical input without historical witness | missing proof historical-identity | PASS |
| Root prefix sibling false match | path outside exact physical namespace, also input path mismatch | PASS |
| Zero noncandidate count with includes_non_candidate=true | DECLARATIONS_CONSISTENT_REVIEW_REQUIRED, all gates OK | FAIL (F1) |
| Two distinct dependency edges sharing concatenated subject | DECLARATIONS_CONSISTENT_REVIEW_REQUIRED, all gates OK | FAIL (F2) |

For every rejection control expected INCOMPLETE_NOT_READY and relevant gate BLOCKED; all observed. No Python compilation of project/native code. Static result() always emits false physical completeness/B0/build/runtime and true independent B0 requirement; CLI exit0 only denotes declaration consistency, exit2 incomplete, not admission. Actual proof contents, physical alias detection, complete graph/input closure and true isolation/restore remain independent evidence obligations per README/DEC034. The original owner 30/30 tests and exact CP119 legacy-incomplete result remain valid, do not erase them or reinterpret CP119.

## 3. Two concrete changed-risk gaps in exact code
**F1 — noncandidate count=0 despite explicit full target/noncandidate claim.**
In families(), lines approximately 266–278: both prefilter objects must have includes_non_candidate is True; then non_candidate_count is accepted by integer(... default low=0) and only checked other <= total. A count of zero contradicts this H03/full-prefilter contract (DEC034 negative category3 rejects scope excluding noncandidate actions). Independent positive fixture change ONLY:
```python
m["prefilter"]["non_candidate_count"] = 0
c["prefilter"]["non_candidate_count"] = 0
# Bind exact mutated manifest bytes with external test pin as in normal fixture.
```
Actual max239 margin20, all five gates DECLARATION_CHECK_OK, status DECLARATIONS_CONSISTENT_REVIEW_REQUIRED. No B0 admission flags true. Not merely an omitted external witness: an internal contradiction passes. Minimal correction in D10: require positive noncandidate count for explicit includes_non_candidate=true contract, or separately specified explicit zero case with compatible scope/evidence contract (not H03). Add targeted regression for true+0 in both objects, alongside existing false flag test. Do not silently relax DEC034.

**F2 — ambiguous composite dependency proof subject.**
In provenance(), proof(e["witness"], "dependency-identity", a + "->" + b); input IDs are unrestricted nonempty trimmed strings, including delimiter "->". The pair key is a real tuple, but proof subject is not injective. Independent fixture retained original two edges and added three valid input IDs, with exact unique paths, hashes, input coverage and corresponding source_rules family count increment:
- input "rules->x" in rules group; input "source->rules" in source group; input "x" in dependencies group (kind pinned_dependency);
- edge ("source", "rules->x") and distinct edge ("source->rules", "x");
- use ONE dependency-identity proof ID for both edges with subject "source->rules->x", valid digest field. The first is not self/dangling, neither is the second, and every dependency-group input is referenced.
- Exact dependency sets, both coverage rows, all group and path family counts and manifest digest were consistent. The two edges are distinct but their concatenation is identical.
Actual max239 margin20, all five gates DECLARATION_CHECK_OK, status DECLARATIONS_CONSISTENT_REVIEW_REQUIRED. This contradicts README "Distinct scopes cannot be satisfied by an arbitrary proof ID for another scope" and exact dependency provenance. Not a claim that proof bytes are physically authentic; this is a structural subject-binding flaw detectable within declarations. Minimal correction D10: use injective typed/canonical structured subject representation (e.g. JSON encoding of ordered two-string tuple), or explicitly restrict input IDs to unambiguous grammar excluding delimiter and document it; regression with two distinct edge pairs above. Consider subject encoding compatibility/versioning if changing schema; no H-3 implementation. Do not require acyclic dependency graph merely from this case: completeness is a separate actual closure obligation.

Compact reproduction recipe for D10 using its own exact fixture/check helpers (same mutations as independent fixture; paths chosen to avoid forbidden characters):
```python
# F1:
m, c = fixture()
m["prefilter"]["non_candidate_count"] = c["prefilter"]["non_candidate_count"] = 0
# check(m,c) must block path_families
# F2:
m, c = fixture()
def add_proof(kind, subject):
    key = "H3P" + str(len(c["proofs"]))
    c["proofs"].append(dict(id=key, kind=kind, subject=subject, sha256=v.sha(key.encode())))
    return key
for i, group, leaf in [("rules->x","rules","r2"), ("source->rules","source","s2"),
                       ("x","dependencies","d2")]:
    p = m["private_root"] + "\\" + leaf + ".txt"
    h = v.sha(i.encode())
    m["inputs"].append(dict(id=i,group=group,path=p,sha256=h,origin="current",
                            kind="pinned_dependency" if group=="dependencies" else "data"))
    m["paths"].append(dict(path=p,namespace="private",families=["source_rules"],access=["read"]))
    c["input_coverage"].append(dict(id=i,sha256=h,witness=add_proof("input-identity",i+":"+h),
                                    historical_witness=None))
c["family_evidence"]["source_rules"]["count"] += 3
w = add_proof("dependency-identity","source->rules->x")
for a,b in [("source","rules->x"),("source->rules","x")]:
    d = dict(consumer=a,requires=b)
    m["dependencies"].append(d)
    c["dependency_coverage"].append(dict(**d,witness=w))
# check(m,c) must block rule_dependency_provenance
```
Recipe uses owner helpers for reproduction convenience; independently executed fixture was separate as described in §2. No full test suite rerun by reviewer.

## 4. Decision and next boundary
ACCEPTED_SCOPED: UTF-16 239/240, direct missing-rule/dependency/closure rejection, isolation/restore proof coverage, external namespace mode and direct scope mismatch, explicit no-B0/no-build/no-runtime flags, original CP119 legacy incomplete CI. **BLOCKED full CP120 declaration-validator reception** pending D10 correction of F1/F2 and only two changed-risk negative controls plus valid boundary control; do not redo CP119 or owner full suites. Not a new native blocker or claim of admitted build. No actual current baseline, full path set, physical identity/isolation/restore, or native graph established. DEC034/035 native route suspended, B0_PATH_BUDGET_BLOCKED, B1/B2 NOT_RUN, no queue/slot. D10 sole integrator, no D10 branch change by H-3. CP04 and earlier accepted scopes unchanged. H02/B043 separately pending; it may proceed separately after this checkpoint, not part of this review. No UE, compile, Tester, R03/H04, queue, Work/Codex or native action. Three actual PRE/INPUT/POST frames remain only for future authorized jump. No user decision needed. FINAL_DELIVERY of independent review (not validator acceptance or B0 admission).
