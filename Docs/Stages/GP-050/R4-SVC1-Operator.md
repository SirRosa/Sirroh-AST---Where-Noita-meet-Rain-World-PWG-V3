# GP-050-R4-SVC1 — DEC-050-033 operator handoff
Base: work/gp-050-main at 0ef60e0dc2625e6a7fec6594071da8a26eee93fd.
Separate branch work/gp-050-r4-service. No merge, game, UE, installation, elevation, ACL change or trust creation performed by SVC1.

## Delivery and build
Local isolated artifacts: D:/GP050R4SVC1/out/R4SupervisorHost.exe and R4ServiceLifecycleTests.exe. The executable is **not installed**. SHA-256 (raw physical files):
- R4SupervisorHost.exe: e0d73bb1063b698b83a8fbc4b675fe04105ad52eef530b9b013a14eac21cce03
- R4ServiceLifecycleTests.exe: e468ca77b251dbb00a390dcb0a6775ebedb04156fbef3bf15e4d8618debbbb1a
- R4SupervisorHost.cpp: ee47a55d2500f2b21f238b41020858523ef94bc55cd37b89f394c32f20f11e00
- R4ServiceLifecycle.h: 80d9f9f7441aaea5fdcfadac07b681e8b50bf8078b47d31c270291067e4af25b
- F5RotationSupervisorWin32.h: 5d9782ead483d816cbb861f907902a418ab4c96074a56898fb4b364e6e37d18b

In a standalone output directory adjacent to the source root, from VS 2022 x64 native tools prompt (17.14.39 used; no UE):
    cl /nologo /std:c++20 /EHsc /O2 /MT /I..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public ..\Tools\GP-050\R4SupervisorHost.cpp /Fe:R4SupervisorHost.exe Advapi32.lib
    cl /nologo /std:c++20 /EHsc /O2 /MT /I..\Plugins\AST_PWGv3\Source\AST_PWGv3\Public ..\Tools\GP-050\R4ServiceLifecycleTests.cpp /Fe:R4ServiceLifecycleTests.exe Advapi32.lib
    R4ServiceLifecycleTests.exe

Local compile+test PID10748 exit0; host-build-03.log, test-build-03.log, lifecycle.log in out. First two standalone build attempts failed on missing sparse-checkout Integration/Persistence headers; hydrated exact pinned headers from deployed read-only source, dependency walk checked 29 files, no unchanged blob mismatches. Local token SYSTEM=False ADMIN=False. PID33544 exit0: R4_SERVICE_LIFECYCLE_PASS cases=10 connection_classification=8 inert_worker=1 actual_SCM=NOT_RUN. Console preflight and all three service modes each exit3 R4_AUTHORITY_DENIED service principal, fixed root absent before/after. No actual SCM acceptance or rotation claim.

## Lifecycle
Fixed own-process SCM service PWG-R4-Test. Only service-preflight, service-provision-fresh, service-serve accepted in addition to original console modes. Command-line config fixed at launch; any SCM start arguments rejected. All service modes require real SYSTEM and session 0. RUNNING after real validation/readiness; one-shot modes report success only after actual checks or verified genesis. STOP/SHUTDOWN request cooperative drain; STOP_PENDING checkpoints every 250ms with 10s wait hint. Idle connection wait 1s; in-flight receive/send/ack 4s each and CAS polling up to 30s. Actual durable I/O may take longer; never kill the process or interrupt a durable CAS. Wait for STOPPED and retain evidence. Faults: 2 invalid args, 3 principal, 4 protected namespace, 5 invalid/unprovisioned ledger or failed genesis, 6 endpoint, 7 worker failure, 8 SCM reporting/dispatch failure. Nonzero worker result maps to ERROR_SERVICE_SPECIFIC_ERROR. Normal timeout/rejected client is not a lifecycle fault. Windows Application event log markers (best-effort, no source registration) accompany SCM status. No arbitrary command/child process/IPC path added.

