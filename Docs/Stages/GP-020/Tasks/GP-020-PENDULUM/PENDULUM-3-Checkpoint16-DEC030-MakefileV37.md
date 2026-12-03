# GP-020-PENDULUM-3 — CP16 / DEC-030 data-only TargetMakefile v37 decoding

**ARCHIVE_RECORD_CLOSURE_PASS_SCOPED / OLD_GUARD_REPLAY_PASS_SCOPED / B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT.** First bounded DEC-030 step only. Two independently expressed static readers in read-only Python stdin, ordinary primitives/JSON, no UBT assembly load or serialized object instantiation, no execution of action command lines, no UBT/UAT/UHT/UE/build, no files written on paired host. This is not independent RIG/conductor acceptance, proof of future graph equivalence or complete path-family upper bound. Only this documentation on own branch. No queue, dispatch, Tester or H03.

## 1. Exact identity and preserved result

CP15 0dcc3e37533d001f5ebc96fab2e53889928918b0, DEC-030 main2280eb629c60f107e561ea9ee05a6b63df53d59e blob0738575a3f31f0d61598962d2070e7dd19a0cbe3. CP15 partial enumeration preserved. Source01368b62dfa4fbdba8dadbfa48b69093ead2efd0 tree16a23e708b4788ab9e94e97c15430e6fddbb7160 and manifest CP13 878b9d0bacb90c6b006eda0a55d404af77dc4776 blob ebe4eb3c02bb119aaf7eb2bb93b7565831070e14; source/current owner complete Git trees, 11/11 source pins and independent RIG-3 CP12 expected f66263238fe666a40fcb3878f1beed2e27cbb5f4 matched, build=null/runtimeReady=false. No code change. Exact old request ccccc2bd14239a5e47ada289bee6c63291c18894 result882b25da1639f4ffad1b7237db56f244d8f25798 blob e8891c67bd61b929c0c6f521fdb6695fd4102c26 release fdb8d16f424be6dee5c3524cc7e892a51bb7e728 unchanged. B1 actual UHT4 generated files PASS_SCOPED; UAT/UBT exit6 FAIL before C++/link, zero compiler actions, no DLL or complete package; B2 independent restore PASS. No reuse. DEC029/030 remain strict.

- T = `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\20261203-TESTER03-RIGR03-BuildOnly-01368b62` (107 UTF-16 units); N = `D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\T03-R03B2` (73), hypothetical uncreated physical root. E = `D:\0 Sirro\UE 5.8.1\UE_5.8\Engine`. T and E are documentation shorthand only, not host aliases. New path expands T to N at exact component boundary; E/external unchanged.
- T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Makefile.bin, 11,660,969 bytes, SHA256 **d302bbc4e985826db5e7f8d991df24a1c0da500657777c5e3200ada543123ef0** rehashed by file tool and both static readers. Version LE int32=37, VProject=false. Actual log SHA c138e4679652e50f6c965f5032e8cbe0ef9b7d63f37b09cafb71af0c012ed9c0 (4233B), args SHA271c1e4ccdb77b812e129e993a94e3aec8aeef9cba119302f278aa19a0c03a15 (783B), rehashed now.
- Installed schema files read as text and SHA256 rehashed by read-only PID16380 exit0 (21 files); later VCSpecificFileAction separately rehashed. Current installed source matches DEC030 root pins. Not historical binary digest provenance.

## 2. Concrete schema closure for actual stream

Paths relative to installed Engine/Source/Programs. No dynamic reflection or archived class deserialization. Read/write schema including null index convention and shared typed object table checked. Static allowlist of three actually encountered serializers. Nonencountered serializers not claimed covered for arbitrary archives.

