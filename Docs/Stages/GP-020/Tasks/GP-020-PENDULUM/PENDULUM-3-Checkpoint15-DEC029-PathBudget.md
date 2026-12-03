# GP-020-PENDULUM-3 — CP15 / DEC-029 short physical path budget

**B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT.** Document-only preparation, not a new admission. No local file writes, UE/UAT/UBT/UHT launches, builds, runtime, changes to code or system, queue mutation or dispatch. User allowed read-only evidence review; two isolated read-only PowerShell measurements (PID11924 and PID15168, both exited0) examined only retained evidence and installed source rules. No persistent helper or staged directory was created. DEC-029 requires proof of the complete action-path upper bound ≤239, not just likely remediation. This document contains the measured inventory and remaining precise gap. **Do not queue on this evidence alone.**

## 1. Immutable identity and terminal disposition
- Current main 2efebd5ca54c21b15e54d1a95ecfbd859303760f DEC-029 blob ef927d7257d0f6044808b5bf27b7040446edc122; previous owner CP14 25005484705f6f644091d043c479098a0016866f. Source 01368b62dfa4fbdba8dadbfa48b69093ead2efd0/tree16a23e708b4788ab9e94e97c15430e6fddbb7160; manifest CP13 878b9d0bacb90c6b006eda0a55d404af77dc4776 blob ebe4eb3c02bb119aaf7eb2bb93b7565831070e14. Re-read complete immutable/current trees and RIG-3 expected: 11/11 source blobs/sizes and independent RIG pins agree; receiver cdd988d510d0453973099d2ca4314db3f8d3dab3, exact old CPP after45c26148921c61bd8812ca46be9d78736dc2ec38, manifest unchanged. RIG CP12 e08aca1629a65bff3987784a9562f488020c66b8 expected f66263238fe666a40fcb3878f1beed2e27cbb5f4 build=null/runtimeReady=false. No code change or CI rerun.
- First immutable request ccccc2bd14239a5e47ada289bee6c63291c18894 blob e85e1dd9d13bab107e4212a69644cb965342b50a; terminal 882b25da1639f4ffad1b7237db56f244d8f25798 blob e8891c67bd61b929c0c6f521fdb6695fd4102c26; release fdb8d16f424be6dee5c3524cc7e892a51bb7e728 Active blob82e89de29374c2a56a6211053b69dc14e2812f29. B0 historical read-only inventory PASS, omitted path budget; B1 FAIL_UBT_PATH_LENGTH, actual UHT 4 generated files PASS_SCOPED, UAT/UBT exit6, no C++ compile/link, no DLL or complete raw/normalized inventory. B2 independent restore PASS; original before/after d9c00cb755983f0e24228da89c12bf82d12ae69c9db5cf30cb146b776e667e1f, restore receipt98284e70883c5de22c4e57e68dce9f4767fcfb9dbdc77ff8d970d8f38ca925dc. Original failed partial package remains immutable (inventory869856c3d13a772ed85867f1b008eb9ed0e38cc88757bcdaa22f449391b5226f); no reuse. Source cause not established; old failure remains real. Prior accepted B035/B038/CB07 retained, no R04/B039/DEC028 repeat.
- Proposed unique future ID GP-020-PENDULUM-RIG-M0FIXTURE-BUILD-01368b62dfa4-R04 (not CLOCKM0 R04). Complete queue tree at fdb8d16f: 43 requests, zero pending, old R03 request/result present, proposed ID absent. Recheck at future separate admission. No queue registration or grant, no slot or claim of current host availability.

## 2. Concrete physical configuration and exact command
All strings below are proposed absolute ordinary Windows paths, not created, reserved, mapped or canonicalized on host yet. Fresh B0 must prove parent resolves physically to itself, no reparse point/alias/UNC/SUBST/long-path prefix, new root and each destination absent, no overlap with protected directories. Same project/engine, same flags and compiler/SDK; no global env, registry/policy/engine relocation or path check alteration.