## Operator only — authorization and preconditions
Clementine reviews this branch and arranges an authorized **human Windows administrator** on main PC only after CP234 and the runtime slot are clear. SVC1 must not perform this operation. Do not use any former runner, self-elevation, task scheduler, token impersonation, PsExec or alternate privileged launcher. No production trust or saves. The exact test world, seed, epoch, side and legitimate host USER SID must be supplied by MAIN14 (no guessed values), and operator must confirm identity is a real account rather than group. Preserve hashes of actual current saves and original relevant system/service inventory before proceeding. No new account or right changes are needed for LocalSystem SCM identity; no service SID substitution for the existing SYSTEM/session0 contract.
The fixed path C:\ProgramData\PWG-R4, its ancestors, and fixed service PWG-R4-Test must be checked before **any** changes. If root or service exists, an ancestor fails existing policy, reparse, access denied, hash mismatch, or another endpoint occupies the fixed namespace: STOP. Do not modify ancestors, existing root/service, policy, other service or saves. Operator plan is read-only and defaults to Plan. It verifies source hash, fixed paths/service absence and ancestor ACLs. If script execution policy does not permit the reviewed script, do not change/bypass policy; use an authorized environment with permitted scripts or manually reproduce the read-only checks and record the result. Local policy blocked .ps1 loading (Restricted default); parser zero errors. Fixture test command in a permitted environment:
    powershell -NoProfile -File Tools\GP-050\R4ServiceOperatorPlanTests.ps1

Example (operator fills exact values, run in a permitted PowerShell environment):
    $sha='e0d73bb1063b698b83a8fbc4b675fe04105ad52eef530b9b013a14eac21cce03'
    $source='D:\GP050R4SVC1\out\R4SupervisorHost.exe'
    $plan = & .\Tools\GP-050\R4ServiceOperatorPlan.ps1 -Binary $source -Sha256 $sha -World $world -Seed $seed -Epoch $epoch -Side $side -HostSid $hostSid | ConvertFrom-Json
    $plan | ConvertTo-Json -Depth 12
Record plan JSON, exact observed ACL/owner, save hashes, timestamp and operator approval in an existing admin-controlled evidence location **outside** the new root. Record each successful creation immediately (path, type, SHA256 if file, exact owner/DACL SDDL, service ImagePath/account/start mode/type). This ledger is required even if a later step fails. A plan alone is not proof of ownership.

## Install / verify (authorized operator manually)
1. Recheck plan just before creation. Create the previously absent root C:\ProgramData\PWG-R4 with New-Item -ItemType Directory, without -Force; if creation conflicts STOP. Check it is the newly created empty physical directory, not reparse; record ownership. Set owner BA and protected DACL only on this newly created root (not ancestors):
       $root='C:\ProgramData\PWG-R4'
       $security=New-Object System.Security.AccessControl.DirectorySecurity
       $security.SetSecurityDescriptorSddlForm('O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)')
       Set-Acl -LiteralPath $root -AclObject $security
   Verify actual owner BA, protected DACL allowing only SYSTEM/Administrators and no reparse/foreign files, then create R4-Trust with inherited protected rights and verify owner SYSTEM or BA (if needed set owner on this newly created directory only). Store MUST be empty. No game save paths involved.
2. Stage binary directly under the protected root only after ACL validation. Recheck source hash, use [IO.File]::Copy($source,$plan.exe,$false) (no overwrite), verify staged SHA256, owner SYSTEM/BA, no untrusted allow ACE or reparse. If any mismatch STOP, retain evidence. Do not stage from a mutable path as SCM ImagePath.
3. Create only the planned, previously absent demand-start own-process service using the SCM, with fixed staged preflight ImagePath:
       New-Service -Name $plan.serviceName -BinaryPathName $plan.images.preflight -StartupType Manual
   Default account must be LocalSystem. Verify exact name, PathName, StartMode Manual, ServiceType Own Process, StartName LocalSystem, stopped/PID0 via Get-CimInstance Win32_Service -Filter "Name='PWG-R4-Test'". If any mismatch STOP. Record exact config and each artifact. No auto-start or failure actions.
