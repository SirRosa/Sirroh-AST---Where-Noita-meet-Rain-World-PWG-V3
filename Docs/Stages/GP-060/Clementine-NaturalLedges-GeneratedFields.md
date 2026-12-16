# GP-060: tolerance for existing uneven ledges — follow-up

Scope: profile 128/10. No new platforms, no change to the original AST, no staging for main. User terrain requirement: gently flatten only where a foothold genuinely needs it; consider adjoining uneven blocks together only when the real capsule can stand. The test scans existing top edges first, without changing any cells, and never substitutes an artificial floor. Design/player acceptance is separate.

| Exact field | Existing lips checked | Capsule support | Of these: uneven |
| --- | ---: | ---: | ---: |
| 3367, `345976f846c66809` | 45 | 6 | 2 |
| 1415, `597cbd1291713b47` | 69 | 8 | 6 |

`Tools/GP-060/GuidedUnevenGeneratedLips.cpp` reproduced those values in the in-project portable build (MSVC C++20, exit 0). Its scan is geometric support only, not a balance-of-world metric or a live action permit. 1415 at `(-220,250)` was also proved separately in Unreal with the original AST: 110 cm continuous support, 30 cm relief, actual settle on the lower face, with zero voxel edits (native run `10182cea`). The 70 cm hand-built regression fixture is separate.

The experimental 5150 return corridor `2cbfbde43a7dc4a5` is **not accepted** and is not included in the repository fixture. It retained 737 contours and could reach the entrance in Unreal. Native runs `ec2bb724`, `22dd6180`, `df5365b0` did not show a complete stopped descent/return. The last raw trace touched the target bottom at about `(-2124,-120)`, but did not stop as required and went past it. The canonical witness used jumps to specific landing points; it must not be interpreted as a native round trip or substituted for it. The previous manual build was restored and saves were unchanged. Do not copy the failed steering experiments or promote the old high treads.