| Root/field | Full proposed value | UTF-16 length |
|---|---|---:|
| old transaction | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\20261203-TESTER03-RIGR03-BuildOnly-01368b62` | 107 |
| new T | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2` | 73 |
| source | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\source` | 80 |
| package | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package` | 81 |
| package/HostProject | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package\HostProject` | 93 |
| package/HostProject/Plugins/GP020Measurement | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package\HostProject\Plugins\GP020Measurement` | 118 |
| UATLogs | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\UATLogs` | 81 |
| NormalizedPackage | `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\NormalizedPackage` | 91 |
| unchanged engine | `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine` | 33 |

Exact command preserved from old build-args.json, path substitution only; for review, **do not execute**:
```text
"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\source\GP020Measurement.uplugin" -Package="D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package" -TargetPlatforms=Win64
uebp_LogFolder=D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\UATLogs
uebp_FinalLogFolder=D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\UATLogs
```
Only per-process log-folder overrides identical to previous request. Installed UAT BuildPlugin creates HostProject and inert Config/FilterPlugin.ini from exact pristine source; host target UnrealEditor Win64 Development, observed child options -noubtmakefiles -nohotreload, unchanged manifest/log arguments with root replacement. No -NoBuild, alternate flags, alias or old HostProject/cache. Retain all protected baseline and old evidence; new build only after separately accepted plan and exact request.

## 3. Historical action-path evidence
Read actual build.log all33 lines from old T (SHA c138e4679652e50f6c965f5032e8cbe0ef9b7d63f37b09cafb71af0c012ed9c0 recorded/rehashed DEC-029), and actual old BuildManifest XML with 5 declared products; actual retained 4 UHT generated files and UHT manifest. Old failure lines remapped mechanically (excluding quotes/CRLF; JS String.length = UTF-16 code units for these ASCII paths):
| Old exact suffix under T | old measured | new measured |
|---|---:|---:|
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.dep.json` | 260 | 226 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.dep.json` | 260 | 226 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.rsp` | 261 | 227 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib.rsp` | 261 | 227 |

Installed `Actions/ActionGraph.cs` lines289–377 (SHA256 6d59cba99a87d17b33485a1a183525cb0c14f20550c068cff2f9339fadf57ff7): actual predicate **>=260**, checks all prerequisite and produced FileItems, except items containing Intermediate/H in specific positions. It accumulates and reports *all* failing paths. Installed `Modes/BuildMode.cs` lines437–481 SHA256 ce590c3cafd3a2e039f966ec0a75b372ba98d5e699a6bda64a896be8c7531a96 calls guard on Targets.Select(T=>T.Makefile).SelectMany(x=>x.Actions), before linked action scheduling. Consequence for identical old action families with prefix T and not excluded: old max261, reduction34, resulting max227; all other such paths ≤259→225. **Not sufficient for unchanged external paths** (historical guard only bounds them ≤259, not ≤239) or excluded Intermediate/H, and not a proof of future graph equivalence. Does not cover every compiler/runtime temp/log path. No extrapolation to all paths.

Installed actual source rules also read:
- UAT `Scripts/BuildPluginCommand.Automation.cs` SHA256 c82c0e459a673957a8b72a0b14befe88a51e60296d945ec1a6128988a8b44e54 lines106–125,171–198,287–319,369–408,419–478: source FilterPlugin, HostProject, per-target manifest, package by relative filtered path. Actual prior same-version B035, B038, CB07 build.log show 9 actions (resource, shared PCH UnrealEd, 4 TU/unity, lib, dll, WriteMetadata), actual link and successful final filter. Prior package inventories read: B035 16, B038 19, CB07 19 members. Shapes only, not new outputs. CB07 raw and separate normalized package paths identical; no old binary/hash reused.
- `VCToolChain.cs` SHA256 be10db81a180009f3aefe1e7b7885e2220ff4b396ad9a1c208779f151ba0af3d lines2257–2555: PCH extensions .pch/.ifc/.pchast, .obj and response, .pdb, .dep.json/.d/.txt, .sarif/.sa.sarif, .timing, conditionals .i/.asm/.alt.obj/.md.json/.exi/.toml; target timing output lines2626–2700. `VCCompileAction.cs` SHA256 d18ba1b42b5681f0d3219edb17152e316c5e97c771cfeb3343e4c393e2a5a96a lines229–335,440–506,618–619: source/force includes/PCH, additional prereqs/products, Engine/Source as working directory, compact serialization, response path checks. Conditional variants below are deliberately conservatively enumerated; no claim that all will be emitted or that the set is closed.
- `TargetMakefile.cs` SHA256 4c79d251d26960b9612e4be0326eed8eea33429ce56219f7320b0db47d4c4487 lines519–556 and616–652: serializes Actions, OutputItems, external/internal dependencies, compact file/directory refs, per-type serializers. Actual retained Makefile.bin 11660969B SHA256 d302bbc4e985826db5e7f8d991df24a1c0da500657777c5e3200ada543123ef0. It is the relevant preserved full graph candidate, **not decoded to complete action lists in this turn**. No execution or reuse of Makefile.bin.

## 4. Measured evidence beyond four paths
All retained inventories re-read by exact path. Partial JSON SHA from terminal; current raw listed members 83 files / 35 dirs, source inventory 12 files including inert FilterPlugin, log inventory 4 files. Full preserved UHT manifest (5,207,176 bytes, b6a6196a37793d4a0ff292cd94b1a6299eab6520bd42cf90c1f6df3cf3763baf) and TargetMetadata.json (1,353,297 bytes, 00a9512550a09ee614fc317c2ce955352bf914e0cbd69b184607f93bf4970230) parsed in memory by read-only PID11924 exit0, recursively enumerate absolute string values, case-insensitive unique, slash normalization, replace only exact old-root prefix. This is a complete enumeration of absolute **string values** in those two JSON files, not a complete action graph; dynamic suffixes and relative/bare references require separate proof.
| Evidence family | Unique absolute strings | new local count | max local | max external | >239 |
|---|---:|---:|---:|---:|---:|
| UHT manifest | 23600 | 8 | 202 | 200 | 0 |
| TargetMetadata | 9741 | 7 | 167 | 170 | 0 |
UHT maximum local: `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.gen`. Max external UHT base `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Plugins\Experimental\GeometryCacheLevelSequenceBaker\Intermediate\Build\Win64\UnrealEditor\Inc\GeometryCacheLevelSequenceBaker\UHT\GeometryCacheLevelSequenceBaker.gen`. Metadata maximum external: ConcertReplicationScriptingEditor.dll as listed below. Actual generated four filenames in retained inventory separately measured.

Read-only PID15168 exit0 inspected all 17 retained response files from the actual partial inventory with per-file SHA256 comparison, parsing quoted absolute values and recognized relative path prefixes resolved lexically against Engine/Source; includes all 5 shared PCH module families/RTTI variants, explicit compiler outputs, dependency JSON and SARIF, lib/link/resource arguments. Maximum extracted/remapped absolute RSP value 226 (Module.GP020Measurement.cpp.dep.json or GP020MeasurementLibrary.cpp.dep.json), recognized relative candidate max138 (GameplayDebugger .lib), external absolute max66 (Windows SDK include/shared); no extracted candidate >239. Output of the measurement tool was clipped at its beginning, so no claimed complete count of parsed token values or unparsed relative/bare names. Explicit bare library names require independent resolution, nested headers and unquoted/implicit command paths not exhausted. RSP subset is supporting evidence, not all action paths.

## 5. Exhaustive *observed* and candidate-family path matrix (not proven all-family closure)
Prefix T exactly as section2, add one backslash before each listed relative path. Every row length calculated independently from expanded string. Includes actual failed inventory (files and directories), 11 pinned source destinations, generated UHT files, anticipated raw/normalized packages, UBT/PCH/resource/link/metadata and conditional variants, all proposed evidence paths. Rows marked conditional are **enumeration candidates, not confirmed emissions**, and not a claimed conservative complete upper bound. New root remains hypothetical; no staging.
| Family | Longest enumerated relative path | UTF-16 length |
|---|---|---:|
| link/resource/metadata | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.response` | 232 |
| compile action | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.md.json.rsp` | 229 |
| UBT intermediate | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.rsp` | 227 |
| HostProject output | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 223 |
| UHT | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.generated.h` | 217 |
| PCH and shared defs | `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.dep.json` | 203 |
| UHT generated base | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.gen` | 202 |
| normalized final package | `NormalizedPackage\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 196 |
| HostProject directory | `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement` | 189 |
| raw final package | `package\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 186 |
| HostProject source | `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 181 |
| target metadata/cache | `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditorTimingManifest.csv` | 178 |
| binary/receipt candidates | `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.dll` | 167 |
| source | `source\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 143 |
| UAT/UBT logs | `UATLogs\UBA-UnrealEditor-Win64-Development.json` | 121 |
| source directory | `source\Source\GP020Measurement\Private` | 112 |
| evidence | `path-budget-independent-review.json` | 109 |
| root | `package\HostProject` | 93 |

