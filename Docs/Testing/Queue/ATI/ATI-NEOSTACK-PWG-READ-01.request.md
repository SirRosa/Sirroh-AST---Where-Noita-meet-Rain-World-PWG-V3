# ATI-NEOSTACK-PWG-READ-01 — isolated real PWG asset smoke

ID: ATI-NEOSTACK-PWG-READ-01
STAGE / CONDUCTOR / OWNER: ATI / user direct mandate / NEOSTACK-ANALYST
STATE: READY_FOR_RUNTIME (read-only; slot coordination pending)
PRIORITY: normal; do not interrupt GP-030 or Astra.
DECISION: direct user mandate 2026-12-06 to correct ATI configuration and coordinate UE availability; no gameplay code changes. Current AGENTS.md / TESTER.md apply. Report [NEOSTACK.md at 6f076658](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/blob/6f076658ddadcca1d82589dc12786a5dd5d13c19/Docs/Tools/NEOSTACK.md).
SOURCE: ATI work/ati-neostack-analyst dd413d6c734ebbc4b4632dae0451e7056e321a9f, exact launcher blob 9814239c76b4ace49b8fb1825d7bfee91886f891, local SHA256 9f6976f21edb0b3a91982f665dff46a7c8a22a02e6d942abcd7a059e7dc8c1ed.
DELTA / DEPENDENCIES: corrected D:/PWG path, selected-source hashes, bounded inspect; engine UE5.8.1 BuildId55116800, NeoStack 4.0.17. Fixture asset pair (verify current source hashes):
- Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake.uasset 2c7f81f77de8f15b2f42d8035ff1e2601c37e9f8c8e25e5742ea73d5ee6bf30c
- Blueprints/Cameras/CameraShake_Basic.uasset ef547e5a4006983c1c7027623846021c9a9bc6ffee16f3c3a96fa4217b5d3844
Raw string inspection suggests EngineCameras dependency and Received_Notify graph; not proof of complete dependency set. Check sidecars and engine plugin availability in isolated project. If missing dependencies prevent valid load, report BLOCKED, do not disable dependencies or modify production.
CI: offline local 32/32 exit0, D:/0 Sirro/Reports/NeoStack/ATI-configuration-offline.json; mock calls are not runtime evidence.
SCENARIOS: after fresh census and actual handoff/slot coordination, use unique owner/workspace, e.g. TESTER04 / ati-pwg-read01. No build, PIE, gameplay or write. Prepare explicitly listed two assets, then inspect asset-info, dependencies (and referencers if practical), and read Received_Notify. Each operation starts its own isolated editor; stop after a genuine failure requiring dependency work, no blind retries. Example:
~~~powershell
$f='D:\0 Sirro\ATI-H1-20261201\Deployment\ati_neostack.py'
python -u $f prepare --owner TESTER04 --workspace ati-pwg-read01 --source pwg --asset 'Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake.uasset' --asset 'Blueprints/Cameras/CameraShake_Basic.uasset'
python -u $f inspect --owner TESTER04 --workspace ati-pwg-read01 --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --kind asset-info --max-output 1024
python -u $f inspect --owner TESTER04 --workspace ati-pwg-read01 --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --kind dependencies --max-output 1024
python -u $f inspect --owner TESTER04 --workspace ati-pwg-read01 --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --kind referencers --max-output 1024
python -u $f read --owner TESTER04 --workspace ati-pwg-read01 --target /Game/Blueprints/AnimNotifies/BP_AnimNotify_SimpleCameraShake --graph Received_Notify --max-output 1024
~~~
EVIDENCE: per-operation exit0, real asset identity and graph names/nodes, dependency result in selected Registry scope, run.json, source and workspace hashes, no own UE/listener remaining, no profile/control changes. Report each scenario separately PASS/FAIL/BLOCKED/NOT_RUN; no assertion of whole PWG compatibility.
ISOLATION: original D:/PWG read-only, own content-only workspace, no production changes; no bypass of source/lock/entitlement/network safeguards; do not use write or test protected saves. Do not copy entire PWG. Do not use any existing session. No Astra activation.
RESOURCE_AUTH: tester DEFAULT_GRANTED within user mandate; require actual exclusive UE/BUILD coordination and sufficient local scope, do not treat this request as a lock. Last known Tester04 release b58e7d97857ce4f1625f76cc01d55b3085a2497f; fresh check required.
REPORT: exact launcher commit above; full runtime write remains BLOCKED_NO_NATIVE_ORACLE, separate target-specific work, not part of this read-only smoke.
