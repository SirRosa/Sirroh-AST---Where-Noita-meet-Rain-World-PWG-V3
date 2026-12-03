# GP-020-PENDULUM-3 — CP17 / DEC-031 R03 non-graph set difference and configuration equivalence

**RSP_EXPLICIT_SYNTAX_AND_LEXICAL_PATHS_PASS_SCOPED / XML_CACHE_V2_RECORDS_PASS_SCOPED / GLOBAL_EQUIVALENCE_NOT_ESTABLISHED / B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT.** Bounded DEC031 follow-up. No re-reading/re-decoding Makefile.bin, no UBT/UAT/UHT/UE/build, no stored action execution, no binary loading, no host write, queue mutation, Tester request, H03/B041 evidence reused. Only read-only file and installed source inspection, isolated Python stdin analysis of retained R03 RSP/inventories, JS arithmetic and separate 374B configuration cache framing. AGENTS §27 current blob c65a41aa3b419624f4f62b2e6befd3e80a3adfde; Clementine not needed. Independent acceptance of complete global bound still required.

## 1. Identity and predecessor
DEC031 main31c229d5415c827148e290682dd9d6f1f0df3de8 blob5dcd8917d65061dd57b93cb44c259e5cb1ca1340. CP16 2bb813356b006e34aeb84d97f9681952fa76fc64 blob8fea7ef48504c8a599990d083ffb233fd3a981e8 accepted by independent documentary review as ARCHIVE_RECORD_CLOSURE_AND_OLD_GUARD_REPLAY_SCOPED. CP16 published 115 explicit path IDs are the only graph source here, no raw Makefile access. Archive SHA d302bbc4e985826db5e7f8d991df24a1c0da500657777c5e3200ada543123ef0 remains prior pin, not rehashed this turn. Historical actual R03 FAIL before C++/link, UHT4 scoped PASS, DLL absent, independent restore PASS (result882b25da1639f4ffad1b7237db56f244d8f25798 release fdb8d16f424be6dee5c3524cc7e892a51bb7e728). No acceptance uplift. Source01368b62dfa4fbdba8dadbfa48b69093ead2efd0 and manifest ebe4eb3c02bb119aaf7eb2bb93b7565831070e14 verified unchanged manifest read at CP16; 11/11 source pins accepted CP16/DEC031, no code/input change. RIG expected build=null/runtimeReady=false. No D10 result.

T (old root) = `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\20261203-TESTER03-RIGR03-BuildOnly-01368b62` (107 UTF-16); N (proposed physical root) = `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2` (73); E (unchanged engine) = `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine`. T/E shorthand only in documentation; expand before measuring, component-boundary replacement only (34 fewer UTF-16 units), not host aliases. N uncreated/hypothetical, no fresh host admission/canonical path claim. External paths unchanged. CP15 conditional232 and CP16 graph227 remain scoped, not global Lmax.

## 2. Source and retained evidence pins
Source paths under Engine/Source/Programs. Added sources read as text and SHA256 rehashed. CP15/CP16 rule pins retained.

| File | SHA256 | Rule |
|---|---|---|
| UnrealBuildTool/UnrealBuildTool.cs | bcecef684328beb5df5c20a719a98df5ed349c3cd420696cf816a8786ea2be72 | 154–158 UBT_EXTRA_ARGS; 207–232 Trace.uba/BackupLogFile; 399–435 TMP/TEMP |
| UnrealBuildTool/Configuration/Xml/XmlConfig.cs | 8327a6fc80fbe88abcc571cad3d404b19451917584211ac217485e1ff5ba5e8c | 101–208 project/global cache/config; 833–895 environment XML |
| UnrealBuildTool/Configuration/Xml/XmlConfigData.cs | 4e9818b4ed44a53c9eac57ce68b59aa393bb579054ad20f7eab30ade5955ecd6 | v2,146–217 and254–279 source filenames + merged setting values, not hashes |
| Shared/EpicGames.Core/BinaryReaderExtensions.cs | 7c471578ec3d73c17e743f32a9d74078c43bf2e1b0869936031ce196b7798fd4 | 53–68 count-prefixed BinaryReader array |
| UnrealBuildTool/Executors/UnrealBuildAccelerator/UBAExecutor.cs | cfc02e8da06174ba9ce67922b2d52493e704d67b2d47a9501a7bbae8b2c9a3eb | 257–286 RootDir/UBA_ROOT/BOX_ROOT/coordinator/default; 306–370 UbaHost.toml/native storage/session |
| UnrealBuildTool/Executors/UnrealBuildAccelerator/UnrealBuildAcceleratorConfig.cs | f8791d5120783c3d2c84078ad7ca7861eaa1584c1238a5900d481ebe2e31566e | 177–178 -UBARootDir, default null; 325–328 SharedMemoryTempFile |
| UnrealBuildTool/Platform/Windows/VCToolChain.cs (CP15 pin, reread 3335–3574) | be10db81a180009f3aefe1e7b7885e2220ff4b396ad9a1c208779f151ba0af3d | exact /LIBPATH, bare SystemLibraries not FileItem, implicit #pragma libs, output/response/NOEXP rules |
| UnrealBuildTool/Platform/Windows/VCCompileAction.cs (CP16 pin) | d18ba1b42b5681f0d3219edb17152e316c5e97c771cfeb3343e4c393e2a5a96a | explicit compiler and include/response arguments, WD Engine/Source |
| UnrealBuildTool/System/UHTExecution.cs (CP16 pin) | 872325fbab18e0d7ff347569162b69c5fd91571f12481f13b2018e4c2881b48b | module-generated directory, filename base and UHT invocation |
| AutomationTool/Scripts/BuildPluginCommand.Automation.cs (CP15 pin) | c82c0e459a673957a8b72a0b14befe88a51e60296d945ec1a6128988a8b44e54 | 106–125,171–198,287–319,369–478 HostProject/copy/filter/package |
| Shared/EpicGames.Core/FileReference.cs (CP16 pin, reread 901–946) | f6d7884445f84ebdb51503a217d6db1122bf65ab3ce49daa1db5173d8cf92404 | BinaryWriter string / BinaryReader string for XmlConfigData |