**Longest enumerated candidate** (includes intentionally speculative conservative variants, not observed actual graph): `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.response` = 232; enumerated margin 27 against259. Longest confirmed remapped failed action path = 227, margin32. **Lmax of complete build remains UNKNOWN**, not equal to these maxima. 0 enumerated local candidate rows exceed239. The 239/20 gate is not met without completeness, even if measured subset is below threshold.

### Unchanged external tools and explicit retained references
| Full path | length |
|---|---:|
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat` | 61 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll` | 85 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe` | 84 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe` | 65 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\ThirdParty\Intel\ISPC\bin\Windows\ispc.exe` | 83 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\Windows\Resources\Default.rc2` | 69 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\Windows\Resources\Default.ico` | 69 |
| `D:\Sirro\Programy\VS\MSBuild\Current\Bin\MSBuild.exe` | 52 |
| `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe` | 69 |
| `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\link.exe` | 71 |
| `C:\Program Files (x86)\Windows Kits\10\bin\10.0.22621.0\x64\rc.exe` | 66 |
| `C:\Users\piski\AppData\Local\UnrealBuildTool\Trace.uba` | 54 |
| `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\INCLUDE` | 54 |
| `C:\Program Files (x86)\Windows Kits\10\include\10.0.22621.0\shared` | 66 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Intermediate\Build\Win64\x64\UnrealEditor\Development\GameplayDebugger\UnrealEditor-GameplayDebugger.lib` | 138 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Plugins\Experimental\GeometryCacheLevelSequenceBaker\Intermediate\Build\Win64\UnrealEditor\Inc\GeometryCacheLevelSequenceBaker\UHT\GeometryCacheLevelSequenceBaker.gen` | 200 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Plugins\Developer\Concert\ConcertScripting\ConcertReplicationScripting\Binaries\Win64\UnrealEditor-ConcertReplicationScriptingEditor.dll` | 170 |
The actual old log also reports shared LocalAppData UBT Trace.uba. Do not silently call it isolated; independently verify its current presence/ownership and preserve/compare it or report BLOCKED if safe handling without changes outside scope cannot be proven. No new global temp/config override. Exact installed cl/link/rc paths from retained B0 source and actual prior logs; compiler include/lib root references are not complete transitive prerequisites. Actual working/temp/cache/trace/log paths and runtime-generated names outside T still need measured bound.

