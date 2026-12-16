# GP-060: native uneven ledge without terrain edits

Confirmed in an explicit Developer standalone test, not enabled by default and not a stage or visual acceptance. Exact original 1415 field `597cbd1291713b47`, 2399 contours. **Zero voxels added, removed, or replaced.**

The character ran and jumped using the existing native input path, grabbed x−220/z250 with the original Braced catch, then used the original AST HangUp. The connected footprint was 110 cm wide with 30 cm relief; the selected lower top was actually at z240. The exact native foot support was verified independently from the hand grip rather than reusing the grip's segment or selecting a nearby arbitrary body.

- Session `10182cea`; game and wrapper exit 0, all 15 independent markers passed. Native `GP040_HANG_COMPLETE` sequence 2 tick 413 with support 1187, then true Walking on the shelf at x−172.680/z325.993. Protected saves unchanged. Native test plugin SHA-256 `b8c4d123edba31bf1ece4926d7b49cb1fe9ac64550a1ff8364d44a623f882558`.
- The higher target previously failed the root collision check, so the accepted rule chooses the real lower supported facet rather than skipping clearance or changing the authored montage.
- Independent fixture for Paweł's seven 10 cm columns: 70 cm connected width, 30 cm relief, actual upper stance support z40. Both left/right orientations, flat reference and both stock horizontal target profiles exercised; gap, big discontinuity and low ceiling refused. This separate fixture proves geometry only.

The pure footprint helper and its fixture are included for reproducibility. This commit does not enable the experimental runtime or approve the old large treads. A visually natural and genuinely playable return route is still separate: 5150 passed geometry both ways but needs a game trial; the alternate 3367 route exceeded the fixed contour budget.
