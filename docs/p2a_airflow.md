# P2a analytical airflow and Stokes drag

Frozen implementation/qualification contract (2026-10-16).
Target: bounded immutable analytical fields, copied exact-time samples, low-Re
Stokes integration and constant-uniform-flow collectors. Verification: fresh
strict and ASan/UBSan builds, independent exponential/affine oracles, refusal and
restart tests, P0/P1 regressions and command corpora. Stop before P2b adapters.

Profile `stokes_analytic_v1` extends the physical descriptor with required
`planes` (possibly empty) and `airflow`. SI units, no buoyancy or feedback.
Airflow schema `particle_sim_analytic_airflow_v1`, law `stokes_low_re_v1`.
Viscosity [1e-12,1e3] Pa s; density [1e-12,1e6] kg/m3; relaxation time
m/(6*pi*mu*r) in [1e-12,1e12] seconds. Diameter-based Re<=0.1 is certified
conservatively across each numerical flight, including contact responses.
No force clipping. Certificate ambiguity refuses the candidate atomically.

`origin` and `rotation` map local positions to world: xw=origin+R*xl;
uw=R*(base(t)+gradient*xl). Rotation must be proper orthonormal within 1e-12.
Origin, local support/solid bounds and base entries <=1e6 in magnitude;
gradient entries <=1e3. Support is a closed local AABB; up to eight closed
solid AABBs refuse sampling. Sampling uses particle centers (no volume average).
`knots` contains 1..16 objects {ticks,velocity}; first ticks=0, strictly
increasing, each gap <=1e9 ticks. `until_ticks` >=last knot and extends at most
1e9 ticks. Domain/rate inherit the experiment and are included in field identity.
`sampling` is exact, hold or linear. Exact reads only authored knots and refuses
integration intervals. Hold is right continuous through until_ticks. Linear
requires >=2 knots and until_ticks=last knot, and never extrapolates.
Model steps <=1e9 ticks, split at knots (<=16 pieces). Affine integration requires
max row-sum(abs(gradient))*dt<=0.1. Exp midpoint is second order for smooth
space/time variation; each constant forcing flight uses the exponential solution.
Contacts require one constant knot, hold sampling and zero gradient. Contact
roots use monotone normal velocity partitions and bounded bisection; the existing
8-impact budget, orthogonal tie policy and frictionless supports remain.

Whole-flight certificates enclose local coordinate extrema and monotone world
velocity components, affine field ranges and temporal endpoints. Bounds include
roundoff margins; box overlap can conservatively refuse a valid curved path.
Field refusal is distinct from endpoint world escape. Deposited particles freeze;
field time coverage still applies. Sampling is independent of simulation advance.

Qualification tolerances fixed before implementation: constant-flow position/
velocity abs 1e-9 + rel 1e-10; affine h/h2/h4 observed order 1.8..2.2 and finest
absolute error <=1e-3 for declared moderate fixtures. Native/frozen artifacts bind
all field bytes; v4 reader has no advancement or contact solver linkage.

Use the complete authored envelope in `examples/airflow_corpus.json`. Numeric
physics values are decimal strings; exact time/IDs are unsigned decimal strings.
The experiment schema stays v1; its profile selects the P2a contract. Artifact
schema/envelope v4 binds that descriptor in the scenario digest and engine identity.
There is no mutable external field handle or hidden interpolation cache.

A copied sample request after replacing/opening an airflow experiment is:

```json
{"schema":"particle_sim_command_v1","op":"field_sample","args":{"domain":"1","ticks":"0","position":["0","0","0"]}}
```

The response includes field_id, domain, ticks, policy and world velocity in m/s.
This read preserves revision, guards, clock, particles and histories, including in
frozen result mode. Wrong domain returns `field_time_domain`; unbracketed time
`field_time_gap`; exact off-knot time `field_exact_unavailable`; missing support
`field_out_of_support`; a closed solid `field_solid`. Invalid model/fluid/frame/
capacity admission and unsupported contact/integration policies also refuse with
specific errors. Exact-point policy intentionally has no interval integrator.

Run `make BUILD_DIR=<owned-absolute-build> test-p2a`, or the standalone small
corpus runner with `--profile stokes_analytic_v1 --output <new-absolute-directory>`.
The corpus covers all23 operations in36 commands, including sample reads,
constant-flow collection, retry, reset, native continuation and frozen readback.
Failed mutations preserve the entire candidate, ledger, trajectory history and
request cache. No field refusal silently drops or clamps a particle.

Qualification is numerical/source proof on the local Mac. No calibrated aerosol,
physical experiment, buoyancy, turbulence, finite-sphere flow averaging, interacting
pile, PhysicsSim producer/export/admission, live coupling or cross-platform proof
is claimed. Varying flow with fixed-plane contacts is explicitly deferred. Contact
roots share the prior 64*epsilon*max(1,dt) endpoint/tie tolerance; snap residuals
must still pass the declared plane gap tolerance.

Verified checkpoint — 2026-10-16

Build/compile: fresh strict and ASan/UBSan, source/pin/binary hash readback pass.
Targeted:242 replace-parser faults, late/candidate/staged rollback, maximum6 planes/
4096 deposits/64 tracks/256 entries/full clock history and v4 round-trip pass.
Broad:803/831 P2a checks,970/997 P1b,1375/1402 P1a,217 schema+406 clock per lane,
384/394 persistence, lifecycle/CLI and all four corpora pass. The P2a corpus has
36 commands/23 operations/121 checks.291 prior-artifact checks cover36 P0/P1
specimens and preserve their evidence bytes. No numerical gate skipped.

Constant-flow/settling/drag-contact oracle error max4.44e-16. Temporal affine errors
1.05336e-4,2.63373e-5,6.58452e-6 have order1.99982/1.99995; spatial affine errors
1.52149e-5,3.78944e-6,9.45397e-7 have order2.00543/2.00299. Fixed tolerances pass.

Local numerical/source proof only. P2b remains unstarted.
