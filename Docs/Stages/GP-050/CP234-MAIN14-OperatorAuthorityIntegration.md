# CP234 — DEC-050-037 local Authority integration

Source f86c37fa68c848c8022323489e153a110cc362c5; package tool bb18782c8717aeb3689d10dcbae7df08613d3336. **GAME_BUILD_PASS / INERT_DELTA_PASS / HUMAN_CONFIRMATION_NOT_RUN.** Existing CP227 untouched.

## Supported local operator entrypoint (only on reviewed new candidate)
The native host runs the existing NP9/128/10 loopback gates, with explicit host-only -PWGv3GP050LocalOperator and fresh CP234-OPV2-* namespace. Use the candidate preparation tool only with a sealed receipt from this build:
```powershell
python -B D:/PWG/Tools/GP-050/CP234OperatorCandidate.py prepare --run CP234-OPV2-001 --port 17830 --receipt-sha 3a9f2a8615be2674c69ab2c5706611a335483f22c52f4cbf67885be7e6ef8ffc
```
This creates only new empty role directories including host Saved/GP050 and host-only journal, emits inert templates, never launches or issues. Do not execute until package seal verified and actual free slot. Only authorized human operator starts host from own active local Windows session, using host argvTemplate and replacing its evidence nonce with a fresh local GUID, as in previous CP234 host handoff. No client/grant at bootstrap. Check host's actual gate/world/scope markers and process/endpoint (non-secret status only). On the local host game console request **PWG.Operator.JoinNew** or **PWG.Operator.ReconnectLatest**. The second selects latest actually retired native principal, not a supplied client ID. Read the OS Windows Hello prompt (action, subject, domain, terrain revision), explicitly approve or cancel. Each operation requires a new OS verification; no credential arguments. Successful issuance shows local-only receipt in host window; no selector/profile through ordinary log/chat/commit. Native admission remains authoritative, no grant from the executor. If OS verification fails/unavailable, active account/session does not match, host state changes, or local dialog is unavailable, stop and report. No alternate approval path. A human with authorized local account and Windows Hello enrollment must actually perform these actions; the executor cannot verify Clementine's personal identity or substitute remote automation for that authentication.

## Implementation
Shared production/inert transaction and atomic Windows store relocated to plugin private Operator directory; Tools forwarding headers preserve existing verifier. Native operator UI is non-reflected, no RPC, no approval flag. Windows UserConsentVerifierInterop RequestVerificationForWindowAsync called on actual foreground process-owned window, verified current active console WTS user/domain SID vs token, same authentication LUID/session/host creation identity, local protocol and desktop. Only OS Verified result accepted, one-shot expiry and rechecks. Operator designation is external authorization for the actual local account, not proof of personal identity; controlled same-OS-identity D50 threat model unchanged. Native principal selection derived from actual never-admitted/new or retired history, slot/capacity guards, native and field revisions, pinned scope/host/operation, one-shot consumed on success/failure, cryptographic selector, exact existing ledger compatibility and same-directory atomic publication with revalidation on game thread. No ACL, production auth, existing grant access, or R4 edits.

## Actual receipts
- Initial focused standalone build PID15140 exit0, PID32608 61/61 PASS. Final build PID43188 exit0 and test PID38740 **67/67 PASS**, covering missing/replayed confirmation, wrong account fixture, host/scope/revision/slot/lifecycle/expiry mismatches, late authority loss, positive inert JoinNew and ReconnectExisting, native selection/capacity. Raw Windows consent bridge compiled; no actual Hello dialog or grant emitted.
- Editor PID39180 exit6: SDK target guard excluded IUserConsentVerifierInterop, UE TRUE/FALSE macro conflict. Corrected local SDK declaration guard and constants; final native Game PID43268 exit0, 19/19, 97.43s, EXE SHA256 d6590041c6c612efe9670482e3180abaf76882db7ce0547cff57e22b6c173b6e. Final Editor rebuild pending. No claim of actual UI runtime/auth.
- UAT PID50656 exit0 but incorrectly staged to literal $stage directory under engine due shell variable argument. Not accepted; no deletion attempted. Corrected literal absolute stage invocation PID51528. Do not claim sealed package until terminal result and receipt.
- CP227 EXE a22e055dfdefc192fa53fab42d1bddc3b0f90671b5bce921675df2d3b4eb773c unchanged; PID20176 actual save inventory 2/2 unchanged. No real grants, live registry reads, protected host or trial, ACL or Lygn. J2–J4 NOT_RUN. 

- Corrected UAT PID51528 exit0, proper separate stage CP234-OperatorStage, seal PID36532 exit0 51/51; receipt SHA256 3a9f2a8615be2674c69ab2c5706611a335483f22c52f4cbf67885be7e6ef8ffc. Candidate packaged, actual operator and host NOT_RUN. Editor rebuild still pending; no fresh role directories or operator action invoked by this turn.

## Final Editor and prepared operator handoff (09:51 CET)

- Final Editor PID36516 exit0, 9/9, UBT 74.77s. Plugin DLL SHA256 885a255c3004259c9e3c019bbeea40be6ad3eea7304df3ec071db11d4ef74ef0 (without space); log UBT-CP234-Editor-final.log SHA256 076bcbbcdbc777b6a92ef2be6f7ca20b6fb195cb789a506aae9754f1125d1052. SDK compilation conflict resolved; existing numeric and Windows include warnings remain. Game and sealed package unchanged. Original package receipt retains the historical Editor state at sealing, not rewritten.
- Preparation PID15928 exit0, CP234-OPV2-001, six empty leaves including fresh host GP050. Read-only verify-prepared PID44404 exit0 checks the exact new namespace and sealed package, status PREPARED_NOT_AUTHORIZED, launchAllowed=false, host operator flag only. Combined subprocess test wrapper was denied by device policy; no negative-test result claimed. No existing registry or save touched. Save inventory PID15088 2/2 unchanged.
- PID40640 exit0 at 09:51 CET: shared slot clear, zero TCP/UDP local endpoints on 17830 (observation only, no reservation).

The run is **prepared, not started**. Do not execute prepare again for CP234-OPV2-001. Obtain the same inert host configuration with:

```powershell
python -B D:/PWG/Tools/GP-050/CP234OperatorCandidate.py verify-prepared --run CP234-OPV2-001 --port 17830 --receipt-sha 3a9f2a8615be2674c69ab2c5706611a335483f22c52f4cbf67885be7e6ef8ffc
```

Only the actual authorized local human operator, in the intended Windows account, should start the host using the returned host-only template (fresh evidence nonce, no grant or client, recheck free slot and port before launch). Require actual native gate/world/scope readiness before any operator command. Only that human can complete the Windows Hello prompt. No remotely asserted authentication, no approval by chat or automated click. Actual positive OS verification, local UI receipt and J2–J4 remain NOT_RUN. The new candidate is build-ready for the operator; it is not a runtime acceptance. 