- partial-package-inventory.json **869856c3d13a772ed85867f1b008eb9ed0e38cc88757bcdaa22f449391b5226f** (83 files/35 dirs, verified raw hash in both read-only RSP inspections); exact17 RSPs all matched embedded SHA256. Old before.json **d9c00cb755983f0e24228da89c12bf82d12ae69c9db5cf30cb146b776e667e1f** (verified raw hash PID14176), after same pin. Before top keys baseline,additional_archives,toolchain,engine,census_before,census_after; recursive key scan no BuildConfiguration.xml, Trace.uba, UnrealBuildTool.Env.BuildConfiguration.xml, cl.exe/link.exe/rc.exe hash keys. One baseline project Intermediate/Build/XmlConfigCache.bin key is not historical isolated R03 HostProject/global config cache. Toolchain array lists seven paths, not historical bytes. Protected equality scope preserved, not arbitrary external files.
- build-args.json 271c1e4ccdb77b812e129e993a94e3aec8aeef9cba119302f278aa19a0c03a15 per CP16 rehash; reread exact arguments: RunUAT.bat BuildPlugin -Plugin=T/source/GP020Measurement.uplugin -Package=T/package -TargetPlatforms=Win64; only two explicit per-process env overrides uebp_LogFolder and uebp_FinalLogFolder=T/UATLogs. RSP relative resolution anchored by CP16 action WD ID14 = E/Source (resource/link and VC); no change.
- UATLogs/UBA-UnrealEditor-Win64-Development.txt **711fce9f5dced337ad30538999ca14256d4d436be14937ab86e5e942d25723c6** (205616B,2866 lines) and UATLogs/Log.txt **fc8678773d15583536d2a6c6061f3b99db4c3cb850212bb3ad9b631453bacc85** (23585B,189 lines) rehashed, targeted initial/terminal lines. Old HostProject -noubtmakefiles -nohotreload, selected SDK10.0.22621.0, installed 10.0.26100.0 also found; no C++ action executed. Actual trace path logged and shared config paths read. UAT/UBT source/SDK identity beyond version/path not established.
- Retained R03 isolated project XmlConfigCache.bin **2c9699260ffe88b508c888d4a4a050e0cd53508a7d4936df3c7930a76bd8229d** 374B and generated project BuildConfiguration.xml **1e7cd8512dedf37d7b103c5592f5600433e7fe97da23434e69990f8a3370508a** 132B rehashed. Separate config cache, not Makefile.
- UHT/metadata evidence inherited CP15/DEC030/CP16: UHT manifest b6a6196a37793d4a0ff292cd94b1a6299eab6520bd42cf90c1f6df3cf3763baf, TargetMetadata.json 00a9512550a09ee614fc317c2ce955352bf914e0cbd69b184607f93bf4970230; 23,600 and 9,741 absolute string values respectively, measured maxima202/170 (local metadata167), not complete derived path sets. No broad repeat of those measurements.

## 3. RSP set-difference certificate (explicit syntax, not implicit compiler resolution)
Read-only PID14176 exit0: verify 17 raw file hashes and exact line classifier; before.json schema/key scan. Read-only PID7756 exit0: verify same17 hashes, parse all2513 lines once per file, resolve explicit quoted absolute and relative path values lexically against E/Source; use exact prefix boundary (no aliases/execution). RSP /Yc 9 header markers resolved to candidate sibling of hashed generated .cpp; each candidate header present in inventory, each actual generated .cpp hashed and contains corresponding #include. Four @ nested references resolve to the same exact pinned GP020Measurement.Shared.rsp (all17 files parsed, no other @). Recognize explicit options by quoted value, including /FI not /FIXED:No, /external:I not /external:W0. Escaped resource icon macro maps to ../Build/Windows/Resources/Default.ico (known graph input). /NAME, /DELAYLOAD, /NODEFAULTLIB, /PDBALTPATH metadata/exclusions classified separately; no inference these prove link/runtime search semantics. /D with no visible path and ordinary switches classified syntactically, not a proof of all macro-derived names. Failed shell quoting PID7212 and first classification prefix collision PID680 exit1 corrected; no native actions launched, no results from failed analyses used for acceptance. PID7756 422 lines (SUMMARY +420 PATH + END reported), all420 path rows retrieved and JS recomputed expanded old/new UTF-16 lengths and membership against immutable CP16 table. No raw environment values emitted.

| Measurement | Result |
|---|---:|
| Exact retained RSP files | 17/17 hashes |
| Actual lines accounted | 2513 |
| Visible unclassified path syntax | 0 |
| /I occurrences | 1645 |
| /external:I occurrences | 95 |
| Nested @ edges / distinct target | 4 / 1 |
| Explicit bare lib names (not paths) | 25 |
| Distinct normalized lexical strings, case-sensitive | 420 |
| Case-insensitive unique paths (Windows comparison) | 420 |
| Intersection with CP16 115 explicit path IDs | 79 |
| Set difference vs CP16 explicit path IDs | 341 |
| Longest remapped difference path | 194 |
| Difference paths >239 | 0 |

**Scope:** difference against published115 explicit graph path IDs only; CP16 retained aggregate hashes for 18,885 FileItems and3,230 DirectoryItems, not full typed lists. Some new RSP directories were already typed references in CP16; no claim all341 absent from entire archive. Not full C++ dependency closure. Longest measured difference path: `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h` (194 UTF-16). Actual RSP all explicit path family max226, .dep.json output, not global bound.

