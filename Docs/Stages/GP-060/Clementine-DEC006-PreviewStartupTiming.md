# GP-060 — Developer preview startup measurements

Scope: existing in-project Unreal Developer preview logs, exact game viewport and local timing only. These observations do not measure packaged client join or streaming. No fresh Unreal session was needed to collect the log breakdown.

| Run | LoadMap request → map ready | Map ready → generated field | Field → observed viewport |
| --- | ---: | ---: | ---: |
| 3367 approved manual readiness `1ae7c694` | 5.770 s | 16.153 s | 0.409 s |
| 3367 separate shoulder `d5b6ca73` | 6.179 s | 16.351 s | 0.428 s |
| 722 original candidate `72e381aa` | 5.818 s | 11.695 s | 0.348 s |
| 722 original shape input variant `60b0ccaa` | 5.812 s | 16.789 s | 0.335 s |
| 722 experimental grade `22a33385` | 5.776 s | 11.627 s | 0.346 s |

The samples are descriptive, not an A/B comparison. Three 722 scenes failed live traversal; they are not ready for handover.

In the 3367 manual readiness log, the largest post-map logged interval was 10.295 s, ending at Asset Registry gather (reported 10.244 s). There was also logged PoseSearch preparation and the existing rig preparation (1.739 s). The scene preparation-to-field log interval was 0.359 s. An independent portable C++ run measured 0.393 s for the 3367 generator and initial field admission; it is not the same metric or a duration to subtract from the above table.

Conclusion: don't build a terrain cache to fix this preview delay. Measure the actual packaged client path once the stage reaches that test. For Developer preview, confirm whether the assets needed for the scene can be prepared earlier without moving the total delay, removing validation, or touching RIG-5. Prior async discovery changed the timing distribution without an observed end-to-end gain. No performance fix was shipped by this check.
