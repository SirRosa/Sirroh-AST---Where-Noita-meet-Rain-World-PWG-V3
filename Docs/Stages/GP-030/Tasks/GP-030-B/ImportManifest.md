# GP-030-B — F5 import manifest
Tested SHA 24f86da6c16f88de3f2985e653af4060149fc209; base 9e237fc42019ee95680e58b3ea87bfbba5904bb1; comparison D8 c9355bbcc91e766c6a5a9c1e32e3b5f3dfd3cc31. All paths new on base and absent on observed D8. Import exact five source paths only after owner coordination; no wholesale merge, no current common gate edits. Rollback before integration = omit delta; once imported in test branch, revert only these new files after stopping F5 isolated tests; never touch any actual save. Actual production adapter requires independent permission/design. Report files are documentation, not part of compiled input.

| New path | Blob SHA (tested) | D8 preimage |
|---|---|---|
| .github/workflows/gp-030-f5.yml | 2f79fe42752150228cfa0cd96d7e8fd574b4e9e1 | ABSENT |
| Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Persistence/F5Journal.h | cf72867b70d662b0dcb64ff34d4fd3af33da7bb8 | ABSENT |
| Tools/GP-030/F5/CMakeLists.txt | b155ff20c72f0da575fb978ed4ec4698d67ac40a | ABSENT |
| Tools/GP-030/F5/Run.py | df710bbdfb5b6b60964c82c43eca7240aace0e33 | ABSENT |
| Tools/GP-030/F5/Tests.cpp | 88cda46222fa26d1adb6c4d10ff5cd92e5b7dbdd | ABSENT |

Transitive quoted includes resolved against Public and relative directory (prefix Plugins/AST_PWGv3/Source/AST_PWGv3/Public/); all identical between tested SHA and observed D8, unchanged by B. Recheck exact blob hashes on actual target prior to import.

| Path | Blob SHA |
|---|---|
| WorldField/J3FieldWireA.h | 88173be8dbb111eedabe81ca1ebbb930755b5597 |
| Persistence/PWGv3PersistenceCore.h | 989bedf60c2e1bd2f5aa1565eefa5ce81730001b |
| WorldField/J1FieldOwner.h | 87f1598b19d7b5879f5ed8ded29f68e150f81ca6 |
| WorldField/JointFixtureA.h | 7b1e1c89f08a8c6dc7026c8f41bdd770be9e70e8 |
| WorldField/J1DigestA.h | 1da2c383171118dc405dfc582b94ff1b37d99c48 |
| WorldField/LifecycleA2.h | e90bf79a4859e8731a4bb3fec35459d2dbe76d6f |
| Integration/GP020GP030J1.h | 085b842ca8afb7b21d02111c5122e3bcc13d0e59 |
| WorldField/ConsumerA1.h | 54c02007024268e498cb5592a1d33963e6705021 |
| WorldField/Publication.h | b5347504fe72365409ced8f15bceb8499b2fe693 |
| WorldField/Contour.h | aebccb0917920bc0cdf05348b1986a609c9a8948 |
| WorldField/Field.h | d9fe68feb7aafe20507c9de3b87f222eb779739a |

CI [46674284183](https://github.com/SirRosa/Sirroh-AST---Where-Noita-meet-Rain-World-PWG-V3/actions/runs/46674284183), exact tested SHA, Linux/Windows SUCCESS. Standalone portable C++20. Existing GP010/J1/J3 unchanged. Windows platform includes and exception/IO integration need native UE adapter review before any native inclusion; no claim of UE compilation. No new runtime queue entry.
