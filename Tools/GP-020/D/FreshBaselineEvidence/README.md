# DEC034 fresh-baseline declaration verifier (CP120/CP121)
Portable Python 3.10+ standard library only. Data-only; does not inspect any
declared Windows path, evaluate rules, run toolchains, load binaries, generate
a graph, or take ownership. Only explicit JSON inputs are read. No historical
B041 reconstruction or R03 reuse. Existing scoped preflight (Tools/GP-020/C/preflight.py
3811ae343f0d5a336cb2b20ddd0d40024f4fb38a and D/Runtime/D5-J3ScopedPreflight.py
7fbb4bf3db83f494370615647cf4a92a456247c5) checks real host state, so cannot be
invoked here. Reuse the exact-set and hash-pin design of J3H03JumpHandoff/repin_package.py
97a2f1807c992977e49d8168dced6c363607c942 and J3InitialFieldPackRepair/manifest.py
320a8518ec95fd7038f51b274627dd687dc58500; no imports of their filesystem,
Git or process routines. CP117/119 are schema examples, not ready certificates.

## Contract
One independent expected manifest SHA256 supplied by the reviewer (not taken
from the certificate). Two UTF-8 JSON files with duplicate keys rejected.
The manifest is an expected inventory; a separate certificate declares evidence
coverage against it. Manifest schema pwg-fresh-input-manifest-v1:
- baseline_id, private_root: identity and canonical physical Windows root.
- inputs: array of id, group, path, sha256, origin (current/historical),
  kind (source/data/pinned_dependency). All ten GROUPS in verify.py mandatory.
  Current identity is not historical identity. No stale PCH/OBJ/cache input.
- dependencies: array of consumer/requires input IDs, exact edges, each
  dependency-group input referenced. Actual completeness of inventory is
  independently established, not inferred from list membership.
- paths: unique physical path, namespace (private or declared external ID),
  families (one or more FAMILIES in verify.py), access (read/write/delete).
  Input paths must have exact read-only rows. All external paths must belong
  to a disjoint declared namespace by component boundary.
- namespaces: id, root, mode (readonly/mutable). No overlaps or aliases.
- prefilter: scope=full_target_before_module_filter, includes_non_candidate=true,
  action_count, non_candidate_count (both positive, non_candidate_count <= action_count).
  A true includes_non_candidate declaration with zero noncandidate actions is rejected.
  Counts describe the complete claimed
  pre-module graph, not the scheduled subset.
Certificate schema pwg-fresh-evidence-certificate-v2 (CP121):
- baseline_id and manifest_sha256 bind exact manifest bytes to external pin.
- proofs: array of id, kind, subject, sha256. Subject and kind exact-bound in
  checks. These are references to immutable supporting evidence, NOT evidence
  bytes verified by this linter; reviewer verifies their bytes, origins and
  sufficiency independently. Distinct scopes cannot be satisfied by an arbitrary
  proof ID for another scope. No claimed witness authenticates itself.
- input_coverage: id, sha256, witness (input-identity, subject id:sha256),
  historical_witness (historical-identity, same subject) or null for current.
  group_evidence: every required group -> input-group-closure proof, subject group.
- dependency_coverage: consumer, requires, witness of dependency-identity
  (subject canonical JSON encoding of the ordered two-string array
  [consumer, requires], ensure_ascii=True, separators=(",", ":")); exact edge set.
  For example, ["source","rules->x"] and ["source->rules","x"] are
  distinct subjects even though their old delimiter concatenations collide.
  Each edge must reference a proof of its exact ordered pair. Shared or
  swapped proof IDs across distinct pairs cannot satisfy this check.
  Certificate v1 delimiter subjects are not accepted by v2; reissue the
  certificate with explicit pair-bound evidence and the same independently
  pinned manifest v1. No automatic migration or historical reinterpretation.
- prefilter: same four manifest fields plus prefilter-closure witness
  with subject full_target_before_module_filter.
- family_evidence: all 11 fixed families, each {closed:true,count,derivation,
  closure,empty_reason}; path-family-derivation and path-family-closure proofs
  scoped to family. A zero count needs a nonempty reason and closure witness,
  and cannot be used for prefilter. A closed declaration is not a real proof.
- budget: lmax_utf16 and margin; recomputed over every declared path and root
  with strict UTF-16LE bytes/2; fixed <=239 and 259-max>=20. No supplied limit.
- private_isolation: root, clean:true, no_reused_outputs:true, ownership,
  absence, physical_identity, protected_before, rollback, verification:
  each proof kind private-<field> subject root.
- namespace_evidence: exactly declared external IDs. Readonly: mode,
  physical_identity (external-physical-identity) and noninterference
  (external-noninterference); no write/delete permitted. Mutable: mode,
  physical_identity, ownership, before, rollback, verification (external-<field>,
  except physical identity as above); scope subject id:root. Covers declared
  write/delete path set only, independently verify entire physical namespace,
  cleanup, concurrency, pre/post hash/absence and noninterference.
Canonical supported path grammar: drive-absolute uppercase drive, no slash,
dot/dotdot, empty or trailing dot/space component, device names, short-name
tilde aliases, ADS, malformed Unicode or non-NFC. Conservative supported
subset; unsupported spelling is blocked, not normalized. Casefold duplicate
and component-boundary root check plus exact root spelling. Lexical validation
does NOT detect real reparse points, hardlinks, SUBST drives, physical aliases
or undisclosed paths; physical_identity evidence must be separately reviewed.
No dynamic probes, no repair, no auto approval.

## Run
```text
python Tools/GP-020/D/FreshBaselineEvidence/verify.py certificate.json --manifest inputs.json --manifest-sha256 <independently-pinned-SHA256>
python -m unittest discover -s Tools/GP-020/D/FreshBaselineEvidence -p test_verify.py -v
```
CP121 changed-risk CI runs only the two new regression methods and the existing
239 boundary positive control. The full suite remains available via the command above.
The complete fictional in-memory example is fixture() in test_verify.py.
It deliberately includes external readonly + mutable namespaces and one
supplementary character at 239 UTF-16 units. All tests are fictitious except
read-only CP119 document pin/legacy-incomplete check. Five separate gates:
structural identity, rule/dependency provenance, path families, path budget,
isolation/restore. Structural failure leaves the other gates blocked/not
evaluated. Arithmetic OK on an incomplete declared subset does not close
other gates. Exit0 means DECLARATIONS_CONSISTENT_REVIEW_REQUIRED only; exit2
INCOMPLETE_NOT_READY. No result admits B0, qualifies build or runtime.
Independent review of evidence bytes, actual inventory closure, physical
paths and ownership/restore, then separate fresh B0 and admission required.
No actual new input baseline acquired or approved; CP119 remains incomplete.
