# GP-020-PENDULUM-3 — CP20 / DEC035-P conditional variable-step damping interval

**FINAL_DELIVERY / OFFLINE_ANALYTICAL_INTERVAL_BOUND_PASS_SCOPED / PYTHON17_OF17_PASS / NATIVE_CALIBRATION_NOT_ESTABLISHED.** Original native Pendulum only. Exact DEC035 main a524388fabd85e5711823345798a2148198ebe76 GP-020-Progress.md blob f0a020e9f401440f236ea08fb8ff9966cc04ca46; predecessor 573ce8de05d30b11e93c768583d2c1d4953a2807 CP19 blob0b00901fcc5959455970e7d0dad35b8267cb9bd8. DEC034 remains binding; R03 PATH_SUSPENDED/B0_PATH_BUDGET_BLOCKED; no UBA investigation or native admission. No paired-host access, engine or plugin modification, C++ compile or accepted C++ suite rerun, UE/UBT/UAT/UHT, Tester, shared branch/queue or runtime. Three new files on own branch. No user action.

## 1. Duplicate audit and source pins

At CP19 complete own Git tree784 entries, DragTransferReview contained only CMakeLists.txt, DragTransfer.h and drag_transfer.cpp; no interval_bounds.py/test_interval_bounds.py. Reviewed exact previous header and C++ tests as text, plus existing CompletedStepReview/integration_review.py blob3bc617b703b94755e7ddde3b38e699207c85e884 (individual conditional_step, residual/writer conditions), test_integration_review.py blob2b493c856154bce19c201b6d65de17fdb40cf9a9. Prior point finiteMatch already handles single coefficient with positive steps, same horizon, clamp, invalid inputs, override and float32 range, and existing C++ suite checks some of these as point cases. No prior interval endpoint envelope or explicit missing parameter contract in DragTransferReview; no duplicate implementation, no rerun of accepted C++. Point/control tests below are essential regression boundaries of the new interval interface, not claimed novel native physics. Novel risks: interval endpoints/interior/mixed coefficients, interval containing only possible zero, distinct partitions of same H, exact rational zero distinction vs underflow, explicit absent coefficient/override, exact scalar boundary tests and timing-only receipt rejection.

- DragTransferReview/DragTransfer.h blob **a77f018fd73deb24973a87b091552d8819d90ad7**; drag_transfer.cpp **9f26d419ed6c3c981c1841904f7ea70f83771983** unchanged. Point finiteMatch conditional branch c>=0, negative override, <=64 steps; nonnegative override is per-step decrement, not a rate. Previous exact source review PENDULUM-2-Checkpoint04.md blob3f31462aee690114f88ef6b07976176cfb007a45 pins installed PBDRigidsEvolutionGBF.cpp SHA256 c4095c6681f4480a1141de4e05a692a3977b5445e64608d9d7eb0bf3d301e42a lines897–969 (particularly928–934) and upstream Box2D commit178495ba35695aefe9c321e569d2277f06db3b90 src/solver.c68–79. These are historical source pins, not rehashed installed UE source this turn.
- Chaos source-conditioned drag-only recurrence max(0,1-c*dt). Actual integration includes force rules/acceleration/impulses/gyro/caps/constraints/contact; Box2D reciprocal damping law with force/gravity delta outside multiplier. Envelope not bound for arbitrary measured final body velocity or coupled system, no continuous-time equivalence and no tuning. Original C++ mapping unchanged.

## 2. Conservative exact analytical contract

For explicit nonnegative interval [c_min,c_max], fixed supplied sequence dt_i>0, same physical H=sum_i dt_i>0 and explicit finite negative override (conditional inactive, not proof it is inactive in native run):
```
f_i(c) = max(0, 1-c*dt_i)
L = product_i f_i(c_max)
U = product_i f_i(c_min)
0 <= L <= product_i f_i(c_i) <= U <= 1
```
Each f_i is nonnegative and nonincreasing in c, so coordinatewise product inequality follows by multiplication of nonnegative factors. Bounds are attained by constant endpoints; they also contain every sequence of c_i within the input interval. Exact for the *given* partition, not a bound for unprovided/unrestricted dt partitions. To compare two known partitions, independently compute each envelope at exactly same H; union hull min L/max U only covers those partitions, not all possible schedules. No assumption that same H implies same retained multiplier. Model only the coefficient-dependent multiplicative term; additions/other writers not included.