| File | SHA256 | Role |
|---|---|---|
| `Shared/EpicGames.Core/BinaryArchiveReader.cs` | `c888dbe8dc5fd16ca1ca973c5728b173e6e58b1ef50e1e5cc9583178e3810a5e` | LE primitive/string/list/ref, JSON event framing |
| `Shared/EpicGames.Core/BinaryArchiveWriter.cs` | `c1980b6d46dfdd3c807bba41103967e92f2b60f53cd17200f14e7fa6678c0ea4` | write primitives and global object identity index |
| `Shared/EpicGames.Core/BinaryArchive.cs` | `c52d046dc7687d372cf4b463890c84532e0f6481f0ed226c6efb4e463f63d8a2` | archive context, not reflection invoked |
| `Shared/EpicGames.Core/FileReference.cs` | `f6d7884445f84ebdb51503a217d6db1122bf65ab3ce49daa1db5173d8cf92404` | 981–1018 file path string |
| `Shared/EpicGames.Core/DirectoryReference.cs` | `ffce5228c3b186a7360a8e93b8b167fef25a8588b3c5cbcc8bf72d8a5efebfb2` | 508–531 dir path string |
| `Shared/EpicGames.Core/FileSystemReference.cs` | `22e84e04d1f67692e279229fbce42618fd6d4f22ff0189ee4e88c4211e03e86f` | 195–259 complete fragment ContainsName |
| `Shared/EpicGames.Core/UHTTypes.cs` | `8861e1a7464ee15ac507e9ed2cabf8dfb6bfd2d41d1adde2ce9bd472e6a595fb` | UHTTargetSettings 140–158 |
| `Shared/EpicGames.Core/Logging/LogEvent.cs` | `304bbe340c46d14237a61ade5e7a7e0f9cb534f7e2090841a7f44c0d6254f8c0` | 267–351 JSON log record |
| `Shared/EpicGames.Build/System/DirectoryItem.cs` | `e76ca652d41de1d5649dc3c429f82d9cab8db88953f167ab273ddcb3bca87af9` | 436–481 indexed directory and compact directory reference |
| `Shared/EpicGames.Build/System/FileItem.cs` | `a67dca97d0730cb7cbaa08ca8dd3656393c3f3644c0f3af0bc2035a954958d74` | 309–375 indexed file and alternative compact file codec |
| `UnrealBuildTool/Configuration/Ini/ConfigValueTracker.cs` | `8f703e50928d9df103cd744868c20526c74c6d3b12c8648e97b2f17ff25e2571` | ConfigDependencyKey, 51 actual config records |
| `UnrealBuildTool/Configuration/UEBuildTarget.cs` | `e1e1aa973fd160251c56b31b66d87aac6576c383be46ee0b25a6ccde05183867` | 370–399 platform string |
| `UnrealBuildTool/Configuration/Descriptors/TargetInfo.cs` | `76620f764da48efa89dd2413da8c299327b047e483dc0b6fc2825f7a64902691` | target descriptor grammar; actual prebuild count0 |
| `UnrealBuildTool/System/TargetMakefile.cs` | `4c79d251d26960b9612e4be0326eed8eea33429ce56219f7320b0db47d4c4487` | v37, header, fields, footer, source file records |
| `UnrealBuildTool/System/CppRootPaths.cs` | `e17be2077289fbe138347b3b1adb2de53260f9dffcc208c04d55eec46a302576` | 80–140 names, indexed dirs, extra VFS roots, bool |
| `UnrealBuildTool/System/UHTExecution.cs` | `872325fbab18e0d7ff347569162b69c5fd91571f12481f13b2018e4c2881b48b` | 87–335 actual UHT module and header records |
| `UnrealBuildTool/Actions/ActionSerializer.cs` | `f2cac4d53ba87b6eb8ab4921b138694d802637ba6001520ad393bc17c5413481` | shared index for serializer type names |
| `UnrealBuildTool/Actions/Action.cs` | `900060320e46cba7ba1ce783a3669245859ceb06016a673193c597b6abeb7edc` | default and outer template empty guard sets |
| `UnrealBuildTool/Platform/Windows/VCCompileAction.cs` | `d18ba1b42b5681f0d3219edb17152e316c5e97c771cfeb3343e4c393e2a5a96a` | 417–506 body, 254–342 guard field projection |
| `UnrealBuildTool/Platform/Windows/VCSpecificFileAction.cs` | `813963ac4375bde203d2a68e4f3ce53e7b045d961fcc7ceaee0650852af6f287` | first missing serializer resolved, nested VC body |
| `UnrealBuildTool/Actions/ActionGraph.cs` | `6d59cba99a87d17b33485a1a183525cb0c14f20550c068cff2f9339fadf57ff7` | 289–377 complete old guard failure set |
| `UnrealBuildTool/Modes/BuildMode.cs` | `ce590c3cafd3a2e039f966ec0a75b372ba98d5e699a6bda64a896be8c7531a96` | 437–481 guard over makefile Actions before scheduling |

Reader A: LE i32/i64/u32/u8/double; byte bool 0/1; signed i32 byte-length string UTF-8 strict (-1 null); array/list/dictionary count int32 (-1 null). Same global reference table for FileItem/DirectoryItem/serializer type; int32 -1 null, next consecutive index defines one new UTF-8 path/type string, lower index must already exist and match expected kind. ReadFileItem actual codec full path string in indexed record; ReadCompactDirectoryReference uses DirectoryItem's same table. Alternative compact file codec (dir ref + name) defined in FileItem.cs but not used in traversed field order. No reference executed. Counts bounded; no skipping on unknown type. LogEvent: length-prefixed UTF-8 JSON, 46,673 records validated as JSON values, bytes retained exactly (not semantic JSON canonicalization). Environment 72 string pairs structurally consumed but never emitted. Reader A re-emitted primitive bytes and exact validated JSON payload bytes; output equality/hash checked. Byte-level framing/primitive round-trip, not reconstruction of actual UBT objects.

Reader B: independent table-driven primitive reader with struct.unpack_from/declarative field sequences, separate typed reference table, offset/EOF and actual failure set assertions; independently measures UTF16LE bytes/2, records all explicit graph path IDs and output membership. No raw environment/config values or executable action args published. Both readers used only immutable archive and old log as data; Python 3.11 isolated -I -B stdin, no UE/UBT loaded or actions run.

### Exact grammar used (review recipe)

I=int32, U=uint32, Q=int64, B=byte, b=bool, D=double, s=string, F=indexed file, R=indexed directory, S=indexed serializer-name string; [x]=count-prefixed sequence, dictionaries count-prefixed pairs, null count -1. RootPaths=[(I,s)],[(I,R)],[(s,R)],b. TargetInfo=s,s,s,[s],s,[s],s. ConfigDependencyKey/value=I,s,s,s,s,[s]. JSON log=i32 byte-length + exact UTF-8 JSON. TargetMakefile field order in §3. ModuleSourceInfo=F,I; UHTModuleInfo=s,s,[R],[s],[s],s,s,[F],[F],[F],[F],s,R,I,b,[s],s,I,b,s,s,s,[s],[s],b,b,b,b; UHTModuleHeaderInfo=R,[F],b; UHTTargetSettings=s,b,b. VProject branch false, no VNIModules bytes.