### Exact enumerated local rows (448 distinct, case-insensitive)
| T-relative path | UTF-16 full | Family / evidence |
|---|---:|---|
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.response` | 232 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib.response` | 232 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.md.json.rsp` | 229 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.md.json.rsp` | 229 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.md.json.rsp` | 228 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.md.json.rsp` | 227 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.rsp` | 227 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib.rsp` | 227 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.sup.exp` | 227 | link/resource/metadata; prior link log / candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.sup.lib` | 227 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.dep.json` | 226 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.sa.sarif` | 226 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.dep.json` | 226 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.sa.sarif` | 226 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.alt.obj` | 225 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.md.json` | 225 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.obj.rsp` | 225 | UBT intermediate; compile action; retained partial; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.dep.json` | 225 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.sa.sarif` | 225 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.alt.obj` | 225 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.md.json` | 225 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.obj.rsp` | 225 | UBT intermediate; compile action; retained partial; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.timing` | 224 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.alt.obj` | 224 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.md.json` | 224 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.obj.rsp` | 224 | UBT intermediate; compile action; retained partial; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.dep.json` | 224 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.sa.sarif` | 224 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.timing` | 224 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.i.rsp` | 223 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.sarif` | 223 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.timing` | 223 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.alt.obj` | 223 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.md.json` | 223 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.obj.rsp` | 223 | UBT intermediate; compile action; retained partial; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.i.rsp` | 223 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.sarif` | 223 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll` | 223 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.exp` | 223 | link/resource/metadata; prior link log / candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.ilk` | 223 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 223 | HostProject output; link/resource/metadata; CB07 shape; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.pdb` | 223 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.json` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.toml` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.i.rsp` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.sarif` | 222 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.timing` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.json` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.toml` | 222 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.asm` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.exi` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.obj` | 221 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.pdb` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.txt` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.json` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.toml` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.i.rsp` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.sarif` | 221 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.asm` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.exi` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.obj` | 221 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.pdb` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.txt` | 221 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Definitions.GP020Measurement.h` | 220 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.asm` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.exi` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.obj` | 220 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.pdb` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.txt` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.json` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.toml` | 220 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.d` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.i` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.asm` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.exi` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.obj` | 219 | compile action; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.pdb` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.txt` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.d` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.i` | 219 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.d` | 218 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.i` | 218 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.generated.h` | 217 | UHT; HostProject output; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020Measurement.Shared.rsp` | 217 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp` | 217 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.d` | 217 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.i` | 217 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp` | 217 | UBT intermediate; compile action; link/resource/metadata; retained partial; conditional VC variant; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp` | 216 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp` | 215 | compile action; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.gen.cpp` | 213 | UHT; HostProject output; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\PerModuleInline.gen.cpp` | 213 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.init.gen.cpp` | 211 | UHT; HostProject output; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Default.rc2.res.rsp` | 209 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\LiveCodingInfo.json` | 209 | UBT intermediate; link/resource/metadata; retained partial; retained or conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementClasses.h` | 207 | UHT; HostProject output; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Default.rc2.res` | 205 | link/resource/metadata; retained or conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.dep.json` | 203 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.sa.sarif` | 203 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedDefinitions.CoreUObject.RTTI.Cpp20.h` | 202 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.obj.rsp` | 202 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.gen` | 202 | UHT generated base; actual UHT manifest path |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.pchast` | 201 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.timing` | 201 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.i.rsp` | 200 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.sarif` | 200 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.json` | 199 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.dep.json` | 198 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.sa.sarif` | 198 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.ifc` | 198 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.obj` | 198 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.pch` | 198 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.pdb` | 198 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.txt` | 198 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedDefinitions.CoreUObject.Cpp20.h` | 197 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.obj.rsp` | 197 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.dep.json` | 197 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.sa.sarif` | 197 | PCH and shared defs; RSP/VC rule candidate |
| `NormalizedPackage\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 196 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.pchast` | 196 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.timing` | 196 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.cpp` | 196 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.d` | 196 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.i` | 196 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedDefinitions.UnrealEd.RTTI.Cpp20.h` | 196 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.obj.rsp` | 196 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.i.rsp` | 195 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.sarif` | 195 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.pchast` | 195 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.timing` | 195 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.json` | 194 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h` | 194 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.i.rsp` | 194 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.sarif` | 194 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.ifc` | 193 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.obj` | 193 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.pch` | 193 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.pdb` | 193 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.txt` | 193 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.dep.json` | 193 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.sa.sarif` | 193 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.json` | 193 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedDefinitions.Engine.RTTI.Cpp20.h` | 192 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.obj.rsp` | 192 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.dep.json` | 192 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.sa.sarif` | 192 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.ifc` | 192 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.obj` | 192 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.pch` | 192 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.pdb` | 192 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.txt` | 192 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.cpp` | 191 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.d` | 191 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.i` | 191 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.pchast` | 191 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.timing` | 191 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.dep.json` | 191 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.sa.sarif` | 191 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedDefinitions.UnrealEd.Cpp20.h` | 191 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.obj.rsp` | 191 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `NormalizedPackage\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.generated.h` | 190 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.i.rsp` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.sarif` | 190 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedDefinitions.Slate.RTTI.Cpp20.h` | 190 | PCH and shared defs; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.obj.rsp` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.pchast` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.timing` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.cpp` | 190 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.d` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.i` | 190 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.dep.json` | 189 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.sa.sarif` | 189 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h` | 189 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.json` | 189 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.pchast` | 189 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.timing` | 189 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.i.rsp` | 189 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.sarif` | 189 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\BuildRules\GP020MeasurementModuleRulesManifest.json` | 189 | UBT intermediate; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement` | 189 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedDefinitions.Core.RTTI.Cpp20.h` | 188 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.obj.rsp` | 188 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.dep.json` | 188 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.sa.sarif` | 188 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.ifc` | 188 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.obj` | 188 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.pch` | 188 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.pdb` | 188 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.txt` | 188 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.i.rsp` | 188 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.sarif` | 188 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.json` | 188 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h` | 188 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.pchast` | 187 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.timing` | 187 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedDefinitions.Engine.Cpp20.h` | 187 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.obj.rsp` | 187 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.json` | 187 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.ifc` | 187 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.obj` | 187 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.pch` | 187 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.pdb` | 187 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.txt` | 187 | PCH and shared defs; conditional VC variant |
| `NormalizedPackage\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.gen.cpp` | 186 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.i.rsp` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.sarif` | 186 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.pchast` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.timing` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.cpp` | 186 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.d` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.i` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.dep.json` | 186 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.sa.sarif` | 186 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.ifc` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.obj` | 186 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.pch` | 186 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.pdb` | 186 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.txt` | 186 | PCH and shared defs; conditional VC variant |
| `package\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 186 | raw final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.json` | 185 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.i.rsp` | 185 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.sarif` | 185 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedDefinitions.Slate.Cpp20.h` | 185 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.obj.rsp` | 185 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.cpp` | 185 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.d` | 185 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.i` | 185 | PCH and shared defs; conditional VC variant |
| `NormalizedPackage\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.init.gen.cpp` | 184 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.dep.json` | 184 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.sa.sarif` | 184 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.ifc` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.obj` | 184 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.pch` | 184 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.pdb` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.txt` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.json` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h` | 184 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.pchast` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.timing` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.cpp` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.d` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h.i` | 184 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedDefinitions.Core.Cpp20.h` | 183 | UBT intermediate; PCH and shared defs; retained partial; retained/rule |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.obj.rsp` | 183 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.ifc` | 183 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.obj` | 183 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.pch` | 183 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.pdb` | 183 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.txt` | 183 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.i.rsp` | 183 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.sarif` | 183 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h` | 183 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.pchast` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.timing` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.cpp` | 182 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.d` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.i` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.json` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.RTTI.Cpp20.h` | 182 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.i.rsp` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.sarif` | 181 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.cpp` | 181 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.d` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.i` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.ifc` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.obj` | 181 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.pch` | 181 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.pdb` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.txt` | 181 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT` | 181 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 181 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `NormalizedPackage\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementClasses.h` | 180 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.json` | 180 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h` | 180 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\BuildRules\GP020MeasurementModuleRules.dll` | 180 | UBT intermediate; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\BuildRules\GP020MeasurementModuleRules.pdb` | 180 | UBT intermediate; retained partial |
| `package\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.generated.h` | 180 | raw final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.ifc` | 179 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.obj` | 179 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.pch` | 179 | PCH and shared defs; RSP/VC rule candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.pdb` | 179 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.txt` | 179 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h` | 179 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.cpp` | 179 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.d` | 179 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.i` | 179 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditorTimingManifest.csv` | 178 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditorTimingManifest.txt` | 178 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020MeasurementLibrary.cpp` | 178 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.cpp` | 177 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.d` | 177 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.i` | 177 | PCH and shared defs; conditional VC variant |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h` | 177 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement` | 177 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020MeasurementModule.cpp` | 177 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020NativeClockControl.h` | 176 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020NativeClockProbe.cpp` | 176 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.gen.cpp` | 176 | raw final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h` | 175 | UBT intermediate; PCH and shared defs; retained partial; conditional VC variant |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\CompletedStepLifecycle.h` | 175 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Public\GP020MeasurementLibrary.h` | 175 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.init.gen.cpp` | 174 | raw final package; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\CompletedStepCapture.h` | 173 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.headers.csv` | 172 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development` | 172 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\ForceContactSummary.h` | 172 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.scor.t0000` | 171 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.traces.zip` | 171 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.scor.incl` | 170 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.trace.csv` | 170 | target metadata/cache; observed or conditional candidate |
| `package\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementClasses.h` | 170 | raw final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.scor.gbl` | 169 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.modules` | 168 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.version` | 168 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\GP020Measurement.Build.cs` | 168 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\DependencyCache.bin` | 167 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\TargetMetadata.json` | 167 | UBT intermediate; target metadata/cache; retained partial; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.target` | 167 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.dll` | 167 | HostProject output; binary/receipt candidates; CB07 shape; observed or conditional |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.exp` | 167 | binary/receipt candidates; observed or conditional |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.lib` | 167 | binary/receipt candidates; observed or conditional |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.pdb` | 167 | HostProject output; binary/receipt candidates; CB07 shape; observed or conditional |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\ActionHistory.bin` | 165 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\FileHashCache.bin` | 165 | UBT intermediate; target metadata/cache; retained partial; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.json` | 165 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.scor` | 165 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEditor.cta` | 164 | target metadata/cache; observed or conditional candidate |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Makefile.bin` | 160 | UBT intermediate; target metadata/cache; retained partial; observed or conditional candidate |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc` | 160 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor` | 160 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\BuildRules\HostProjectModuleRulesManifest.json` | 159 | UBT intermediate; retained partial |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject` | 159 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.uhttimestamps` | 158 | UHT; retained partial; retained |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.uhtmanifest` | 156 | UHT; retained partial; retained |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.uhtsettings` | 156 | UHT; retained partial; retained |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd` | 156 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor` | 156 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 154 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine` | 154 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor.modules` | 154 | HostProject output; binary/receipt candidates; CB07 shape; observed or conditional |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate` | 153 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor.target` | 153 | binary/receipt candidates; observed or conditional |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.uhtpath` | 152 | UHT; retained partial; retained |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core` | 152 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\Private\GP020MeasurementLibrary.cpp` | 151 | normalized final package; CB07 shape |
| `NormalizedPackage\Source\GP020Measurement\Private\GP020MeasurementModule.cpp` | 150 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\BuildRules\HostProjectModuleRules.dll` | 150 | UBT intermediate; retained partial |
| `package\HostProject\Intermediate\Build\BuildRules\HostProjectModuleRules.pdb` | 150 | UBT intermediate; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private` | 150 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\Private\GP020NativeClockControl.h` | 149 | normalized final package; CB07 shape |
| `NormalizedPackage\Source\GP020Measurement\Private\GP020NativeClockProbe.cpp` | 149 | normalized final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.deps` | 149 | UHT; retained partial; retained |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Public` | 149 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\Private\CompletedStepLifecycle.h` | 148 | normalized final package; CB07 shape |
| `NormalizedPackage\Source\GP020Measurement\Public\GP020MeasurementLibrary.h` | 148 | normalized final package; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\BuildRules` | 148 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development` | 147 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64` | 147 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\Private\CompletedStepCapture.h` | 146 | normalized final package; CB07 shape |
| `NormalizedPackage\Source\GP020Measurement\Private\ForceContactSummary.h` | 145 | normalized final package; CB07 shape |
| `package\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 144 | raw final package; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\GP020Measurement.uplugin` | 143 | HostProject source; HostProject output; pinned 11; retained partial; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64` | 143 | HostProject directory; retained partial |
| `package\HostProject\Saved\Manifest-UnrealEditor-Win64-Development.xml` | 143 | UBT intermediate; retained partial |
| `source\Source\GP020Measurement\Private\GP020NativeForceContactProbe.h` | 143 | source; pinned 11; retained source inventory |
| `package\HostProject\Plugins\GP020Measurement\Config\FilterPlugin.ini` | 142 | HostProject source; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement` | 142 | HostProject directory; retained partial |
| `NormalizedPackage\Source\GP020Measurement\GP020Measurement.Build.cs` | 141 | normalized final package; CB07 shape |
| `package\Source\GP020Measurement\Private\GP020MeasurementLibrary.cpp` | 141 | raw final package; CB07 shape |
| `NormalizedPackage\Binaries\Win64\UnrealEditor-GP020Measurement.dll` | 140 | normalized final package; CB07 shape |
| `NormalizedPackage\Binaries\Win64\UnrealEditor-GP020Measurement.pdb` | 140 | normalized final package; CB07 shape |
| `package\Source\GP020Measurement\Private\GP020MeasurementModule.cpp` | 140 | raw final package; CB07 shape |
| `source\Source\GP020Measurement\Private\GP020MeasurementLibrary.cpp` | 140 | source; pinned 11; retained source inventory |
| `package\Source\GP020Measurement\Private\GP020NativeClockControl.h` | 139 | raw final package; CB07 shape |
| `package\Source\GP020Measurement\Private\GP020NativeClockProbe.cpp` | 139 | raw final package; CB07 shape |
| `source\Source\GP020Measurement\Private\GP020MeasurementModule.cpp` | 139 | source; pinned 11; retained source inventory |
| `package\HostProject\Saved\UnrealBuildTool\BuildConfiguration.xml` | 138 | UBT intermediate; retained partial |
| `package\Source\GP020Measurement\Private\CompletedStepLifecycle.h` | 138 | raw final package; CB07 shape |
| `package\Source\GP020Measurement\Public\GP020MeasurementLibrary.h` | 138 | raw final package; CB07 shape |
| `source\Source\GP020Measurement\Private\GP020NativeClockControl.h` | 138 | source; pinned 11; retained source inventory |
| `source\Source\GP020Measurement\Private\GP020NativeClockProbe.cpp` | 138 | source; pinned 11; retained source inventory |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build` | 137 | HostProject directory; retained partial |
| `source\Source\GP020Measurement\Private\CompletedStepLifecycle.h` | 137 | source; pinned 11; retained source inventory |
| `source\Source\GP020Measurement\Public\GP020MeasurementLibrary.h` | 137 | source; pinned 11; retained source inventory |
| `package\Source\GP020Measurement\Private\CompletedStepCapture.h` | 136 | raw final package; CB07 shape |
| `package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor` | 135 | HostProject directory; retained partial |
| `package\Source\GP020Measurement\Private\ForceContactSummary.h` | 135 | raw final package; CB07 shape |
| `source\Source\GP020Measurement\Private\CompletedStepCapture.h` | 135 | source; pinned 11; retained source inventory |
| `source\Source\GP020Measurement\Private\ForceContactSummary.h` | 134 | source; pinned 11; retained source inventory |
| `package\HostProject\Intermediate\Build\SourceFileCache.bin` | 132 | UBT intermediate; retained partial |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor` | 131 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\XmlConfigCache.bin` | 131 | UBT intermediate; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Intermediate` | 131 | HostProject directory; retained partial |
| `package\Source\GP020Measurement\GP020Measurement.Build.cs` | 131 | raw final package; CB07 shape |
| `package\Binaries\Win64\UnrealEditor-GP020Measurement.dll` | 130 | raw final package; CB07 shape |
| `package\Binaries\Win64\UnrealEditor-GP020Measurement.pdb` | 130 | raw final package; CB07 shape |
| `source\Source\GP020Measurement\GP020Measurement.Build.cs` | 130 | source; pinned 11; retained source inventory |
| `NormalizedPackage\Binaries\Win64\UnrealEditor.modules` | 127 | normalized final package; CB07 shape |
| `package\HostProject\Plugins\GP020Measurement\Config` | 125 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement\Source` | 125 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\BuildRules` | 123 | HostProject directory; retained partial |
| `package\HostProject\Intermediate\Build\Win64\x64` | 122 | HostProject directory; retained partial |
| `UATLogs\UBA-UnrealEditor-Win64-Development.json` | 121 | UAT/UBT logs; retained |
| `UATLogs\UBA-UnrealEditor-Win64-Development.txt` | 120 | UAT/UBT logs; retained |
| `package\HostProject\Intermediate\Build\Win64` | 118 | HostProject directory; retained partial |
| `package\HostProject\Plugins\GP020Measurement` | 118 | HostProject directory; retained partial |
| `package\Binaries\Win64\UnrealEditor.modules` | 117 | raw final package; CB07 shape |
| `NormalizedPackage\GP020Measurement.uplugin` | 116 | normalized final package; CB07 shape |
| `package\HostProject\Saved\UnrealBuildTool` | 115 | HostProject directory; retained partial |
| `package\HostProject\HostProject.uproject` | 114 | HostProject source; retained partial |
| `package\HostProject\Intermediate\Build` | 112 | HostProject directory; retained partial |
| `source\Source\GP020Measurement\Private` | 112 | source directory; retained |
| `source\Source\GP020Measurement\Public` | 111 | source directory; retained |
| `path-budget-independent-review.json` | 109 | evidence; old or proposed evidence filename |
| `package\GP020Measurement.uplugin` | 106 | raw final package; CB07 shape |
| `package\HostProject\Intermediate` | 106 | HostProject directory; retained partial |
| `source\GP020Measurement.uplugin` | 105 | source; pinned 11; retained source inventory |
| `normalized-package-sha256.json` | 104 | evidence; old or proposed evidence filename |
| `partial-package-inventory.json` | 104 | evidence; old or proposed evidence filename |
| `post-build-path-inventory.json` | 104 | evidence; old or proposed evidence filename |
| `source\Config\FilterPlugin.ini` | 104 | source; retained source inventory |
| `source\Source\GP020Measurement` | 104 | source directory; retained |
| `package\HostProject\Plugins` | 101 | HostProject directory; retained partial |
| `source-post-inventory.json` | 100 | evidence; old or proposed evidence filename |
| `package\HostProject\Saved` | 99 | HostProject directory; retained partial |
| `uat-log-inventory.json` | 96 | evidence; old or proposed evidence filename |
| `prelaunch-census.json` | 95 | evidence; old or proposed evidence filename |
| `artifact-review.json` | 94 | evidence; old or proposed evidence filename |
| `restore-receipt.json` | 94 | evidence; old or proposed evidence filename |
| `package-sha256.json` | 93 | evidence; old or proposed evidence filename |
| `package\HostProject` | 93 | HostProject directory; root; retained partial; proposed |
| `build-receipt.json` | 92 | evidence; old or proposed evidence filename |
| `process-start.json` | 92 | evidence; old or proposed evidence filename |
| `source-hashes.json` | 92 | evidence; old or proposed evidence filename |
| `NormalizedPackage` | 91 | root; proposed |
| `path-budget.json` | 90 | evidence; old or proposed evidence filename |
| `UATLogs\Log.json` | 90 | UAT/UBT logs; retained |
| `build-args.json` | 89 | evidence; old or proposed evidence filename |
| `UATLogs\Log.txt` | 89 | UAT/UBT logs; retained |
| `manifest.json` | 87 | evidence; old or proposed evidence filename |
| `source\Config` | 87 | source directory; retained |
| `source\Source` | 87 | source directory; retained |
| `before.json` | 85 | evidence; old or proposed evidence filename |
| `after.json` | 84 | evidence; old or proposed evidence filename |
| `build.log` | 83 | evidence; old or proposed evidence filename |
| `package` | 81 | root; proposed |
| `UATLogs` | 81 | root; proposed |
| `source` | 80 | root; proposed |