| Family | occurrences | total distinct | all max new | outside explicit IDs | difference max | worst in difference |
|---|---:|---:|---:|---:|---:|---|
| explicit_input | 32 | 27 | 221 | 0 | — | — |
| include_dir | 1645 | 326 | 181 | 324 | 156 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd` |
| external_include_dir | 95 | 11 | 93 | 11 | 93 | `E\Source\ThirdParty\GuidelinesSupportLibrary\GSL-1144\include` |
| pch_header_marker_candidate | 9 | 9 | 194 | 8 | 194 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h` |
| explicit_Fp | 13 | 9 | 198 | 0 | — | — |
| explicit_Fo | 13 | 13 | 221 | 0 | — | — |
| explicit_experimental_log | 13 | 13 | 223 | 0 | — | — |
| explicit_sourceDependencies | 13 | 13 | 226 | 0 | — | — |
| resource_icon_macro | 1 | 1 | 69 | 0 | — | — |
| explicit_fo | 1 | 1 | 205 | 0 | — | — |
| nested_rsp | 4 | 1 | 217 | 0 | — | — |
| explicit_FI | 8 | 2 | 220 | 0 | — | — |
| explicit_Yu | 4 | 1 | 183 | 0 | — | — |
| lib_search_dir | 3 | 3 | 64 | 3 | 64 | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\ucrt\x64` |
| explicit_OUT | 2 | 2 | 223 | 0 | — | — |
| explicit_PDB | 1 | 1 | 167 | 0 | — | — |

### Line classification and RSP pins
```json
{"explicit_input":32,"include_dir":1645,"other_switch_no_visible_path":488,"external_include_dir":95,"pch_header_marker_candidate":9,"explicit_path_option":68,"define_no_visible_path":128,"resource_icon_macro":1,"nested_rsp":4,"pdb_altpath_metadata":1,"delay_load_name":2,"lib_search_dir":3,"excluded_lib_option":11,"bare_lib":25,"import_dll_name":1}
```
| File under T/package | SHA256 | Lines |
|---|---|---:|
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/Core/SharedPCH.Core.Cpp20.h.obj.rsp` | `741845f867b619d449830e93b5b5e2e5a0054c53c688d0c9e19f5d1dcef7da2c` | 66 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/Core/SharedPCH.Core.RTTI.Cpp20.h.obj.rsp` | `6ee2efa3b3c845141c90e900ed6167ef9085fe485bfa5f9a6eda11147b2feea3` | 66 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/CoreUObject/SharedPCH.CoreUObject.Cpp20.h.obj.rsp` | `a7bf3cf10aed30f118be7e567268b3513aa4dd2e278329851da32bd0a2592fd2` | 74 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/CoreUObject/SharedPCH.CoreUObject.RTTI.Cpp20.h.obj.rsp` | `e8721cce72a72bd9868f334edfcae8b35d0bf7475d44cd4234dcb0597ea088b8` | 74 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/Engine/SharedPCH.Engine.Cpp20.h.obj.rsp` | `a03359b8e7da049846df7b2f9363fa0fe7d0f810c681b1b8aeb91fc59dc9e744` | 379 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/Engine/SharedPCH.Engine.RTTI.Cpp20.h.obj.rsp` | `06aeb4b7cd306204247f15ca19338597d611e558c076e85a5ee035377913458e` | 379 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/Slate/SharedPCH.Slate.Cpp20.h.obj.rsp` | `ad2aff4e9503ba09d7faa2bc9268386068633a2efe700917e6ef0e584fb93e13` | 92 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/UnrealEd/SharedPCH.UnrealEd.Cpp20.h.obj.rsp` | `b7a23e6bb119c42bd574900dd0dc077af76be5a2cab25a04f259ec3b0f2fcd4d` | 379 |
| `HostProject/Intermediate/Build/Win64/x64/UnrealEditor/Development/UnrealEd/SharedPCH.UnrealEd.RTTI.Cpp20.h.obj.rsp` | `33ec97e755216f546ca91a64eee8d566fe790c509a9a3e9b1f45a0afa3e84a6e` | 379 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/Default.rc2.res.rsp` | `95e455fad713594c00443fa802942f82fa0423d959c67752256e17b2998f46b4` | 99 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/GP020Measurement.Shared.rsp` | `75a3581681403646fac08cd2c54e4b4f8f80c88d02f373a84ac073eb043daec6` | 376 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/GP020MeasurementLibrary.cpp.obj.rsp` | `ece34842e447381339d56044f07a9260d769785143a6862234893d54505c42e0` | 14 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/GP020MeasurementModule.cpp.obj.rsp` | `de18cc02be7010999f0ee9549e82e3438941e5503078c23f85b1af98d64aab41` | 14 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/GP020NativeClockProbe.cpp.obj.rsp` | `30fb2aca9ef5cd4fc860683080939343c6c00495b5d85bf09010efa46ed41f39` | 14 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/Module.GP020Measurement.cpp.obj.rsp` | `bff177d9fadf3665725f5c66d1ebbd56515933a9359eb14151577ce45082c0f3` | 14 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/UnrealEditor-GP020Measurement.dll.rsp` | `b976496db32ea73a24d80e9f82b527408703e3cb8504ca87a9c0a2018fa61250` | 79 |
| `HostProject/Plugins/GP020Measurement/Intermediate/Build/Win64/x64/UnrealEditor/Development/GP020Measurement/UnrealEditor-GP020Measurement.lib.rsp` | `988d3feb643d3e2ef208972603357cdd9ce2337ee1c60d5d083cd0284118fa3f` | 15 |

