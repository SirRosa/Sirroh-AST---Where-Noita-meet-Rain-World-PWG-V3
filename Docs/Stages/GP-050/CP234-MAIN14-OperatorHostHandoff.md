# CP234 — local operator host handoff (DEC-050-032)

**HOST_PREPARED_NOT_STARTED / LIVE_AUTHORIZATION_PENDING.** Clementine confirmed as the authorized operator; this is not confirmation of a running host or an issued grant. Preserve CP234 checkpoint 0ef60e0d. No CP57/CP79, no R4 work, no ACL change, no old grants or saves.

## Prepared game-side objects

Run CP230-OP-CP234-20261215; exact CP227 Development Product NP9/128/10. Loopback candidate 127.0.0.1:17830. CP230 remains unchanged and is only the inert configuration generator. CP234 adds an independent **read-only** handoff, not a launcher or issuer:

```powershell
python -B D:/PWG/Tools/GP-050/CP234OperatorHandoff.py
```

Actual PID45844 exit0: 51/51 immutable package files match, 5 empty required leaves, 16 exact directories including parents, no reparse paths or grant registry. Leaves created with normal inherited permissions:
- CP227 staged project Saved/ChatGPT/PWGv3/GP-010/CP230-OP-CP234-20261215/GP-010-B/roles/host/1/Saved/SaveGames
- same role host/1/bridge
- same run client/1/Saved/SaveGames and client/1/bridge
- D:/PWGT/CP230-OP-CP234-20261215/F5-Isolated/TerrainJournal

No files created in those namespaces. No GP050 registry directory or credential was created by MAIN14. This verifier is for the prepared empty run only; it correctly refuses a used namespace. Do not run CP230's fresh-namespace verification again for this already prepared run.

## Actual supported host entrypoint (operator only; not executed)

Native executable: D:/PWG/Saved/ChatGPT/PWGv3/GP-050/CP227-GameStage/Windows/AST_V1_18/Binaries/Win64/AST_V1_18.exe.
Working directory: its staged AST_V1_18 project directory.
Native map travel: /AST_PWGv3/Maps/L_PWGv3_Sandbox?listen.
All exact Product NP9 role paths, fixed NP and fixture switches are in the handoff's hostOnly.argvTemplate. The added native host-only switch is -PWGv3GP050J2Host; without it initial Developer admission alone cannot open the active J2 path. Source at exact CP227 confirms J2NativeAdmissionReady and the existing post-network flush hook. No remote URL option can enable this host pilot.

The following is a **manual local PowerShell operator procedure, not an executed launcher**. Do not execute it now. Only after K8CI actually finishes, exclusive slot/port are confirmed, and Clementine approves the host-only startup, the authorized operator may perform this exact native invocation. Host bootstrap is not the protected join/reconnect trial; no client or grant supplied here.

```powershell
$raw = & python -B D:/PWG/Tools/GP-050/CP234OperatorHandoff.py
if ($LASTEXITCODE -ne 0) { throw 'Prepared namespace or package invalid' }
$h = ($raw -join [Environment]::NewLine) | ConvertFrom-Json
if ($h.status -ne 'HOST_NOT_STARTED' -or $h.launchAllowed -ne $false) {
    throw 'Unexpected preparation status'
}
# Manual operator decision, separate from the inert plan.
if ((Read-Host 'Confirm authorized HOST ONLY start after K8CI ends: type HOST') -cne 'HOST') { throw 'Not approved' }
$busy = @(Get-Process | Where-Object ProcessName -Match 'AST_V1|Unreal|KingdomTwoCrowns|UnrealBuildTool|dotnet')
if ($busy.Count) { throw 'Shared slot busy; do not stop anything' }
$tcp = @(Get-NetTCPConnection -ErrorAction Stop | Where-Object LocalPort -eq 17830)
$udp = @(Get-NetUDPEndpoint -ErrorAction Stop | Where-Object LocalPort -eq 17830)
if ($tcp.Count -or $udp.Count) { throw 'Port occupied' }
$nonce = [Guid]::NewGuid().ToString('N')
$hostArgv = @($h.hostOnly.argvTemplate | ForEach-Object {
    if ($_ -ceq ('-PWGv3Nonce=' + $h.hostOnly.nonceUnresolved)) {
        '-PWGv3Nonce=' + $nonce
    } else { $_ }
})
if (@($hostArgv | Where-Object { $_ -ceq ('-PWGv3Nonce=' + $nonce) }).Count -ne 1) {
    throw 'Evidence nonce missing'
}
Push-Location $h.hostOnly.workingDirectory
try { & ($h.hostOnly.executable) @hostArgv } finally { Pop-Location }
```

This constructs only the host native argv. The new nonce is a local evidence correlation token, not a grant. Do not pass client credentials, turn launchAllowed into true, change ACL, or bypass a denial. No claim that this exact full host command has run yet. Recheck exclusive slot immediately before invocation. Keep host process running during the lifecycle acceptance if legitimately authorized.

In another local PowerShell window, inspect the new host UE.log (the handoff prints hostLog). Require actual PWGv3_GATE_OPEN, PWGv3_WORLD_READY and GP050_DEV_SCOPE markers, live process and expected loopback endpoint. Keep the actual scope and any credential-related logs local; send only whether the markers, correct package, isolation and endpoint were confirmed. If scope is absent or native gate denies, stop; do not invent session/profile data.

## Supported authorization ingress — not a grant issuer

At exact CP227:
- J3DeveloperGrantsUE.h: FDeveloperGrantRegistry::Open checks actual authoritative isolated listen-server context and local Developer admission.
- LoadLocalGrants reads only the server's actual ProjectSavedDir/GP050/DeveloperGrants.json; the source explicitly permits operator-owned atomic replacement, preserving earlier immutable rows.
- J3DeveloperGrantFileWin32.h opens existing ordinary non-reparse disk file READ ONLY; missing, malformed or inaccessible input fails closed.
- J3DeveloperGrants32.h is the native schema/ledger validator; J3DeveloperInitialLoginUE.h binds actual scope from host; J3Live path checks true lifecycle. Client URL cannot manufacture the grant or life state.

**No repository-supported issuance command/menu was located.** Native code consumes and validates an operator-owned local registry; it does not issue it. CP230/CP234 do not implement an issuer. The exact registry destination in this fresh run is:
D:/PWG/Saved/ChatGPT/PWGv3/GP-050/CP227-GameStage/Windows/AST_V1_18/Saved/ChatGPT/PWGv3/GP-010/CP230-OP-CP234-20261215/GP-010-B/roles/host/1/Saved/GP050/DeveloperGrants.json

Only the authorized operator may establish this new registry using the actual live scope and approved local grant-issuance procedure, preserving the existing native validation contract. Native source and prior operator decision document the file ingress; do not infer the existence of an external issuer CLI. No grant values, IDs, secrets, identity records, or concrete grant document included here. If no approved local issuance procedure exists, the missing deliverable is the operator-owned issuer, not a gameplay fix. Do not treat this handoff as its implementation.

Operator checkpoints remain:
1. Actual isolated host scope and real initial authorization if necessary.
2. Actual changed host head and free slot, real JoinNew from never-admitted principal.
3. Actual normal retirement, fresh ReconnectExisting for same principal, then durable successor mutation.

No protected acceptance before operator confirms actual authorized host and admission. No new game process started, grant read/issue or prior-run reuse. No CP234 acceptance claim; I2 unchanged.
