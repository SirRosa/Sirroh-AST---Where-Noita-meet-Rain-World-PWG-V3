# GP020-P3-FRESH-OBJECT-LINK-08 — BUILD_PASS / RUNTIME_IN_PROGRESS (interim checkpoint)
Owner P3, D13 integration unchanged. One changed-method normal build; no code change from D13 exact 107 pre/post pins, no whole-project clone, no cleaning project, no original/backup, H4/auth or D13 branch writes. User granted exclusive slot after RIG CP34, verified local CP33-JOINT-RUNTIME-21 receipt RESTORED_SLOT_RELEASED 10:37:52.148378+01:00, processes0. User short SHA543d0a6e was not resolvable by GitHub commit endpoint (422); actual local receipt read directly. Fresh census0 prior to staging/build.

## Build evidence
Same D13 cumulative patch cb015729963a25b8dcd38889dc5aa6aeb146518cb88c22076c39ab7c67f78732, proof c9b1a784055e0d812aa4ef1068c119b5fce694773558d95b992a899a74667cc4, 107/107 exact pre/post bytes+blob+SHA, nine game sources. Overlay108 including B045 asset, 18 existing +90 absent; 12 output trees temporarily protected by same proven rename+working-copy transaction (not project clone), 20 protected, 2 saves. §28 free96940101632, predicted three-trial peak35717502978, remaining61222598654 B >20GiB. Only changed method: move exactly two stale object files to owned Invalidated outside active Intermediate, keep original in rollback tree, touch their staged source timestamps with same SHA. Fresh mtime and new objects proven, not inferred from link.
| Source | Pre/post identical content SHA256 from D13 layer (post) | Old obj | New obj |
|---|---|---|---|
| CombatBodySolver.cpp | d993b0bbd043c63b08493c595a9ad59e9e0506ff75719b27a193939d920d5fea | cf743cf056dceeed8f7feeeaa3d451b95f54ee91e27aecc7cf521a4d6cb9b813 | fd4107dc19139eed10233c5546502004ebfa7ca2e0dc6438499da9e0cb6a24b3 |
| CombatReactionCatalog.cpp | 842cfc9fe5eea266ae335f6a57873a17568f9999bc36ce9d15af33c7d05b6610 | ce7443374e6081a1dc3853508befab39bb7bbe0264aabe5e1b4a9b093153ab52 | 5d04fae8de95448ab47bb71e91208098d89faa871c739c57bd2d6fccbb956898 |

Build supervisor PID28144 exit0; ordinary Build.bat PID12364 at10:40:07.769688+01:00 →10:41:26.796347, UBT exit0, 78.68s. Same standard command/environment as 07: AST_V1_18Editor Win64 Development -Project="D:\PWG\AST_V1_18.uproject" -WaitMutex -NoHotReloadFromIDE, PWGV3_BOX2D_VERSION=3.2.0. stdout L43 [8/59] CombatBodySolver.cpp, L88 [14/59] CombatReactionCatalog.cpp, L120 [45/59] Link game DLL, L134 [58/59] Link plugin DLL, L140 Result:Succeeded. Both new DLLs retained, 6 output pins:
| Relative path | SHA256 | Bytes |
|---|---|---:|
| Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll | 7e5e20998a078dda9ee4e8030c80b7b8e32e0bf3ad5d37f507592d0715a3e3ea | 6263808 |
| Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll | 668b3ac0ca9db1189b24ee99df7cc73e0628d907c838195f5d2066d0c9188309 | 2926592 |
| Binaries/Win64/UnrealEditor-AST_V1_18.dll | f4d5f7c1091fe8dacde0838b61ee72453363a55e1aa37597bc379f36b477a629 | 50688 |
| Binaries/Win64/UnrealEditor.modules | acc31da83720501335b507ed4e2f33d64e7b46e2dc5103d8edf60cec58d3fa5c | 164 |
| Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules | 6fb0ebfe9e93f1872544c462bc0c91665d9dd617ac5618421756818f637b1685 | 96 |
| Binaries/Win64/AST_V1_18Editor.target | 73c9fc3487e2400d88e584d069fb7a614319f093569c5331c5a3c355c8cfc694 | 971238 |

D:/PWGT/P3-FRESH-OBJECT-LINK-08/Candidate contains all outputs at relative paths; candidate-manifest.json 19666B SHA2290defd28aba96a57a38b7cbf1794363b5fad78e8f58fb80d7c1981884c40c4.
Build rollback terminal 10:41:31.640108+01:00 RESTORED_SLOT_RELEASED, sources108, 12 trees full inventory equality, 20 protected, 2 saves, processes0, baseline DLL and metadata hashes exact. Free after92525039616 B. Retain only unique DLLs/metadata and small evidence; temporary WorkingTrees/Invalidated owned disposable buffer, review/cleanup after evidence verification; no archive of entire tree.

Evidence at D:/PWGT/P3-FRESH-OBJECT-LINK-08:
- build-p3.py SHA0c1b0ae214b29399b4e1880416dd8bc2c5363301fc4addcb78ee649d1122c018
- build.stdout.log SHA64a81a18f730c738a49b15b1d14f2167596fb4672d40783349d7454fe5b33d92
- UBT.log SHA3bca4b99fc0a05057c1ff5b11ccf826a904df216168c6241519ad1d3a2a058ad
- fresh-objects.json SHA03d41d16d211403049f221826e55c4fc685e9963978274c20d4f72fdb87e6a23
- rollback-manifest.json SHAb71f3c14416fad4b08b1b48c45d430f4bf83fa6c5bf4311f9b7b5f90fa18f2a6
- transaction.json SHAb875fd9ed8a3997c9bd0ea450a9fcd3fb781bec3c74a432a67ff00800146be4f

## Runtime (not yet a result)
Fresh runtime admission10:43:00.132031, PID24928, 108 source+6 outputs, 167 candidate pins, zero prior UE/build. Runtime-p3.py SHAec9b870b18bcb3eb4c16ec3751cd0c01bdc961910d29a55b558a26810b0228b5 derives existing D13 MP runner, keeps original writer/map/identity/NP5 gates, changes run+build binding, client flag only, replaces full H03/logout with terminal client rig markers and single D pulse. No reset/lifecycle acceptance, no foreground. Bounded supervisor with rollback. PREPROBE_STARTED10:43:01.828656 PID27412. SLOT IN USE runtime until independently verified terminal restore; no runtime claim yet.