### Bare libraries: candidates, not proven historical/future linker selection
VCToolChain.cs 3338–3362/3436–3446 explicitly adds /LIBPATH and bare SystemLibrary names (only fully qualified names become FileItem prerequisites). /MD present in10 retained RSP lines. Historical import-lib action /NODEFAULTLIB ignores embedded pragma libs, but DLL link has only ten named exclusions; still implicit default libraries/object directives. From actual DLL RSP three explicit search dirs and actual E/Source workdir, tested each name against those four directories only with Path.is_file (read-only at time of review): 25/25 names have exactly one present candidate, no duplicate in those four dirs, longest candidate **82**, 24 SDK um and one MSVC delayimp. Current existence, not historical hashes/actual selected paths; inherited LIB and tool-internal/defaultlib resolution still not established. No DLL/OBJ produced for R03; partial inventory contains only four rules .dll/.pdb artifacts, not compiler object/dep products. No old binary read or reuse.
| bare name | candidate (current observed) | full UTF-16 |
|---|---|---:|
| advapi32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\advapi32.lib` | 75 |
| comctl32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\comctl32.lib` | 75 |
| comdlg32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\comdlg32.lib` | 75 |
| dbghelp.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\dbghelp.lib` | 74 |
| delayimp.lib | `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\lib\x64\delayimp.lib` | 67 |
| dwmapi.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\dwmapi.lib` | 73 |
| gdi32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\gdi32.lib` | 72 |
| imm32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\imm32.lib` | 72 |
| iphlpapi.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\iphlpapi.lib` | 75 |
| kernel32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\kernel32.lib` | 75 |
| netapi32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\netapi32.lib` | 75 |
| odbc32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\odbc32.lib` | 73 |
| odbccp32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\odbccp32.lib` | 75 |
| ole32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\ole32.lib` | 72 |
| oleaut32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\oleaut32.lib` | 75 |
| rpcrt4.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\rpcrt4.lib` | 73 |
| setupapi.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\setupapi.lib` | 75 |
| shell32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\shell32.lib` | 74 |
| synchronization.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\synchronization.lib` | 82 |
| user32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\user32.lib` | 73 |
| uuid.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\uuid.lib` | 71 |
| wininet.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\wininet.lib` | 74 |
| winmm.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\winmm.lib` | 72 |
| winspool.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\winspool.lib` | 75 |
| ws2_32.lib | `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64\ws2_32.lib` | 73 |
Search dirs:
- `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\lib\x64`
- `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\ucrt\x64`
- `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64`

### RSP paths not in CP16 explicit table (341, exact sorted output)
Measured lexical strings, not canonical existence for all directories or actual transitive includes. T/E notation above. No repetition of graph-only rows.
| Path | old UTF-16 | remapped UTF-16 | observed option family |
|---|---:|---:|---|
| `C:\Program Files (x86)\Windows Kits\10\include\10.0.22621.0\shared` | 66 | 66 | external_include_dir, include_dir |
| `C:\Program Files (x86)\Windows Kits\10\include\10.0.22621.0\ucrt` | 64 | 64 | external_include_dir, include_dir |
| `C:\Program Files (x86)\Windows Kits\10\include\10.0.22621.0\um` | 62 | 62 | external_include_dir, include_dir |
| `C:\Program Files (x86)\Windows Kits\10\include\10.0.22621.0\winrt` | 65 | 65 | external_include_dir, include_dir |
| `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\ucrt\x64` | 64 | 64 | lib_search_dir |
| `C:\Program Files (x86)\Windows Kits\10\lib\10.0.22621.0\um\x64` | 62 | 62 | lib_search_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ActorPickerMode\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AdvancedPreviewScene\UHT` | 100 | 100 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AnimationBlueprintEditor\UHT` | 104 | 104 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AnimationCore\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AnimationDataController\UHT` | 103 | 103 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AnimationEditMode\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AnimationEditor\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AssetDefinition\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AssetRegistry\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AssetTools\UHT` | 90 | 90 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioEditor\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioExtensions\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioLinkCore\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioLinkEngine\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioMixer\UHT` | 90 | 90 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AudioPlatformConfiguration\UHT` | 106 | 106 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AutomationController\UHT` | 100 | 100 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\AutomationTest\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\BlueprintGraph\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Chaos\UHT` | 85 | 85 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ChaosSolverEngine\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ChaosVDRuntime\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ClassViewer\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ClothSysRuntimeIntrfc\UHT` | 101 | 101 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\CollectionManager\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Constraints\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ContentBrowser\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ContentBrowserData\UHT` | 98 | 98 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\CoreOnline\UHT` | 90 | 90 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\CoreUObject\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\CoreUObject\VerseVMBytecode` | 103 | 103 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DataflowCore\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DataflowEngine\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DataflowSimulation\UHT` | 98 | 98 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DetailCustomizations\UHT` | 100 | 100 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DeveloperSettings\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\DeveloperToolSettings\UHT` | 101 | 101 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Documentation\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EditorConfig\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EditorFramework\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EditorInteractiveToolsFramework\UHT` | 111 | 111 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EditorSubsystem\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Engine\UHT` | 86 | 86 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EngineMessages\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\EngineSettings\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\FieldNotification\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\FieldSystemEngine\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\FunctionalTesting\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\GameplayDebugger\UHT` | 96 | 96 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\GameplayTags\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\GameplayTasks\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\GeometryCollectionEngine\UHT` | 104 | 104 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\GraphEditor\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\HeadMountedDisplay\UHT` | 98 | 98 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ImageCore\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\InputCore\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\InteractiveToolsFramework\UHT` | 105 | 105 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\InterchangeCore\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\InterchangeEngine\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\IrisCore\UHT` | 88 | 88 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ISMPool\UHT` | 87 | 87 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\JsonUtilities\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Kismet\UHT` | 86 | 86 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Landscape\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\LevelEditor\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Localization\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MainFrame\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MaterialEditor\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MaterialUtilities\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MeshDescription\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MovieScene\UHT` | 90 | 90 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MovieSceneCapture\UHT` | 97 | 97 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MovieSceneTracks\UHT` | 96 | 96 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\MSQS\UHT` | 84 | 84 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\NavigationSystem\UHT` | 96 | 96 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\NetCore\UHT` | 87 | 87 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\NNE\UHT` | 83 | 83 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\PacketHandler\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Persona\UHT` | 87 | 87 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\PhysicsCore\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\PhysicsUtilities\UHT` | 96 | 96 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\PropertyEditor\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\PropertyPath\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\RenderCore\UHT` | 90 | 90 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Renderer\UHT` | 88 | 88 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SkeletalMeshDescription\UHT` | 103 | 103 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SkeletonEditor\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\Slate\UHT` | 85 | 85 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SlateCore\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SourceControl\UHT` | 93 | 93 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\StateStream\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\StaticMeshDescription\UHT` | 101 | 101 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\StatusBar\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\StructViewer\UHT` | 92 | 92 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SubobjectDataInterface\UHT` | 102 | 102 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\SubobjectEditor\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\TimeManagement\UHT` | 94 | 94 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ToolMenus\UHT` | 89 | 89 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ToolMenusEditor\UHT` | 95 | 95 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ToolWidgets\UHT` | 91 | 91 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\TraceBasedDebuggers\UHT` | 99 | 99 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\TypedElementFramework\UHT` | 101 | 101 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\TypedElementRuntime\UHT` | 99 | 99 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\UMG\UHT` | 83 | 83 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\UniversalObjectLocator\UHT` | 102 | 102 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\UnrealEd\UHT` | 88 | 88 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\UnrealEdMessages\UHT` | 96 | 96 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\ViewportInteraction\UHT` | 99 | 99 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\VREditor\UHT` | 88 | 88 | include_dir |
| `E\Intermediate\Build\Win64\UnrealEditor\Inc\WidgetRegistration\UHT` | 98 | 98 | include_dir |
| `E\Shaders\Public` | 48 | 48 | include_dir |
| `E\Shaders\Shared` | 48 | 48 | include_dir |
| `E\Source\Developer\AnimationDataController\Public` | 81 | 81 | include_dir |
| `E\Source\Developer\AnimationWidgets\Public` | 74 | 74 | include_dir |
| `E\Source\Developer\AssetTools\Internal` | 70 | 70 | include_dir |
| `E\Source\Developer\AssetTools\Public` | 68 | 68 | include_dir |
| `E\Source\Developer\AutomationController\Public` | 78 | 78 | include_dir |
| `E\Source\Developer\CollectionManager\Public` | 75 | 75 | include_dir |
| `E\Source\Developer\DesktopPlatform\Internal` | 75 | 75 | include_dir |
| `E\Source\Developer\DesktopPlatform\Public` | 73 | 73 | include_dir |
| `E\Source\Developer\DeveloperToolSettings\Classes` | 80 | 80 | include_dir |
| `E\Source\Developer\DeveloperToolSettings\Public` | 79 | 79 | include_dir |
| `E\Source\Developer\DirectoryWatcher\Public` | 74 | 74 | include_dir |
| `E\Source\Developer\FunctionalTesting\Classes` | 76 | 76 | include_dir |
| `E\Source\Developer\FunctionalTesting\Public` | 75 | 75 | include_dir |
| `E\Source\Developer\Horde\Public` | 63 | 63 | include_dir |
| `E\Source\Developer\Localization\Public` | 70 | 70 | include_dir |
| `E\Source\Developer\MaterialUtilities\Public` | 75 | 75 | include_dir |
| `E\Source\Developer\Merge\Public` | 63 | 63 | include_dir |
| `E\Source\Developer\MeshBuilder\Public` | 69 | 69 | include_dir |
| `E\Source\Developer\MeshMergeUtilities\Public` | 76 | 76 | include_dir |
| `E\Source\Developer\MeshReductionInterface\Public` | 80 | 80 | include_dir |
| `E\Source\Developer\MeshUtilities\Public` | 71 | 71 | include_dir |
| `E\Source\Developer\PhysicsUtilities\Public` | 74 | 74 | include_dir |
| `E\Source\Developer\Settings\Public` | 66 | 66 | include_dir |
| `E\Source\Developer\SourceControl\Public` | 71 | 71 | include_dir |
| `E\Source\Developer\TargetPlatform\Public` | 72 | 72 | include_dir |
| `E\Source\Developer\TextureBuildUtilities\Public` | 79 | 79 | include_dir |
| `E\Source\Developer\TextureFormat\Public` | 71 | 71 | include_dir |
| `E\Source\Developer\ToolMenus\Public` | 67 | 67 | include_dir |
| `E\Source\Developer\ToolWidgets\Public` | 69 | 69 | include_dir |
| `E\Source\Developer\UncontrolledChangelists\Public` | 81 | 81 | include_dir |
| `E\Source\Developer\WidgetRegistration\Public` | 76 | 76 | include_dir |
| `E\Source\Editor\ActorPickerMode\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\AdvancedPreviewScene\Public` | 75 | 75 | include_dir |
| `E\Source\Editor\AnimationBlueprintEditor\Public` | 79 | 79 | include_dir |
| `E\Source\Editor\AnimationEditMode\Public` | 72 | 72 | include_dir |
| `E\Source\Editor\AnimationEditor\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\AssetDefinition\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\AssetTagsEditor\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\AudioEditor\Classes` | 67 | 67 | include_dir |
| `E\Source\Editor\AudioEditor\Public` | 66 | 66 | include_dir |
| `E\Source\Editor\BlueprintGraph\Classes` | 70 | 70 | include_dir |
| `E\Source\Editor\BlueprintGraph\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\ClassViewer\Public` | 66 | 66 | include_dir |
| `E\Source\Editor\CommonMenuExtensions\Public` | 75 | 75 | include_dir |
| `E\Source\Editor\ContentBrowser\Internal` | 71 | 71 | include_dir |
| `E\Source\Editor\ContentBrowser\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\ContentBrowserData\Public` | 73 | 73 | include_dir |
| `E\Source\Editor\DetailCustomizations\Public` | 75 | 75 | include_dir |
| `E\Source\Editor\Documentation\Public` | 68 | 68 | include_dir |
| `E\Source\Editor\EditorConfig\Public` | 67 | 67 | include_dir |
| `E\Source\Editor\EditorFramework\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\EditorSubsystem\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\Experimental\EditorInteractiveToolsFramework\Internal` | 101 | 101 | include_dir |
| `E\Source\Editor\Experimental\EditorInteractiveToolsFramework\Public` | 99 | 99 | include_dir |
| `E\Source\Editor\GraphEditor\Public` | 66 | 66 | include_dir |
| `E\Source\Editor\Kismet\Classes` | 62 | 62 | include_dir |
| `E\Source\Editor\Kismet\Internal` | 63 | 63 | include_dir |
| `E\Source\Editor\Kismet\Public` | 61 | 61 | include_dir |
| `E\Source\Editor\KismetCompiler\Internal` | 71 | 71 | include_dir |
| `E\Source\Editor\KismetCompiler\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\LevelEditor\Public` | 66 | 66 | include_dir |
| `E\Source\Editor\MainFrame\Public` | 64 | 64 | include_dir |
| `E\Source\Editor\MaterialEditor\Internal` | 71 | 71 | include_dir |
| `E\Source\Editor\MaterialEditor\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\Persona\Public` | 62 | 62 | include_dir |
| `E\Source\Editor\PropertyEditor\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\SceneDepthPickerMode\Public` | 75 | 75 | include_dir |
| `E\Source\Editor\SkeletonEditor\Public` | 69 | 69 | include_dir |
| `E\Source\Editor\StatusBar\Public` | 64 | 64 | include_dir |
| `E\Source\Editor\StructViewer\Public` | 67 | 67 | include_dir |
| `E\Source\Editor\SubobjectDataInterface\Public` | 77 | 77 | include_dir |
| `E\Source\Editor\SubobjectEditor\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\ToolMenusEditor\Public` | 70 | 70 | include_dir |
| `E\Source\Editor\UnrealEd\Classes` | 64 | 64 | include_dir |
| `E\Source\Editor\UnrealEd\Internal` | 65 | 65 | include_dir |
| `E\Source\Editor\UnrealEd\Public` | 63 | 63 | include_dir |
| `E\Source\Editor\UnrealEdMessages\Classes` | 72 | 72 | include_dir |
| `E\Source\Editor\UnrealEdMessages\Public` | 71 | 71 | include_dir |
| `E\Source\Editor\ViewportInteraction\Public` | 74 | 74 | include_dir |
| `E\Source\Editor\VREditor\Public` | 63 | 63 | include_dir |
| `E\Source\Programs\UnrealLightmass\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\Analytics\Analytics\Public` | 75 | 75 | include_dir |
| `E\Source\Runtime\Analytics\AnalyticsET\Public` | 77 | 77 | include_dir |
| `E\Source\Runtime\AnimationCore\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\ApplicationCore\Internal` | 73 | 73 | include_dir |
| `E\Source\Runtime\ApplicationCore\Public` | 71 | 71 | include_dir |
| `E\Source\Runtime\AssetRegistry\Internal` | 71 | 71 | include_dir |
| `E\Source\Runtime\AssetRegistry\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\AudioExtensions\Public` | 71 | 71 | include_dir |
| `E\Source\Runtime\AudioLink\AudioLinkCore\Public` | 79 | 79 | include_dir |
| `E\Source\Runtime\AudioLink\AudioLinkEngine\Public` | 81 | 81 | include_dir |
| `E\Source\Runtime\AudioMixer\Classes` | 67 | 67 | include_dir |
| `E\Source\Runtime\AudioMixer\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\AudioMixerCore\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\AudioPlatformConfiguration\Public` | 82 | 82 | include_dir |
| `E\Source\Runtime\AutomationTest\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\AutoRTFM\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\ClothingSystemRuntimeInterface\Public` | 86 | 86 | include_dir |
| `E\Source\Runtime\CookOnTheFly\Internal` | 70 | 70 | include_dir |
| `E\Source\Runtime\Core\Internal` | 62 | 62 | include_dir |
| `E\Source\Runtime\Core\Public` | 60 | 60 | include_dir |
| `E\Source\Runtime\CoreOnline\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\CorePreciseFP\Internal` | 71 | 71 | include_dir |
| `E\Source\Runtime\CorePreciseFP\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\CoreUObject\Internal` | 69 | 69 | include_dir |
| `E\Source\Runtime\CoreUObject\Public` | 67 | 67 | include_dir |
| `E\Source\Runtime\Dataflow\Core\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\Dataflow\Engine\Public` | 71 | 71 | include_dir |
| `E\Source\Runtime\Dataflow\Simulation\Public` | 75 | 75 | include_dir |
| `E\Source\Runtime\DeveloperSettings\Public` | 73 | 73 | include_dir |
| `E\Source\Runtime\Engine\Classes` | 63 | 63 | include_dir |
| `E\Source\Runtime\Engine\Internal` | 64 | 64 | include_dir |
| `E\Source\Runtime\Engine\Public` | 62 | 62 | include_dir |
| `E\Source\Runtime\EngineMessages\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\EngineSettings\Classes` | 71 | 71 | include_dir |
| `E\Source\Runtime\EngineSettings\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\Experimental\Animation\Constraints\Public` | 90 | 90 | include_dir |
| `E\Source\Runtime\Experimental\Chaos\Public` | 74 | 74 | include_dir |
| `E\Source\Runtime\Experimental\ChaosCore\Public` | 78 | 78 | include_dir |
| `E\Source\Runtime\Experimental\ChaosSolverEngine\Public` | 86 | 86 | include_dir |
| `E\Source\Runtime\Experimental\ChaosVisualDebugger\Public` | 88 | 88 | include_dir |
| `E\Source\Runtime\Experimental\FieldSystem\Source\FieldSystemEngine\Public` | 105 | 105 | include_dir |
| `E\Source\Runtime\Experimental\GeometryCollectionEngine\Public` | 93 | 93 | include_dir |
| `E\Source\Runtime\Experimental\IoStore\OnDemandCore\Internal` | 91 | 91 | include_dir |
| `E\Source\Runtime\Experimental\IoStore\OnDemandCore\Public` | 89 | 89 | include_dir |
| `E\Source\Runtime\Experimental\ISMPool\Public` | 76 | 76 | include_dir |
| `E\Source\Runtime\Experimental\RigidPhysics\Public` | 81 | 81 | include_dir |
| `E\Source\Runtime\Experimental\TraceBasedDebuggers\Public` | 88 | 88 | include_dir |
| `E\Source\Runtime\Experimental\Voronoi\Public` | 76 | 76 | include_dir |
| `E\Source\Runtime\FieldNotification\Public` | 73 | 73 | include_dir |
| `E\Source\Runtime\GameplayDebugger\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\GameplayTags\Classes` | 69 | 69 | include_dir |
| `E\Source\Runtime\GameplayTags\Public` | 68 | 68 | include_dir |
| `E\Source\Runtime\GameplayTasks\Classes` | 70 | 70 | include_dir |
| `E\Source\Runtime\GameplayTasks\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\GeometryCore\Public` | 68 | 68 | include_dir |
| `E\Source\Runtime\HeadMountedDisplay\Public` | 74 | 74 | include_dir |
| `E\Source\Runtime\ImageCore\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\ImageWrapper\Public` | 68 | 68 | include_dir |
| `E\Source\Runtime\InputCore\Classes` | 66 | 66 | include_dir |
| `E\Source\Runtime\InputCore\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\InteractiveToolsFramework\Public` | 81 | 81 | include_dir |
| `E\Source\Runtime\Interchange\Core\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\Interchange\Engine\Public` | 74 | 74 | include_dir |
| `E\Source\Runtime\Json\Public` | 60 | 60 | include_dir |
| `E\Source\Runtime\JsonUtilities\Public` | 69 | 69 | include_dir |
| `E\Source\Runtime\Landscape\Classes` | 66 | 66 | include_dir |
| `E\Source\Runtime\Landscape\Internal` | 67 | 67 | include_dir |
| `E\Source\Runtime\Landscape\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\MaterialShaderQualitySettings\Classes` | 86 | 86 | include_dir |
| `E\Source\Runtime\MeshDescription\Public` | 71 | 71 | include_dir |
| `E\Source\Runtime\MeshUtilitiesCommon\Public` | 75 | 75 | include_dir |
| `E\Source\Runtime\Messaging\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\MessagingCommon\Public` | 71 | 71 | include_dir |
| `E\Source\Runtime\MovieScene\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\MovieSceneCapture\Public` | 73 | 73 | include_dir |
| `E\Source\Runtime\MovieSceneTracks\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\NavigationSystem\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\Net\Common\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\Net\Core\Classes` | 65 | 65 | include_dir |
| `E\Source\Runtime\Net\Core\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\Net\Iris\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\NetworkFileSystem\Public` | 73 | 73 | include_dir |
| `E\Source\Runtime\Networking\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\NetworkReplayStreaming\NetworkReplayStreaming\Public` | 101 | 101 | include_dir |
| `E\Source\Runtime\NNE\Public` | 59 | 59 | include_dir |
| `E\Source\Runtime\Online\HTTP\Internal` | 69 | 69 | include_dir |
| `E\Source\Runtime\Online\HTTP\Public` | 67 | 67 | include_dir |
| `E\Source\Runtime\OpenGLDrv\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\PacketHandlers\PacketHandler\Classes` | 85 | 85 | include_dir |
| `E\Source\Runtime\PacketHandlers\PacketHandler\Public` | 84 | 84 | include_dir |
| `E\Source\Runtime\PacketHandlers\ReliabilityHandlerComponent\Public` | 98 | 98 | include_dir |
| `E\Source\Runtime\PakFile\Internal` | 65 | 65 | include_dir |
| `E\Source\Runtime\PakFile\Public` | 63 | 63 | include_dir |
| `E\Source\Runtime\PhysicsCore\Public` | 67 | 67 | include_dir |
| `E\Source\Runtime\Projects\Internal` | 66 | 66 | include_dir |
| `E\Source\Runtime\Projects\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\PropertyPath\Public` | 68 | 68 | include_dir |
| `E\Source\Runtime\RawMesh\Public` | 63 | 63 | include_dir |
| `E\Source\Runtime\RenderCore\Internal` | 68 | 68 | include_dir |
| `E\Source\Runtime\RenderCore\Public` | 66 | 66 | include_dir |
| `E\Source\Runtime\Renderer\Internal` | 66 | 66 | include_dir |
| `E\Source\Runtime\Renderer\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\RHI\Internal` | 61 | 61 | include_dir |
| `E\Source\Runtime\RHI\Public` | 59 | 59 | include_dir |
| `E\Source\Runtime\RSA\Public` | 59 | 59 | include_dir |
| `E\Source\Runtime\SandboxFile\Public` | 67 | 67 | include_dir |
| `E\Source\Runtime\SignalProcessing\Public` | 72 | 72 | include_dir |
| `E\Source\Runtime\SkeletalMeshDescription\Public` | 79 | 79 | include_dir |
| `E\Source\Runtime\Slate\Public` | 61 | 61 | include_dir |
| `E\Source\Runtime\SlateCore\Public` | 65 | 65 | include_dir |
| `E\Source\Runtime\Sockets\Public` | 63 | 63 | include_dir |
| `E\Source\Runtime\StateStream\Public` | 67 | 67 | include_dir |
| `E\Source\Runtime\StaticMeshDescription\Public` | 77 | 77 | include_dir |
| `E\Source\Runtime\SynthBenchmark\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\TimeManagement\Public` | 70 | 70 | include_dir |
| `E\Source\Runtime\TraceLog\Public` | 64 | 64 | include_dir |
| `E\Source\Runtime\TypedElementFramework\Public` | 77 | 77 | include_dir |
| `E\Source\Runtime\TypedElementFramework\Tests` | 76 | 76 | include_dir |
| `E\Source\Runtime\TypedElementRuntime\Public` | 75 | 75 | include_dir |
| `E\Source\Runtime\UMG\Public` | 59 | 59 | include_dir |
| `E\Source\Runtime\UniversalObjectLocator\Public` | 78 | 78 | include_dir |
| `E\Source\ThirdParty\AtomicQueue` | 63 | 63 | external_include_dir |
| `E\Source\ThirdParty\GuidelinesSupportLibrary\GSL-1144\include` | 93 | 93 | external_include_dir |
| `E\Source\ThirdParty\libSampleRate\Public` | 72 | 72 | include_dir |
| `E\Source\ThirdParty\LibTiff\Source` | 66 | 66 | external_include_dir |
| `E\Source\ThirdParty\LibTiff\Source\Win64` | 72 | 72 | external_include_dir |
| `E\Source\ThirdParty\OpenGL` | 58 | 58 | external_include_dir |
| `E\Source\ThirdParty\RapidJSON\1.1.0` | 67 | 67 | external_include_dir |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h` | 209 | 175 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h` | 214 | 180 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h` | 223 | 189 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h` | 228 | 194 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h` | 213 | 179 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h` | 218 | 184 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h` | 211 | 177 | pch_header_marker_candidate |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd` | 190 | 156 | include_dir |
| `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h` | 222 | 188 | pch_header_marker_candidate |
| `T\package\HostProject\Plugins\GP020Measurement\Source` | 159 | 125 | include_dir |
| `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private` | 184 | 150 | include_dir |
| `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Public` | 183 | 149 | include_dir |
| `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\INCLUDE` | 54 | 54 | external_include_dir, include_dir |
| `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\lib\x64` | 54 | 54 | lib_search_dir |

## 4. Separate R03 XML cache v2: historical equivalence anchor
Actual retained HostProject cache374B rehashed; read_binary complete374B, data-only JS little-endian int32, BinaryReader 7-bit UTF8 string length as schema XmlConfigData.cs v2/ReadArray/FileReference BinaryReader. No load/reflection/archived environment access. Header version2, inputFiles count3, exact three ASCII strings with byte spans below, final type count **0** at [370,374), EOF exactly374. Thus recorded coalesced XML config had zero typed override records; actual log lists three inputs in same order. Removes uncertainty about *explicit merged XML setting records in this exact archived cache*, not historical raw file bytes, current future settings, non-XML direct environment values, compiler/SDK identities or effective rules. Not TargetMakefile v37. No cache reuse.

| archived config input | string payload byte span | old length | remapped length |
|---|---:|---:|---:|
| `C:\Users\piski\AppData\Roaming\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` | 9–92 | 83 | 83 |
| `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\20261203-TESTER03-RIGR03-BuildOnly-01368b62\package\HostProject\Saved\UnrealBuildTool\BuildConfiguration.xml` | 94–266 | 172 | 138 |
| `C:\Users\piski\AppData\Local\UnrealEngine\Intermediate\Build\UnrealBuildTool.Env.BuildConfiguration.xml` | 267–370 | 103 | 103 |

XmlConfig.cs reads global per-user configs plus project config, creates project default if absent, serializes matching UnrealBuildTool_*__* env to shared external XML, generates project/global XmlConfigCache.bin and applies merged members. Actual UAT log earlier loads global cache. Effective XML cache typed values=0 only for exact retained project cache; global UAT cache not retained in partial evidence. No fresh current XML rehash can retrospectively establish historical raw bytes; exact future effective state must be independently compared read-only, not modified. UBT_EXTRA_ARGS concatenation separate from XML is an input, actual old logged UBT command contains no -UBARootDir or extra temp/cache override, but future effective env still not pinned.

## 5. Other non-graph / derived families: bounded portions and missing proofs
Historical evidence and conditional projections only. Counts of observed/proposed names, not claims all emitted next time. Exact physical roots must remain same except N.

| Family | evidence / quantities | measured bound for subset | closure status |
|---|---|---:|---|
| UHT manifest/metadata absolute strings | CP15 pinned JSON23600/9741 (including external paths, not derived suffixes); CP16 1501 UHT module records accepted, actual UHT4 local output names below | 202 / 170 | module/codegen rules and all generated suffix/external paths still conditional on full exact input closure |
| RSP includes/forced includes/PCH markers | exact1740 include-dir occurrences,9 logical header markers,4 nested references, all explicit path options and25 bare names as §3 | explicit include roots181, marker194, explicit RSP226, present bare candidates82 | transitive headers from directory+leaf combinations, macros, implicit/defaultlib directives, toolchain search precedence not closed |
| UAT staging/copy/filter/final package | 11 exact source files; historical source-post12 (FilterPlugin added), partial83 files/35 dirs, prior same-version CB07 19-member raw+normalized shape CP15, no final package on R03 | CP15 conditional232 (all local candidates) | source/filter shape preserved conditionally; exact final R03 output union not proved, no reuse |
| Local generated configuration/log/evidence | 2 config artifacts and4 UAT log files pinned, manifest/project/source paths below | exact table below | known names bounded; variable backup/temp/log/evidence family requires separate complete proof |
| Temp/config external | actual R03 UBT log Setting temp directory to C:\Users\piski\AppData\Local\Temp\UnrealBuildTool\05bbd9f2; UnrealBuildTool.cs399–435 overrides based on existing parent/env or Options.TempDirectory and8 hex MD5 of tool path; actual shared config paths/cache logged | roots/table below | root historical observed, compiler/linker-generated temporary basenames/suffixes and fresh effective TMP/TEMP not proven |
| UBA trace/cache/native storage | exact old Trace.uba logged; UBAExecutor.cs root selected by config/env/coordinator/fallback, UbaHost.toml config/native StorageServer and SessionServer | explicit trace path/table only | **FIRST_MISSING_UBA_ROOT_AND_NATIVE_PATH_FAMILY**; no actual resolved storage root or filename grammar proof for new run |
| Runtime-linked DLL names | two /DELAYLOAD names and import /NAME metadata in RSP, separate from build runtime | not a build-time path proof | runtime not admitted; not counted as resolved library files |

Actual local UHT emitted four file names from restore receipt; conditional remap:
- `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.generated.h` = 217 UTF-16 at N.
- `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.gen.cpp` = 213 UTF-16 at N.
- `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.init.gen.cpp` = 211 UTF-16 at N.
- `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementClasses.h` = 207 UTF-16 at N.

Known local config, logs, project and staging names:
| N-relative | length |
|---|---:|
| `package\HostProject\Saved\UnrealBuildTool\BuildConfiguration.xml` | 138 |
| `package\HostProject\Intermediate\Build\XmlConfigCache.bin` | 131 |
| `UATLogs\Log.json` | 90 |
| `UATLogs\Log.txt` | 89 |
| `UATLogs\UBA-UnrealEditor-Win64-Development.json` | 121 |
| `UATLogs\UBA-UnrealEditor-Win64-Development.txt` | 120 |
| `package\HostProject\Saved\Manifest-UnrealEditor-Win64-Development.xml` | 143 |
| `package\HostProject\Intermediate\Build\Win64\UnrealEditor\UnrealEditor.uhtmanifest` | 156 |
| `package\HostProject\HostProject.uproject` | 114 |
| `source\GP020Measurement.uplugin` | 105 |
| `source\Config\FilterPlugin.ini` | 104 |
| `package\HostProject\Plugins\GP020Measurement\Config\FilterPlugin.ini` | 142 |

Known unchanged external strings (actual logged historical paths except UbaHost.toml rule-derived candidate, not claimed executed):
| full path | length |
|---|---:|
| `C:\Users\piski\AppData\Local\Temp\UnrealBuildTool\05bbd9f2` | 58 |
| `C:\Users\piski\AppData\Local\UnrealBuildTool\Trace.uba` | 54 |
| `C:\Users\piski\AppData\Local\UnrealEngine\XmlConfigCache-D+0 Sirro+UE 5.8.1+UE_5.8.bin` | 86 |
| `C:\Users\piski\AppData\Roaming\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` | 83 |
| `C:\Users\piski\AppData\Local\UnrealEngine\Intermediate\Build\UnrealBuildTool.Env.BuildConfiguration.xml` | 103 |
| `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealBuildAccelerator\x64\UbaHost.toml` | 88 |

**Concrete first unresolved path family, sufficient to keep B0 blocked:** UBAExecutor.cs257–286 selects RootDir from effective UBAConfig.RootDir (default null, -UBARootDir supported), else direct UBA_ROOT/BOX_ROOT env, else coordinator root, else Windows CommonApplicationData/Epic/UnrealBuildAccelerator. Lines306–370 load UbaHost.toml and pass resolved root to native storage/session; shared-memory temp override separate. Old R03 failed CheckPathLengths before executing compiler/UBA actions; no actual resolved storage-root receipt in preserved R03 result/B0 or CP16 published tables. Historical XML cache has zero overrides and logged command no -UBARootDir; this does NOT eliminate direct env/coordinator/fallback possibilities. CP16 structurally consumed72 environment pairs but did not expose values; no repeat of archive decode this turn. Before JSON keys do not pin those inputs, nor UbaHost.toml contents/effective storage/filename rules. Even with default candidate, cannot claim path bound without proof branch actually selected, native subdirectory/name/suffix bound, and safe shared cache/Trace.uba preservation. Since N shortening cannot change external root, no finite **evidence-backed** upper bound ≤239 for this family. Do not claim path necessarily exceeds239; root and bound unknown. Further offline closure must identify exact effective inputs and static native path rules, no launch to discover them.

Additional independent unresolved witness: old link input names include25 bare libraries outside FileItem guard; exact default-library/object directives and transitive headers not present in R03 partial since compiler actions=0. /MD and #pragma handling demonstrate why explicit RSP line closure insufficient. Need exact conservative envelope from immutable source/toolchain/default dependency semantics and effective environment; cannot infer selected files/paths from present candidates or B035/CB07.

## 6. Future configuration equivalence — necessary conditions, not approval

| Determining input | Established now | Missing proof |
|---|---|---|
| Plugin source, module names, target flags | exact source/manifest unchanged; CP16 11/11 accepted; old BuildPlugin command and per-process log overrides pinned; target and WD known | fresh exact11 Git bytes in clean transaction and no extra source/caches, no actual staging now |
| Physical transaction relocation | T107→N73 component-boundary lexically, E unchanged | actual root absence, physical canonical components/no reparse/SUBST/alias, fresh independent B0 |
| Historical graph/working set | DEC031 scoped acceptance CP16; no repeat | proof future same complete pristine target/rules/working-set and all pre/post graph transformations with identical effective inputs; no graph generation |
| XML/INI/config inputs | exact project v2 cache0 typed overrides and3 input paths; CP16 51 serialized config dependencies counted | compare fresh effective XML/INI/rules and direct environment, global cache, platform and project-specific config; historical raw external file pins not present |
| Compiler/SDK/engine/toolchain | old before lists7 paths, engine CL56057345/BuildId55116800, actual SDK selection, MSVC paths in RSP, exact source schema pins | full immutable binary/source/dependency identities, implicit search and macro-generated paths; current path/version equality insufficient |
| External mutable paths | actual TMP and Trace.uba/log/config paths known in old R03; native UBA root selector pinned | first unresolved UBA root/storage/session and trace/backup/temp/cache path grammar plus preservation; no global env or system edits permitted |

Global Lmax **UNKNOWN**. No finite global union or zero unresolved family count established. Exact RSP syntax zero unclassified visible lines, but at least five tracked groups remain unresolved: (1) UBA root/native storage/session and backup/trace; (2) compiler/linker transitive header/defaultlib/temp paths; (3) UHT generated external suffixes and full UAT final filter/outputs; (4) fresh effective global/project/INI/environment and toolchain provenance; (5) graph equivalence and actual physical root identity. Five tracked groups, not a claim count of all missing paths known. CP16 accepted graph, CP15 subset and CP17 subset cannot be promoted to global max. Maintain ≤239 and margin≥20 for complete physical path set, independent acceptance before any new admission. Preserve historical result, all protected and previous archives, M0P/M0R/B039/DEC028 dispositions, H03 separate. No required user action.

**Checkpoint disposition:** CONTINUE_REQUIRED; first bounded path/equivalence witness documented, B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT. No repeat decoding, old ID replay, new build, queue or Tester action.