4. Save read-only CaptureStopped inventory using plan JSON as PlanFile before start. Start service normally with Start-Service -Name PWG-R4-Test or sc.exe start PWG-R4-Test, **no extra arguments**. One-shot preflight may already be stopped by the time status is read. Verify actual stopped with both exit codes 0 and R4_AUTHORITY_PREFLIGHT_READY marker from fresh Application event(s), not old logs. If marker/status missing, do not declare PASS. Check the store remains empty.
5. Explicit fresh genesis only: while stopped, recheck empty store and exact service identity. Change only this owned service's ImagePath to plan.images.provision using Invoke-CimMethod on the exact Win32_Service instance with MethodName Change and Arguments @{PathName=$plan.images.provision}; require ReturnValue=0 and re-read exact config. Start normally. Verify actual exit0 and R4_AUTHORITY_GENESIS_VERIFIED, expected 0.generation/.writer.lock, no unplanned files. Do not repeat provision if any ledger content exists or operation failed.
6. While stopped, set ImagePath to plan.images.serve in the same manner, verify exact config, start. Verify Running and actual SYSTEM session0 process, R4_AUTHORITY_READY generation=0, protected staged executable SHA256. MAIN14 alone runs genuine authenticated native handshake, denied unrelated client, shared reader fence, rotation/recovery/viewport/ACK/dedup evidence per DEC-050-033 after CP234. No synthetic acceptance.
7. Normal stop: Stop-Service -Name PWG-R4-Test; query status/checkpoints until Stopped, process gone. Do not force-kill or retry while STOP_PENDING; if durable I/O stalls retain evidence and investigate. Record final exit state and exact artifacts.

## Manifest and rollback
CaptureStopped reads ONLY the fixed root/service while stopped; verifies exact plan, ACLs, hashes, no reparses, and allowed ledger filenames. Capture after initial installation, after each one-shot, and final stop; store JSON in existing protected evidence location outside root. Compare initial ledger and new entries, only record actual owned artifacts. Preserve full diagnostic evidence and approved store contents outside root before deletion. Do not recapture a foreign/mismatched manifest simply to make cleanup pass.
    & .\Tools\GP-050\R4ServiceOperatorPlan.ps1 -Action CaptureStopped -PlanFile $planFile
    & .\Tools\GP-050\R4ServiceOperatorPlan.ps1 -Action VerifyRollback -PlanFile $planFile -OwnershipFile $finalOwnedFile
VerifyRollback is read-only and requires exact equality of service path/account/type/start mode and every manifested path/type/hash/owner-DACL. Any unexpected file, hash/ACL mismatch, reparse, running process, missing evidence, or uncertain ownership: STOP; do not delete.
Only after operator approval and verified absence of running service/process/endpoint:
- Delete only the newly created service PWG-R4-Test using sc.exe delete PWG-R4-Test; require success and independently verify service absent (wait for SCM handles to close; no force).
- Recheck each manifested file against its SHA/SDDL and absence of reparse before removing that literal file. Remove only recorded files from R4-Trust, then the empty R4-Trust directory, staged executable, then empty root. No wildcard, -Recurse, deletion of a pre-existing store or ancestor, or change to other ACLs. If any unexpected entry appears, stop and preserve it.
- Recheck no fixed service/process/endpoint or root remains, original save hashes and relevant original inventory unchanged. Keep evidence/Windows logs, do not clear logs.
Partial installation failure: stop own service if created; preserve evidence; use per-creation ledger, not the complete CaptureStopped routine, to verify and remove ONLY actual new matching artifacts in reverse order. If ownership cannot be proven, stop without deletion. No pre-existing path may be adopted.
Final outcome of this assignment is engineering delivery, not actual R4 PASS. Actual installation, preflight, genesis, rotation, and rollback remain separate operator/MAIN14 acceptance.