## 6. Concrete remaining gap and independent B0 procedure
**B0_PATH_BUDGET_BLOCKED**: the complete exact old and future graph's unchanged external prerequisites/products (including engine/toolchain/linker implicit libraries, Intermediate/H exception, command/delete/working paths), compact serialized actions, dynamic temporary/UBA/cache/trace paths and possible derived variants have not been exhausted. Actual installed guard proves ≤259 for unchanged nonexcluded paths, not ≤239; JSON and RSP projections are not proof for the set difference. The retained Makefile.bin is available and hash-verified but its versioned serialized action list/compact FileItem references were not decoded; an independent read-only parser/other existing complete evidence plus a proof of graph equivalence under only root substitution is required. No invocation of UAT/UBT/UHT, no new harness/source modifications or action generation in B0. If complete path family derivation including any unobserved products cannot be made from preserved evidence and installed path-generation rules, retain B0_BLOCKED rather than start to learn paths. Do not use partial package as input or rerun old ID.

Future independent B0 checklist, only after technical review/separate admission:
1. Recheck exact immutable source, 11 byte sizes/blobs, original manifest, DEC-029, prior terminal/release, RIG expected build=null and old result/request closed, new ID unused. Verify actual engine/toolchain/options and identities including Build.version CL56057345/BuildId55116800, UAT/UBT installed binaries/rules/config; no hidden flags/options, code/system changes or baseline drift.
2. Read-only canonicalize each existing parent and planned absolute leaf, inspect attributes/components for reparse points, alias, drive mapping, exact physical volume, case-sensitive/insensitive collision, absence of new root/source/package/NormalizedPackage/log/evidence paths; use only shorter actual physical directory if verified. No `\\?\`, SUBST, symlink, junction or engine/project move. Measure each root and exact future command/workdir/arguments (including full paths when relative tokens resolved), count UTF-16 units excluding quoting/CRLF, include actual filenames, extensions, generated subpaths, longest actual names. Prove prefix substitution changes no non-path configuration or derived action family.
3. Independently rehash old log, partial inventory, manifest, Makefile.bin, all RSPs, UHT/metadata and installed rules. Recover complete serialized Actions' PrerequisiteItems, ProducedItems, DeleteItems, CommandPath, WorkingDirectory and nested response paths; verify serializer version, type counts, complete graph/field consumption, zero unknown/unresolved references, no unsafe deserialization or invoking UBT. Independently enumerate UHT absolute/relative values, source/directory+leaf combinations, UAT package filter paths, all toolchain/SDK include/link resolved actual files and implicit/temp/generated variants from installed rules. Use prior complete B035/B038/CB07 shape only as crosscheck, not sufficient. Derive and document explicit upper bound for any family not in old graph and why invariant under new physical prefix; do not assume future UHT/build outputs identical without evidence. If actual configuration drift, re-review rather than substitute.
4. Calculate each full proposed path length, group maxima, worst path/category, total Lmax and `259 - Lmax`; require **Lmax ≤239 and margin≥20 and completeness=true**, independently repeat (e.g. .NET String.Length vs UTF-16LE byte length/2), reproduce old fail lengths 260,260,261,261 and remapped 226,226,227,227. Write exact evidence only in authorized future attempt directory after preflight, not now. Unknown/unbounded family, missing proof, longer than239, existing/conflicting or nonphysical paths => B0_PATH_BUDGET_BLOCKED, B1_NOT_RUN; no launch/stage/retry. If measured path too long outside T, shortening T is not a solution.
5. Existing DEC027 B0 fresh protected/Content9450/descriptor/original DLL full equality, historical archive/map/raw+normalized inventories, failed R03 entire evidence/partial package (new protected predecessor), actual absence of live diagnostic plugin/map/external roots, fresh exclusive UE/BUILD/HOST_MUTATION/HEAVY_IO census, no conflict/interruption. Original baseline C09bf7017698135c756debcf22ecaec7b0eaec26d, DLL b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690, descriptor aaa5be7814ab24de85e659666d05e33a02d45c48ff3a132ffade9c9703c1ef60, historical canonical1975be255c728b4c9f2970f57b84abe2300de97a2d9b19fd8f22b40236f41f14. No reservation, staging, current census or readiness claimed in this preparation.

## 7. Future B1/B2 conditional only; preservation
Only after explicit technical acceptance of complete B0 plan and new immutable request, one fresh exact isolated build from GitHub source bytes (no old source/generated files/HostProject/cache/package/DLL reused). Retain actual commands, UHT outputs, UBT/UAT actions, new DLL/hash/BuildId, full raw and separate verified normalized package inventory and all actual observed action paths, compare with predicted path family set/max. Any divergence/failure terminal; no automatic retry or patch. B2 independently verify full before/after and preservation of old failed R03 evidence, all R04/no-Start/B039/CB07/B038/B035 archives, live paths absence, original C descriptor/DLL/Content9450, actual terminal/census/release. Preserve unexpected changed additions rather than blind deletion; restore failure blocks acceptance. No runtime, visibility intervention or gameplay. RIG consumer build=null until actual accepted new DLL/result/restore; D10 sole common integrator, H03 unchanged. Prior R04 native interval/normal lifecycle PASS_SCOPED, overall PARTIAL shutdown FAIL, M0A NOT_RUN, M0R PASS, DRAGREF0/4, DEC028 invalid external proof/restore PASS, B039 visibility FAIL/pixels NOT_RUN maintained. GP020 NOT_ACCEPTED.

**Checkpoint disposition:** preparation complete within available read-only evidence, but missing full action-path closure is an actual B0 blocker. Submit to GP-025 for review of this concrete gap only; no queue, no action and no new test.
