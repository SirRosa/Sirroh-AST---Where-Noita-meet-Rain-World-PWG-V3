# GP-060: natural grips and return routes without tall treads

Paweł rejected the regular, visually obvious stairs. Do not treat the previous large-tread terrain or the wider shoulder prototype as the accepted appearance. Allow a short uneven supported top instead of requiring a perfectly level slab. Do not fill empty air, replace AST, or loosen actual collision checks.

## Geometry checks

- The example made from seven 10 cm columns at heights 10, 20, 20, 30, 30, 40, 40 cm has a connected 70 cm footprint. The original size capsule can fit on the true 40 cm top. Both directions and flat control passed. A gap, a low ceiling and an excessive step were rejected. This is a geometry fixture, not an animation or gameplay acceptance.
- Original 1415 field `597cbd1291713b47`: original flat-only result counted 20 cm; the connected actual top measures 110 cm with 30 cm relief. The Braced capsule can fit at x−173.268/z326.05, on actual z240 support. A native run targeting the higher facet failed the exact root collision check, then came to rest on the lower one. Do not count that as a completed action. The no-edit native recipe must prove its own exact foot support and terminal action.
- A separate 5150 no-tall-tread candidate (`2cbfbde43a7dc4a5`, 737 contours) used 160 edited cells instead of 414 for the older route, max 10 cm between adjacent route columns, 76/76 both ways in the corridor and 97/97 from spawn to the exterior entry and back. This is modelled support and capsule clearance only; Unreal traversal and visual assessment remain open.
- No equivalent 3367 no-tread route was admitted. The measured candidate had 2593 exact contour runs, over the existing limit of 2559. The cap was not raised.

The currently supplied manual 3367 executable is the previous validated preview, not acceptance of these new visual changes. Native tests and art approval are separate. Main was not modified.