- VCCompileActionSerializer: S then I,B,F,I,s,s, thirteen F fields in order source/object/assembly/preprocessed/analyze/experimental/deps/interface/timing/rsp/createpch/usingpch/pchheader; [F] additional RSP,[R] includes,[R] system includes,[s] defines,[F] force includes,[s] args,b×6,s architecture,b×2,D,U,[F] additional prereqs,[F] additional products,[F] deletes,RootPaths. Guard projection exact VCCompileAction.cs 254–327: pre=rsp/source/usingpch nonnull, additional RSP, force includes, additional pre; prod=object/assembly/preprocessed/analyze/experimental/deps/timing/createpch nonnull + additional products. interface/PCH through-header retained as additional path data, not guard product. Command from compiler exe (or cl-filter predicate), workdir Engine/Source. ForceClFilter initializer false, no serialized flag.
- VcSpecificFileActionSerializer: S then R source dir,R output dir,b preprocess,b assembly,nested VC body (no extra serializer token). Actual records9–10 are templates. Outer derives Action and base(ActionType.Compile) initializes pre/prod/delete empty; deserializer does not populate them. Therefore historical guard outer sets empty, nested base paths separately inventoried, not counted as actual guard. CreateAction never called. Specific-file transformations need separate equivalence proof; no SingleFile generated.
- DefaultActionSerializer: S then B,B,s workdir,s cmd,s args,[s] rsp contents,s version,s description,s status,b×11,[F] pre,[F] prod,[F] delete,RootPaths,F dependency list,b,b,D,U. No reflection/constructor. Raw serialized argument strings consumed and hashed, not executed or emitted; relative/bare tokens and generated argument semantics separate proof.
- First actual reader stopped at new serializer VcSpecificFileActionSerializer record index9 offset7499584, after type record to7499622. 9 complete action records, matching re-encoded prefix. Read and pinned missing source exact, resolved grammar. First shell quoting attempt PID20408 failed before Python execution (exit1); first partial decoder PID19100 printed explicit BLOCKED (wrapper exit0 did not propagate Python exit2; not success). Corrected full Reader A PID12304 exit0. Reader B initial PID13024 consumed full bytes but stopped on incorrect hard-coded section index assertion (logEvents was index20, actions21); corrected assertion by field name only. Final Reader B PID8208 exit0, 136 output lines complete (CHECK,115 PATH,19 ACT,END). Read-only diagnostics, not build attempts. No retry of original R03.

## 3. Complete byte and record coverage

| Metric | Actual |
|---|---:|
| Archive bytes / consumed A / consumed B | 11,660,969 / 11,660,969 / 11,660,969 |
| Unexplained/trailing bytes | 0 |
| A round-trip SHA256 | `d302bbc4e985826db5e7f8d991df24a1c0da500657777c5e3200ada543123ef0` |
| Object definitions / ref tokens | 22118 / 41443 |
| Serialized action records | 19 |
| VCCompileAction / VcSpecificFileAction / DefaultAction | 13 / 2 / 4 |
| Kind compile (includes 2 templates + resource) / link / WriteMetadata | 16 / 2 / 1 |
| Typed file / directory new definitions | 18,885 / 3,230 |
| Actual absolute FileItem / DirectoryItem unique paths (Reader B) | 18885 / 3230 |
| Nonabsolute typed paths | 0 |
| Guard distinct paths | 103 |
| Explicit action path table incl templates, command/working/root/delete | 115 |

| Reference kind | Tokens | New | Existing | Null |
|---|---:|---:|---:|---:|
| serializer | 19 | 3 | 16 | 0 |
| file | 35443 | 18885 | 16450 | 108 |
| dir | 5981 | 3230 | 2751 | 0 |

All indices valid and kind-correct. Counts A/B equal, section offsets contiguous and close exactly at EOF, action offsets contiguous from first record at7450754 to7523163. Byte coverage independently checked against actual section table and record boundary counts in JS; path lengths independently compared (JS UTF-16 String.length vs Python UTF-16LE bytes/2) for all 115 explicit path-table rows. No unknown record in this exact archive. Both readers authored by this owner, not independent human/Tester acceptance.

### Actual byte spans [start,end), list counts (-1/null distinguished)