Python Fraction preserves exact arithmetic and positivity (e.g. 2^-1200 not rounded to zero). Numbers limited to int, finite float as its exact binary64 value, or Fraction; reject bool, strings, inverted/negative interval, nonpositive steps/H, nonfinite, empty/>64 steps, invalid Box2D substeps. All six inputs mandatory in sense None=>MISSING_INPUT, exact missing names returned; no default negative override or coefficient. Negative finite explicit override selects only conditional source branch, zero or positive=>UNSUPPORTED_OVERRIDE, nonfinite invalid. Strict exact horizon equality deliberately more restrictive than old C++ representational tolerance; reject mismatches, including tiny mismatch, no rescaling/inferred step count. Users needing exact rational planned time use Fraction. Nominal synthetic cases share H=1/10s and equal-substep Box2D horizon H; deliberately invalid H tests and extreme binary32 step representability stress horizons explicitly distinguished, each valid comparison same physical H for both recurrences.

Endpoint diagnostic Box2D law B(b)=(1+b*h)^(-n), h=H/n>0, n in1..64. Strictly positive for any finite real b>=0; L=0 means zero possible, U=0 means all clamped; **ZERO_NO_FINITE_REAL_EQUIVALENT** for zero, not approximate finite value. For positive m exists a finite real inverse b=(m^(-1/n)-1)/h, zero if m=1. Code does not return b. Necessary binary32 checks compare rational m to B(F32_MAX) and B(F32_HALF_MIN); monotonic B proves b>F32_MAX if m<B(F32_MAX), and 0<b<=2^-150 (round-to-nearest-even zero) if m>=B(2^-150) but m<1. F32_MAX=(2^24-1)*2^104; step h<=2^-150 or h>=2^128-2^103 unrepresentable as nonzero finite rounded binary32. Exact thresholds tested; finite-real not necessarily float-representable. In remaining cases **FINITE_REAL_FLOAT32_NOT_CERTIFIED**, no exact float recurrence/product/rounding equivalence claimed, no recommendation or chosen coefficient. No silent fit, no assumption all positive cases representable. Zero drag status is mathematical b=0 under valid step, not native acceptance.

Illustrative synthetic same H=1/10, c=2: equal steps (1/20,1/20) give 81/100=0.81; variable (1/40,3/40) gives323/400=0.8075. Both exact, same elapsed, neither a native calibration. Variable steps [1,3] coefficient interval gives L=(1-3/40)(1-9/40)=1147/1600=0.716875, U=(1-1/40)(1-3/40)=1443/1600=0.901875. Interval [1,15] with that partition admits zero at upper coefficient (15*3/40>1), nonzero at lower; [20,25] equal steps all zero. These numerical examples are synthetic only.

## 3. R04 receipt — timing only, missing inputs

Actual immutable R04 terminal b3bdc041333de7e685dda04ffedbac0ea22e5641, Docs/Testing/Queue/GP-020/GP-020-PENDULUM-CLOCKM0-bb4f57ea6f1d-R04.result.md blob **fb8c9b6c04530d7a64f9de31d3b8c1e3fff6b71a**, raw completed-step packet SHA61aaecc9a9b70703cd8c9b7289047aa8ef42114b68ef4f9cbf1d2cb378e4e7b2 (56272B, inherited hash), independent terminal review SHA0b8d935774bb9bb8da83f9a02a9d1433f7622234d2690adba6c2040430930d7c, CP08 blobe44d4c1143f9a665383cca85c48212b13fbb6fe6. Read published actual result, no raw packet reread or host. Actual eight complete intervals41→49, five dt0.016407580673694612 and three dt0.015125799924135208, reported total0.12741530314087868s; exact rational sum of printed decimal durations0.127415303140878684s (4e-18s difference from printed total, representation, not a new elapsed attestation). Test uses exact printed sum as *synthetic timing-only* common horizon and deliberately leaves coefficient_low, coefficient_high and override None. Result MISSING_INPUT with all three names; no multiplier, no inferred actual override. A body property/readback or small integration residual alone is not an attested usable coefficient interval/actual CVar state; R04 32 conditional residual rows, 16 bound joint rows, post-integrate→completed differences, no force-free/current-step writer closure. No fit to native V/W, no coefficient inferred from elapsed, no calibration. M0P accepted scoped interval+normal lifecycle only; shutdown exit3 remains failure, M0A not admitted, M0R scoped restore PASS, DEC028 control INVALID preserved, DRAGREF0/4 unchanged. R03 remains suspended; no new native gates opened.

## 4. Actual new Python-only evidence

