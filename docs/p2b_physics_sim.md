# P2b immutable PhysicsSim airflow adapter

Frozen implementation/qualification contract — 2026-10-16.
Target: copied accepted unforced periodic Cartesian PhysicsSim fields, explicit
native sampling, exact time, immutable restart and integrated airflow collection.
Verification: strict and ASan/UBSan full builds; native producer oracle comparisons,
independent spatial/temporal refinement, refusal/rollback/persistence, all previous
regressions and corpora. Stop after P2b; no producer source edits, live coupling,
UI, release, remote work or subsequent models.

Profile `stokes_physics_sim_v1` uses an airflow envelope with schema
`particle_sim_physics_sim_airflow_v1`, `analytical` (the existing P2a frame/fluid/
time envelope with zero gradient/base) and `source`. Source profile is exactly
`periodic3d_unforced_v1`: SI units, right-handed Z-up, uniform Cartesian periodic
MAC lower faces, no obstacles. Every axis4..8, at most512 cells and4 observations.
Face rows are canonical17-digit `vx;vy;vz` strings in q=(k*Ny+j)*Nx+i order.
Each source history has ticks, consecutive sequence1..N, residual<=1e-11,
max divergence<1e-8, and SHA256 of canonical face rows with terminating newlines.
No pressure reconstruction, visual volume, obstacle/open/hotgas or other model
is admitted. Unsupported source metadata refuses rather than guessing semantics.

`expected` independently selects source_id/build_id/run_id and must match source.
These are local provenance/content bindings, not signatures or third-party
certification. The engineering capture route compiles existing producer source
in contained output, verifies native acceptance, records exact source/compiler/
binary hashes and derives exact ticks from its explicit integer step schedule.
Floating native time must agree with that schedule within roundoff. The adapter
never infers exact time from a visual export or file modification time.

Native sampling policy is `containing_cell_adjacent_faces`: choose the containing
local cell; average its lower and periodic neighboring upper face for each
component, then rotate the vector into world space. Particle positions do not
wrap/clamp: support is0..length in local coordinates, with max boundary selecting
the final cell as in the producer. Support must equal the source domain. Solids
must be empty and source obstacles explicitly none; other profiles refuse.

Exact/hold/linear policies retain P2a bounded knot gaps/coverage. Times, counts,
fluid parameters and grid geometry must agree across the copied history and
analytical envelope. No extrapolation: hold ends at explicit until_ticks. Extending
a single snapshot requires `steady_reuse:true`, hold sampling, and exactly uniform
raw faces; varying snapshots require false and coverage ends at their last tick.
Contacts require that uniform steady profile. General grid motion uses the existing
bounded midpoint drag approximation; native containing-cell fields are spatially
discontinuous, so second-order particle-path accuracy is not claimed across cell
interfaces. Whole-flight support/Re certificates conservatively use all cell
velocity ranges at bracketing times; no validity check is silently dropped.

Oracles/tolerances frozen before implementation: copied native samples absolute
1e-12+relative1e-11; constant-flow drag/collector1e-9+relative1e-10. Independent
shear-wave cell-center sampling refinement n=4,6,8 must reduce RMS error and show
order1.7..2.3 against continuous sin(pi*y)*exp(-mu*pi*pi*t) at t=.2s. Native temporal refinement dt=.02,.01,
.005 at fixed n=8 compares to exact discrete shear diffusion (separating spatial
error), must reduce error and show order1.5..2.5. Linear sampling temporal
refinement uses actual native histories and independent linear arithmetic.
Artifact v5 binds complete copied source fields; no live producer is needed for
restart or frozen reads. The standalone reader must link no producer/integrator.

Producer qualification limit

The existing native observation/JSON-C0.19 integration reports leaks when driven
with LeakSanitizer enabled, even though the capture harness releases its JSON roots
and the owned numerical budget returns to zero. A bounded capture reported108519
bytes/865 allocations; cause is unassigned. PhysicsSim's native documented
`test-cfd-3d-session-sanitize` uses `detect_leaks=0`; P2b follows that setting for
producer capture only. Address/undefined-behavior checks remain enabled there.
All Particle Sim processes run with `detect_leaks=1`. This checkpoint makes no
leak-free producer claim and applies no producer source repair.

Usage from the workspace (choose new output paths)

```sh
python3 particle_sim/tools/build_physics_capture.py \
  --producer /absolute/PhysicsSim/source-checkout \
  --output /private/tmp/your-new-producer-capture
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
  /private/tmp/your-new-producer-capture/capture 4 100 constant 2 \
  > /private/tmp/your-new-producer-capture/capture.json
python3 particle_sim/tools/import_physics_field.py \
  --capture /private/tmp/your-new-producer-capture/capture.json \
  --identity /private/tmp/your-new-producer-capture/identity.json \
  --template particle_sim/examples/physics_template.json \
  --binary /absolute/ParticleSim-build/particle_sim \
  --output /private/tmp/your-new-producer-capture/experiment.json
```

Importer inputs are bounded regular files and output is create-only. Optimized
Python retains validation. The raw capture is read/hash-bound in one pass; each
normalized face payload is checked again by native admission. Runtime also checks
MAC divergence against the copied record. The native observation wrapper exports
only accepted unforced solver arrays and actual native probes; it does not label
the broader session's manufactured-mode description as an unforced certificate.

The wrapper owns an explicit integer fixed-step clock and verifies floating native
time against it within256*epsilon*max(1,t). Original PhysicsSim visual/volume exports
do not gain an exact-time contract from this adapter. Run identity hashes capture
bytes plus producer build identity; field identity additionally binds frames,
fluid data, grid/support, time policy, complete copied history and expected IDs.
These are unsigned local provenance bindings, with explicitly selected input IDs.

A fully copied, runnable36-command example is `examples/physics_field_corpus.json`:

```sh
python3 particle_sim/tools/run_corpus.py \
  --binary /absolute/ParticleSim-build/particle_sim \
  --profile stokes_physics_sim_v1 --output /private/tmp/your-new-field-corpus
```

No producer process is needed for this example or for native checkpoint restart.
It includes the selected capture provenance and uniform fields; the separate
integrated proof uses four particles and6 seconds of exact model time.
The small corpus runner accepts up to16KiB per request,64 commands and32KiB per
corpus; the full dispatcher keeps its existing1MiB/4096-node request limit.
`make BUILD_DIR=<owned-build> PRODUCER_BUILD=<capture-build> test-p2b` runs the
checkpoint ladder and retires successful wrapper fixtures. The producer argument
is explicit; there is no installed application, global search or live attachment.

The native containing-cell policy is piecewise constant. Grid refinement is
qualified at native cell centers against continuous evolved shear; arbitrary
point/path reconstruction is not silently promoted to trilinear or second order.
No source advance, feedback, obstacle/open/hotgas mapping or later work is included.