| Section | start | end exclusive | records |
|---|---:|---:|---:|
| version | 0 | 4 | scalar/null |
| vproject | 4 | 5 | scalar/null |
| created | 5 | 13 | scalar/null |
| diagnostics | 13 | 547 | 4 |
| externalMetadata | 547 | 628 | scalar/null |
| executable | 628 | 697 | scalar/null |
| receipt | 697 | 863 | scalar/null |
| intermediate | 863 | 1048 | scalar/null |
| intermediateNoArch | 1048 | 1229 | scalar/null |
| targetType | 1229 | 1233 | scalar/null |
| test | 1233 | 1234 | scalar/null |
| config | 1234 | 12629 | 51 |
| deploy | 12629 | 12630 | scalar/null |
| ubtPlugins | 12630 | 12766 | 1 |
| enabledUbt | 12766 | 12770 | 0 |
| enabledUht | 12770 | 12774 | 0 |
| additionalArgs | 12774 | 12969 | 1 |
| uhtArgs | 12969 | 12973 | scalar/null |
| prebuildScripts | 12973 | 12977 | 0 |
| prebuildTargets | 12977 | 12981 | 0 |
| logEvents | 12981 | 7450750 | 46673 |
| actions | 7450750 | 7523163 | 19 |
| environment | 7523163 | 7528576 | 72 |
| output | 7528576 | 7528596 | 4 |
| moduleOutput | 7528596 | 7528632 | 1 |
| hotReload | 7528632 | 7528636 | 0 |
| sourceDirs | 7528636 | 7528644 | 1 |
| directorySource | 7528644 | 7529071 | 3 |
| headers | 7529071 | 7530379 | 6 |
| working | 7530379 | 7530419 | 9 |
| candidates | 7530419 | 7530435 | 3 |
| uhtModules | 7530435 | 11191866 | 1501 |
| uhtModuleHeaders | 11191866 | 11267111 | 1501 |
| uhtSettings | 11267111 | 11267124 | scalar/null |
| plugins | 11267124 | 11360536 | 903 |
| external | 11360536 | 11657344 | 3320 |
| internal | 11657344 | 11660466 | 56 |
| sdk | 11660466 | 11660723 | 8 |
| ubaDisallowed | 11660723 | 11660727 | 0 |
| ubaCross | 11660727 | 11660867 | 1 |
| ubaHashes | 11660867 | 11660961 | 3 |
| memory | 11660961 | 11660969 | scalar/null |

## 4. Exact historical path-guard replay and measured subset

Archived ActionGraph.CheckPathLengths predicate applies to pre/prod of all archived actions (outer specific templates empty); failure threshold >=260, exception complete path fragments Intermediate and H per FileSystemReference.ContainsName, not a substring test. A and B independently reproduce set equality with all four actual logged failures, no extras/missing. JS independently reconstructs same exact four from path table and graph membership, checks old/new lengths, graph count. Prior log wording longer than260 is misleading: >=260 in actual source.