Isolated Linux Python3.13.5 environment, standard library only. Ran only new test_interval_bounds, no existing suite replay, no C++ build. First draft15/15 PASS, final two added boundary methods, actual final **17/17 PASS**, exit0. All final source bytes hash matched repository blobs before ref advancement:
| File in DragTransferReview | Git blob | SHA256 |
|---|---|---|
| interval_bounds.py (101 lines) | 3f1f3275e971f52fed5e2d9316c204e2afd35a47 | 71894e5b37174628bb4e38bafffc3af35512a27edffb6d3b8222d929e41af416 |
| test_interval_bounds.py (168 lines) | 4f4a80217483ed37656c2edb792e1c017008c1a6 | 8e0784f8290a9b19051ac8d8355b7068eb0748290ee26c311150b6e6772bb980 |

Reproduce from DragTransferReview directory: `python -B -m unittest -v test_interval_bounds`. Actual final stdout+stderr redirected into tests.log, SHA256 d1090424b6413c840c8217a06b4bc44d1b677e21f4f940769c7556c0c2f7e058; full text below (LF, final newline). Exact methods count17, subtests not inflated as additional methods. All nominal calculations synthetic; R04 timing negative is historical printed data only. No native test.

```text
test_binary32_scalar_boundaries (test_interval_bounds.IntervalBoundsTests.test_binary32_scalar_boundaries) ... ok
test_clamp_possible_only_upper_coefficient (test_interval_bounds.IntervalBoundsTests.test_clamp_possible_only_upper_coefficient) ... ok
test_exact_clamp_boundary_all_zero (test_interval_bounds.IntervalBoundsTests.test_exact_clamp_boundary_all_zero) ... ok
test_horizon_mismatch_rejected_without_rescaling (test_interval_bounds.IntervalBoundsTests.test_horizon_mismatch_rejected_without_rescaling) ... ok
test_invalid_coefficient_interval (test_interval_bounds.IntervalBoundsTests.test_invalid_coefficient_interval) ... ok
test_invalid_steps_and_substeps (test_interval_bounds.IntervalBoundsTests.test_invalid_steps_and_substeps) ... ok
test_missing_coefficient_and_override_explicit (test_interval_bounds.IntervalBoundsTests.test_missing_coefficient_and_override_explicit) ... ok
test_nonfinite_inputs (test_interval_bounds.IntervalBoundsTests.test_nonfinite_inputs) ... ok
test_override_zero_and_positive_rejected (test_interval_bounds.IntervalBoundsTests.test_override_zero_and_positive_rejected) ... ok
test_point_interval_exact_analytic_product (test_interval_bounds.IntervalBoundsTests.test_point_interval_exact_analytic_product) ... ok
test_positive_damping_inverse_rounds_to_zero_in_float32 (test_interval_bounds.IntervalBoundsTests.test_positive_damping_inverse_rounds_to_zero_in_float32) ... ok
test_positive_interval_contains_endpoint_and_interior_products (test_interval_bounds.IntervalBoundsTests.test_positive_interval_contains_endpoint_and_interior_products) ... ok
test_positive_multiplier_finite_real_but_float32_overflow (test_interval_bounds.IntervalBoundsTests.test_positive_multiplier_finite_real_but_float32_overflow) ... ok
test_r04_published_timing_only_does_not_supply_native_parameters (test_interval_bounds.IntervalBoundsTests.test_r04_published_timing_only_does_not_supply_native_parameters) ... ok
test_unrepresentable_box_step_same_horizon (test_interval_bounds.IntervalBoundsTests.test_unrepresentable_box_step_same_horizon) ... ok
test_variable_dt_same_horizon_changes_retention (test_interval_bounds.IntervalBoundsTests.test_variable_dt_same_horizon_changes_retention) ... ok
test_zero_coefficient (test_interval_bounds.IntervalBoundsTests.test_zero_coefficient) ... ok

----------------------------------------------------------------------
Ran 17 tests in 0.002s

OK
```

Existing .github/workflows/gp-020-drag-transfer.yml blobdfb5a579b9e06ceea5bf0aa373d5c2d1874a1131 would run CMake C++ build/ctest on own branch DragTransferReview path pushes. Use commit message [skip ci] deliberately to avoid that trigger and all accepted suite replay; do not edit workflow or dispatch any action. Native and existing C++ suites NOT_RUN by this task, existing results untouched. Only new interval code/tests/report; no production integration or common path changes.

**FINAL_DELIVERY: DEC035-P analytical interval extension complete offline, pending independent documentary/code review.** Remaining native evidence missing: exact effective coefficients/override, actual per-step conditions/force and contact/constraint isolation, native free-decay/transfer evidence and safe admission. No R03/UBA reopening; no Tester or queue request. DRAGREF0/4, M0A NOT_ADMITTED, no tuning. Stop at this checkpoint.