| Exact path (relative to T) | original | new |
|---|---:|---:|
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.dep.json` | 260 | 226 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.dep.json` | 260 | 226 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.rsp` | 261 | 227 |
| `package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib.rsp` | 261 | 227 |

- Historical guard old max261, remapped max227, unchanged external guard max138 (GameplayDebugger .lib). 0/103 remapped guard paths exceed239. Margin32 relative259 **only for archived guard set**.
- Reader B complete typed reference table: 18,885 unique file values, remapped max227, over239=0; 3,230 unique dir values, remapped max189, over239=0. All typed values absolute strings, not physical canonicalization or evidence of current existence. No assumption all archive path strings are typed refs. Hash of sorted unique original values (ordered descending remapped UTF-16 length, lexical tie; JSON ensure_ascii=True default separators): guard `9f87214eccbd5327f22defdc38be19ef6b8549cf49235e9a5742f6800b292eba`, files `11d6d606fdc58e71cf70cc2e354279f84ab3bbfd232f445f28e16a47bc6df3d1`, dirs `8a4cc1a9b157a92655bd7c916c79ece9b169dca418137c5fa96d943a427b23f7`. Full explicit path table below; aggregate hashes/counts for larger typed refs permit independent review without reproducing environment values or entire engine tree.
- OutputItems (4) and module output mapping exactly decoded; each target output has a producer in explicit non-template graph. Derived producer-to-consumer membership: 17 distinct (producer,consumer,path ID) triples, not actual execution order or action count from prior successful 9-action build.
  - path ID 106, `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` -> producer action 16.
  - path ID 76, `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.dll` -> producer action 17.
  - path ID 19, `T\package\HostProject\Binaries\Win64\UnrealEditor.target` -> producer action 18.
  - path ID 78, `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor.modules` -> producer action 18.
ModuleOutput GP020Measurement: `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib`, `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.dll`.

### Actual serialized action inventory
IDs zero-based. P=prereq, O=produced, D=delete, roots=serialized named/extra local roots mapped to path IDs. For templates P/O/D/cmd/wd/root fields below describe nested VC prototype, outer guard P/O/D empty; outer directory IDs and flags separate. Other rows exact pre/prod projection. Explicit include-dir and all other direct VC FileItems consumed and part of typed reference table; per-record additional-field unique count/hash/max given separately. Embedded raw args only count/digest; no claim resolved nested/implicit paths.

| # | serializer / kind | byte span | label | P / O / D counts | command / wd path ID |
|---:|---|---|---|---|---|
| 0 | VCCompile / 3 | 7450754–7453566 | SharedPCH.Core.Cpp20.cpp | 2/4/0 | 113/14 |
| 1 | VCCompile / 3 | 7453566–7455384 | SharedPCH.Core.RTTI.Cpp20.cpp | 2/4/0 | 113/14 |
| 2 | VCCompile / 3 | 7455384–7457926 | SharedPCH.CoreUObject.Cpp20.cpp | 2/4/0 | 113/14 |
| 3 | VCCompile / 3 | 7457926–7459874 | SharedPCH.CoreUObject.RTTI.Cpp20.cpp | 2/4/0 | 113/14 |
| 4 | VCCompile / 3 | 7459874–7463161 | SharedPCH.Slate.Cpp20.cpp | 2/4/0 | 113/14 |
| 5 | VCCompile / 3 | 7463161–7490269 | SharedPCH.Engine.Cpp20.cpp | 2/4/0 | 113/14 |
| 6 | VCCompile / 3 | 7490269–7493367 | SharedPCH.Engine.RTTI.Cpp20.cpp | 2/4/0 | 113/14 |
| 7 | VCCompile / 3 | 7493367–7496458 | SharedPCH.UnrealEd.Cpp20.cpp | 2/4/0 | 113/14 |
| 8 | VCCompile / 3 | 7496458–7499584 | SharedPCH.UnrealEd.RTTI.Cpp20.cpp | 2/4/0 | 113/14 |
| 9 | VcSpecificFile / 3 template | 7499584–7501015 | (prototype) | 2/0/0 | 113/14 |
| 10 | VcSpecificFile / 3 template | 7501015–7501502 | (prototype) | 2/0/0 | 113/14 |
| 11 | VCCompile / 3 | 7501502–7503817 | Module.GP020Measurement.cpp | 9/3/0 | 113/14 |
| 12 | VCCompile / 3 | 7503817–7505330 | GP020MeasurementLibrary.cpp | 6/3/0 | 113/14 |
| 13 | VCCompile / 3 | 7505330–7506838 | GP020MeasurementModule.cpp | 6/3/0 | 113/14 |
| 14 | VCCompile / 3 | 7506838–7508341 | GP020NativeClockProbe.cpp | 6/3/0 | 113/14 |
| 15 | Default / 3 | 7508341–7512695 | Default.rc2 | 6/1/0 | 1/14 |
| 16 | Default / 6 | 7512695–7515563 | UnrealEditor-GP020Measurement.lib | 6/1/1 | 114/14 |
| 17 | Default / 6 | 7515563–7521879 | UnrealEditor-GP020Measurement.dll | 14/2/1 | 114/14 |
| 18 | Default / 7 | 7521879–7523163 | UnrealEditor.target | 4/2/0 | 3/14 |

Exact data-only per-record projection (JSON; path IDs below; extra is subset stats, not complete implicit paths, argumentDigest hashes decoded strings as JSON, never execute):
```json
{"i":0,"k":"VCCompileActionSerializer","kind":3,"start":7450754,"end":7453566,"label":"SharedPCH.Core.Cpp20.cpp","template":false,"pre":[35,32],"prod":[34,37,33,36],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":19,"max":[184,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Core\\SharedPCH.Core.Cpp20.h.dep.json"],"over239":0,"sha":"0e7cc88dccccb658646cfb73baae2c2379db98d9ff6f619f125687416cb5d6dd"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":1,"k":"VCCompileActionSerializer","kind":3,"start":7453566,"end":7455384,"label":"SharedPCH.Core.RTTI.Cpp20.cpp","template":false,"pre":[41,38],"prod":[40,43,39,42],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":19,"max":[189,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Core\\SharedPCH.Core.RTTI.Cpp20.h.dep.json"],"over239":0,"sha":"683dc6e04e63192ae87c4cb7a175d21650a278aa69952932892ead0723bc34b9"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":2,"k":"VCCompileActionSerializer","kind":3,"start":7455384,"end":7457926,"label":"SharedPCH.CoreUObject.Cpp20.cpp","template":false,"pre":[23,20],"prod":[22,25,21,24],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":27,"max":[198,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\CoreUObject\\SharedPCH.CoreUObject.Cpp20.h.dep.json"],"over239":0,"sha":"606d7453b06c4b240a60eae76126fb3f5131bcd9531f9e6a3424ce7a22e8c8d8"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":3,"k":"VCCompileActionSerializer","kind":3,"start":7457926,"end":7459874,"label":"SharedPCH.CoreUObject.RTTI.Cpp20.cpp","template":false,"pre":[29,26],"prod":[28,31,27,30],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":27,"max":[203,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\CoreUObject\\SharedPCH.CoreUObject.RTTI.Cpp20.h.dep.json"],"over239":0,"sha":"ca29d3702cd65961b02d41b5babfcd526d966d728b1146b3f6843287707bbc95"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":4,"k":"VCCompileActionSerializer","kind":3,"start":7459874,"end":7463161,"label":"SharedPCH.Slate.Cpp20.cpp","template":false,"pre":[59,56],"prod":[58,61,57,60],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":45,"max":[186,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Slate\\SharedPCH.Slate.Cpp20.h.dep.json"],"over239":0,"sha":"6f936a8905e2fb51f08816a75d923bdf34d232696ccb1652f202c1ef8763e199"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":5,"k":"VCCompileActionSerializer","kind":3,"start":7463161,"end":7490269,"label":"SharedPCH.Engine.Cpp20.cpp","template":false,"pre":[47,44],"prod":[46,49,45,48],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":332,"max":[188,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Engine\\SharedPCH.Engine.Cpp20.h.dep.json"],"over239":0,"sha":"32f26685fa249d80390b065f0d234546620173eab2ffa2b70e7086507b2bce3a"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":6,"k":"VCCompileActionSerializer","kind":3,"start":7490269,"end":7493367,"label":"SharedPCH.Engine.RTTI.Cpp20.cpp","template":false,"pre":[53,50],"prod":[52,55,51,54],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":332,"max":[193,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\Engine\\SharedPCH.Engine.RTTI.Cpp20.h.dep.json"],"over239":0,"sha":"b99675cb176d44ccccd396c13bbfd380457d1313857c0de5b919e216aa0507a2"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":7,"k":"VCCompileActionSerializer","kind":3,"start":7493367,"end":7496458,"label":"SharedPCH.UnrealEd.Cpp20.cpp","template":false,"pre":[67,63],"prod":[66,69,65,68],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":332,"max":[192,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\UnrealEd\\SharedPCH.UnrealEd.Cpp20.h.dep.json"],"over239":0,"sha":"b81d4a01476eba99923f4b904fda4b0c066dcec41b77dffc574bb9b3cd706403"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":8,"k":"VCCompileActionSerializer","kind":3,"start":7496458,"end":7499584,"label":"SharedPCH.UnrealEd.RTTI.Cpp20.cpp","template":false,"pre":[73,70],"prod":[72,75,71,74],"delete":[],"cmd":113,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":332,"max":[197,"T\\package\\HostProject\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\UnrealEd\\SharedPCH.UnrealEd.RTTI.Cpp20.h.dep.json"],"over239":0,"sha":"e2c593e7e34ad13c95fc0d9a817e12017cc4a722a1d95fe18989d6705f0853d2"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":9,"k":"VcSpecificFileActionSerializer","kind":3,"start":7499584,"end":7501015,"label":"","template":true,"pre":[86,85],"prod":[],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":[79,82,0,0],"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":5,"argumentDigest":"ad0519a683286fc9102435af6720c8fd73729abbc0324e1c895b4d94ef1eb49e"}
{"i":10,"k":"VcSpecificFileActionSerializer","kind":3,"start":7501015,"end":7501502,"label":"","template":true,"pre":[86,85],"prod":[],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":[108,82,0,0],"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":5,"argumentDigest":"ad0519a683286fc9102435af6720c8fd73729abbc0324e1c895b4d94ef1eb49e"}
{"i":11,"k":"VCCompileActionSerializer","kind":3,"start":7501502,"end":7503817,"label":"Module.GP020Measurement.cpp","template":false,"pre":[102,99,68,86,64,85,80,81,104],"prod":[101,103,100],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":7,"max":[226,"T\\package\\HostProject\\Plugins\\GP020Measurement\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\GP020Measurement\\Module.GP020Measurement.cpp.dep.json"],"over239":0,"sha":"be94932b9aaa46ff2aeec41110326b4bcff6831ce4b9003f89d00f4596514fb9"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":12,"k":"VCCompileActionSerializer","kind":3,"start":7503817,"end":7505330,"label":"GP020MeasurementLibrary.cpp","template":false,"pre":[89,109,68,86,64,85],"prod":[88,90,87],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":7,"max":[226,"T\\package\\HostProject\\Plugins\\GP020Measurement\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\GP020Measurement\\GP020MeasurementLibrary.cpp.dep.json"],"over239":0,"sha":"0c6619bafa25e7be6c66bbc464e5ae2b88c3c776320f570a66791a51073ada7f"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":13,"k":"VCCompileActionSerializer","kind":3,"start":7505330,"end":7506838,"label":"GP020MeasurementModule.cpp","template":false,"pre":[93,110,68,86,64,85],"prod":[92,94,91],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":7,"max":[225,"T\\package\\HostProject\\Plugins\\GP020Measurement\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\GP020Measurement\\GP020MeasurementModule.cpp.dep.json"],"over239":0,"sha":"4280e49bd81d032a5c08fb53c16603000c58c4a280ce11cdc10a660b0115f9e9"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":14,"k":"VCCompileActionSerializer","kind":3,"start":7506838,"end":7508341,"label":"GP020NativeClockProbe.cpp","template":false,"pre":[97,111,68,86,64,85],"prod":[96,98,95],"delete":[],"cmd":113,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":7,"max":[224,"T\\package\\HostProject\\Plugins\\GP020Measurement\\Intermediate\\Build\\Win64\\x64\\UnrealEditor\\Development\\GP020Measurement\\GP020NativeClockProbe.cpp.dep.json"],"over239":0,"sha":"b5b6a94c3e7131cfeedf3afcdc22c7849107a9703539ca17c42a83e8bb1feaf8"},"argumentCount":0,"argumentDigest":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"}
{"i":15,"k":"DefaultActionSerializer","kind":3,"start":7508341,"end":7512695,"label":"Default.rc2","template":false,"pre":[5,6,15,16,17,84],"prod":[83],"delete":[],"cmd":1,"wd":14,"root":[[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":1,"argumentDigest":"8538c219faea4de65ade5052d16b2657aa3c1061433000a57d512f78a19a29f2"}
{"i":16,"k":"DefaultActionSerializer","kind":6,"start":7512695,"end":7515563,"label":"UnrealEditor-GP020Measurement.lib","template":false,"pre":[66,88,92,96,101,107],"prod":[106],"delete":[106],"cmd":114,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":16,"argumentDigest":"53540c25b4da5b1b0476a0844b555b8b7684d2bca4f7e339b653e8656b7f4e2f"}
{"i":17,"k":"DefaultActionSerializer","kind":6,"start":7515563,"end":7521879,"label":"UnrealEditor-GP020Measurement.dll","template":false,"pre":[7,8,9,10,11,12,13,66,83,88,92,96,101,105],"prod":[76,77],"delete":[77],"cmd":114,"wd":14,"root":[[0,18],[1,2],[2,112],[4,0]],"outer":null,"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":80,"argumentDigest":"a12d8b0bbd882a998bda0981295144c0580fe02c1ca703bf534bf0c25510a426"}
{"i":18,"k":"DefaultActionSerializer","kind":7,"start":7521879,"end":7523163,"label":"UnrealEditor.target","template":false,"pre":[4,62,76,106],"prod":[19,78],"delete":[],"cmd":3,"wd":14,"root":[],"outer":null,"extra":{"count":0,"max":null,"over239":0,"sha":"4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945"},"argumentCount":1,"argumentDigest":"2298dfb7ce435b7be605bd865af0052434c6beeeb71cc60910398aac42bbd997"}
```

Producer/consumer triples (producer,consumer,path ID):
```text
7:11:68
7:12:68
7:13:68
7:14:68
7:16:66
12:16:88
13:16:92
14:16:96
11:16:101
7:17:66
15:17:83
12:17:88
13:17:92
14:17:96
11:17:101
17:18:76
16:18:106
```

### Explicit path table (115 distinct strings)
T/E notation defined §1, expand before measuring. No on-host aliases. Original and remapped length independently checked for every row.

| ID | archived full path or T/E relative | old UTF-16 | remapped UTF-16 |
|---:|---|---:|---:|
| 0 | `C:\Program Files (x86)\Windows Kits\10` | 38 | 38 |
| 1 | `C:\Program Files (x86)\Windows Kits\10\bin\10.0.22621.0\x64\rc.exe` | 66 | 66 |
| 2 | `D:\0 Sirro\UE 5.8.1\UE_5.8` | 26 | 26 |
| 3 | `E\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe` | 84 | 84 |
| 4 | `E\Binaries\Win64\UnrealEditor.version` | 69 | 69 |
| 5 | `E\Build\Windows\Resources\Default.ico` | 69 | 69 |
| 6 | `E\Build\Windows\Resources\Default.rc2` | 69 | 69 |
| 7 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\Chaos\UnrealEditor-Chaos.lib` | 116 | 116 |
| 8 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\UnrealEditor-CoreUObject.lib` | 128 | 128 |
| 9 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\UnrealEditor-Core.lib` | 114 | 114 |
| 10 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\UnrealEditor-Engine.lib` | 118 | 118 |
| 11 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\GameplayDebugger\UnrealEditor-GameplayDebugger.lib` | 138 | 138 |
| 12 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\Json\UnrealEditor-Json.lib` | 114 | 114 |
| 13 | `E\Intermediate\Build\Win64\x64\UnrealEditor\Development\PhysicsCore\UnrealEditor-PhysicsCore.lib` | 128 | 128 |
| 14 | `E\Source` | 40 | 40 |
| 15 | `E\Source\Runtime\Core\Public\HAL\PreprocessorHelpers.h` | 86 | 86 |
| 16 | `E\Source\Runtime\Launch\Resources\Version.h` | 75 | 75 |
| 17 | `E\Source\Runtime\Launch\Resources\Windows\resource.h` | 84 | 84 |
| 18 | `T\package\HostProject` | 127 | 93 |
| 19 | `T\package\HostProject\Binaries\Win64\UnrealEditor.target` | 162 | 128 |
| 20 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.cpp` | 225 | 191 |
| 21 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.dep.json` | 232 | 198 |
| 22 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.obj` | 227 | 193 |
| 23 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.obj.rsp` | 231 | 197 |
| 24 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.pch` | 227 | 193 |
| 25 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.Cpp20.h.sarif` | 229 | 195 |
| 26 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.cpp` | 230 | 196 |
| 27 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.dep.json` | 237 | 203 |
| 28 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.obj` | 232 | 198 |
| 29 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.obj.rsp` | 236 | 202 |
| 30 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.pch` | 232 | 198 |
| 31 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\CoreUObject\SharedPCH.CoreUObject.RTTI.Cpp20.h.sarif` | 234 | 200 |
| 32 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.cpp` | 211 | 177 |
| 33 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.dep.json` | 218 | 184 |
| 34 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.obj` | 213 | 179 |
| 35 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.obj.rsp` | 217 | 183 |
| 36 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.pch` | 213 | 179 |
| 37 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.Cpp20.h.sarif` | 215 | 181 |
| 38 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.cpp` | 216 | 182 |
| 39 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.dep.json` | 223 | 189 |
| 40 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.obj` | 218 | 184 |
| 41 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.obj.rsp` | 222 | 188 |
| 42 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.pch` | 218 | 184 |
| 43 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Core\SharedPCH.Core.RTTI.Cpp20.h.sarif` | 220 | 186 |
| 44 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.cpp` | 215 | 181 |
| 45 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.dep.json` | 222 | 188 |
| 46 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.obj` | 217 | 183 |
| 47 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.obj.rsp` | 221 | 187 |
| 48 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.pch` | 217 | 183 |
| 49 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.Cpp20.h.sarif` | 219 | 185 |
| 50 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.cpp` | 220 | 186 |
| 51 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.dep.json` | 227 | 193 |
| 52 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.obj` | 222 | 188 |
| 53 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.obj.rsp` | 226 | 192 |
| 54 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.pch` | 222 | 188 |
| 55 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Engine\SharedPCH.Engine.RTTI.Cpp20.h.sarif` | 224 | 190 |
| 56 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.cpp` | 213 | 179 |
| 57 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.dep.json` | 220 | 186 |
| 58 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.obj` | 215 | 181 |
| 59 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.obj.rsp` | 219 | 185 |
| 60 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.pch` | 215 | 181 |
| 61 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\Slate\SharedPCH.Slate.Cpp20.h.sarif` | 217 | 183 |
| 62 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\TargetMetadata.json` | 201 | 167 |
| 63 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.cpp` | 219 | 185 |
| 64 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h` | 217 | 183 |
| 65 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.dep.json` | 226 | 192 |
| 66 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.obj` | 221 | 187 |
| 67 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.obj.rsp` | 225 | 191 |
| 68 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.pch` | 221 | 187 |
| 69 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.Cpp20.h.sarif` | 223 | 189 |
| 70 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.cpp` | 224 | 190 |
| 71 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.dep.json` | 231 | 197 |
| 72 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.obj` | 226 | 192 |
| 73 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.obj.rsp` | 230 | 196 |
| 74 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.pch` | 226 | 192 |
| 75 | `T\package\HostProject\Intermediate\Build\Win64\x64\UnrealEditor\Development\UnrealEd\SharedPCH.UnrealEd.RTTI.Cpp20.h.sarif` | 228 | 194 |
| 76 | `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.dll` | 201 | 167 |
| 77 | `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor-GP020Measurement.pdb` | 201 | 167 |
| 78 | `T\package\HostProject\Plugins\GP020Measurement\Binaries\Win64\UnrealEditor.modules` | 188 | 154 |
| 79 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT` | 215 | 181 |
| 80 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020Measurement.init.gen.cpp` | 245 | 211 |
| 81 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\UnrealEditor\Inc\GP020Measurement\UHT\GP020MeasurementLibrary.gen.cpp` | 247 | 213 |
| 82 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement` | 223 | 189 |
| 83 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Default.rc2.res` | 239 | 205 |
| 84 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Default.rc2.res.rsp` | 243 | 209 |
| 85 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Definitions.GP020Measurement.h` | 254 | 220 |
| 86 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020Measurement.Shared.rsp` | 251 | 217 |
| 87 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.dep.json` | 260 | 226 |
| 88 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.obj` | 255 | 221 |
| 89 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.obj.rsp` | 259 | 225 |
| 90 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementLibrary.cpp.sarif` | 257 | 223 |
| 91 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.dep.json` | 259 | 225 |
| 92 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.obj` | 254 | 220 |
| 93 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.obj.rsp` | 258 | 224 |
| 94 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020MeasurementModule.cpp.sarif` | 256 | 222 |
| 95 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.dep.json` | 258 | 224 |
| 96 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.obj` | 253 | 219 |
| 97 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.obj.rsp` | 257 | 223 |
| 98 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\GP020NativeClockProbe.cpp.sarif` | 255 | 221 |
| 99 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp` | 251 | 217 |
| 100 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.dep.json` | 260 | 226 |
| 101 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.obj` | 255 | 221 |
| 102 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.obj.rsp` | 259 | 225 |
| 103 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\Module.GP020Measurement.cpp.sarif` | 257 | 223 |
| 104 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\PerModuleInline.gen.cpp` | 247 | 213 |
| 105 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.dll.rsp` | 261 | 227 |
| 106 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib` | 257 | 223 |
| 107 | `T\package\HostProject\Plugins\GP020Measurement\Intermediate\Build\Win64\x64\UnrealEditor\Development\GP020Measurement\UnrealEditor-GP020Measurement.lib.rsp` | 261 | 227 |
| 108 | `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement` | 176 | 142 |
| 109 | `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020MeasurementLibrary.cpp` | 212 | 178 |
| 110 | `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020MeasurementModule.cpp` | 211 | 177 |
| 111 | `T\package\HostProject\Plugins\GP020Measurement\Source\GP020Measurement\Private\GP020NativeClockProbe.cpp` | 210 | 176 |
| 112 | `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207` | 46 | 46 |
| 113 | `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe` | 69 | 69 |
| 114 | `D:\Sirro\Programy\VS\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\link.exe` | 71 | 71 |

## 5. Remaining DEC030 gate — explicitly BLOCKED

Archive section A achieved scoped record framing/byte/ref/action closure and output producer reconstruction; historical guard B replay PASS_SCOPED. **Not complete global path-family proof.** Remaining: independently review parser and schema/record counts, especially template handling and argument construction; prove future exact pristine source/toolchain/config/working set and graph equivalence under physical root substitution, no post-serialization graph transformations or additional path families missed. Need close all non-graph/derived paths: nested/relative/bare RSP and implicit library/include resolution, generated UHT bases + all exact generated filename suffixes, UAT copy/filter/package and staging, PCH/unity/resource/metadata, compiler/linker implicit products/temp/cache/UBA/Trace.uba and evidence/log paths. Typed refs and archive string values are different sets. 227 is an archive subset max; CP15 conditional232 is another subset; neither is global Lmax. No fresh actual physical absence, alias/canonical path or host resource check now. Independent B0 global maximum ≤239 with margin20 still unproven, unknown family = BLOCKED. No use of saved actions, UBT -SkipBuild, action-generation experiment or old incomplete package; preserve all old evidence and protected baseline/restore. Future only data-only closure and independent technical review, no new queue/Tester activation until complete proof separately accepted.

**Current disposition:** B0_PATH_BUDGET_BLOCKED / B1_NOT_RUN / NOT_READY_TO_QUEUE / NO_SLOT. RIG expected build=null/runtimeReady=false; original R03 failure and independent restore preserved, R04/DEC028/B039/H03 untouched. No user action required. CONTINUE_REQUIRED for remaining non-graph and equivalence proof; no requirement to repeat already verified archive decoding except independent review. This document-only CP16 completes this bounded assignment.
