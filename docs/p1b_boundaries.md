# P1b fixed boundaries — frozen contract

Selected 2026-10-16 through P1b.1–P1b.5, following qualified P1a. Stop before P2a.
Profile `fixed_planes_v1` extends the physical descriptor with `planes`, 1..6 entries
in strictly increasing ID order (IDs1..6). Each has exactly id,normal,offset,
restitution,collector,capture_speed. Inward unit normal n defines n.x>=offset+radius.
Normal squared length must differ from1 by at most1e-12; invalid normals refuse.
Scalars use the existing finite decimal-string convention. Restitution is0..1;
collector is empty or a unique1..32-character ASCII identifier; capture_speed is
0..1e6 m/s, and must be0 for noncollectors. No friction, moving walls or pair contacts.

P1b bounds: |position|,|velocity|,|plane offset| and escape-box coordinates<=1e6;
radius<=1e4. Existing mass/gravity/time bounds remain. Empty or numerically unresolved
halfspace domains refuse, using a sphere-clearance witness inside the escape box.
Initial and created particles must have nonpenetrating sphere clearance at every
plane. Shared core_collision3d0.1.1 owns gap evaluation only; app owns everything else.
Gap tolerance is1e-8 m plus64*DBL_EPSILON times coordinate/offset/radius magnitude.
Only roundoff-scale contact penetration is projected; deeper penetration refuses.

Each model step finds the earliest approaching root of gap(t)=gap0+vn*t+gn*t²/2.
Advance to that time, apply v'=v-(1+e)*vn*n/(n.n), and integrate remaining time.
Normal collision loss is0.5*m*(1-e²)*vn²/(n.n). Tangent remains unchanged.
At most8 plane impacts per particle per model step, including simultaneous planes.
Ties within64*DBL_EPSILON*max(1,step duration) resolve by ascending plane ID only
when normals are pairwise orthogonal within1e-12; other simultaneous contact sets
refuse atomically. All final clearances are checked; no endpoint-only clipping.
Resting contact (|vn|<=1e-12 m/s under compressive gravity) supports normal gravity,
with frictionless tangential motion. Multiple supports must also be orthogonal.
Tiny normal velocity projection is explicit roundoff contact stabilization. Repeated
bounces/collapse that need more than8 impacts refuse; no silent extra budget/advance.

Named collector capture occurs at contact when total incident speed<=capture_speed,
normal motion is incoming/resting and gravity is nonseparating. Lowest qualifying
plane ID wins a simultaneous orthogonal tie. It freezes all velocity, stores collector
ID, and records the removed total kinetic energy separately from rebound losses.
Capture points outside the escape box refuse atomically (`collector_outside`).
Deposited particles stay in bounded storage, preserve ID/mass, and remain frozen;
their per-step observations continue without more capture or energy removal. Removing
a deposit transfers its count/mass to removed exactly once. No deposited volume,
mechanical pile or inter-particle support is created; frozen deposits may overlap.

Ledger identity stays initial+created=airborne+deposited+escaped+removed. Retained
particle capacity4096 covers airborne+deposited together. Impact count and cumulative
collision/deposition loss (finite,0..1e24 J) are checkpoint state. Physical boundary
artifacts use version3; readers continue accepting v1/v2. Frozen reader links geometry/
validation, not impact/motion/mutation owners. Imported deposits must have zero
velocity, a named collector, and valid radius clearance/contact. No hidden contact
state: resting support is derived from persisted position/velocity and fixed planes.

Acceptance fixed before implementation: independent constant-gravity hit-time and
rebound oracles; absolute1e-8+relative1e-10 tolerance for moderate-scale x/v/energy
fixtures. Test radius clearance, zero/unit restitution, tangent preservation, tilted
plane, gravity hit and remaining step, high-speed thin domain, grazing, orthogonal
corner, unresolved nonorthogonal tie,8/9-impact boundary, collector/rest/no chatter,
count/mass/energy accounting, restart before/at/after impact/deposition, malformed
geometry/state, injected late failure, exact frozen readback and prior P0/P1a suites.
Strict and ASan/UBSan compile, targeted native and broad smoke/corpus gates required.
No UI/MCP/release/remote scope; no P2 drag or flow.

## Qualified P1b.5 checkpoint — 2026-10-16

All five P1b checkpoints are implemented and locally verified. Capability checkpoint
is P1b, with fixed boundaries and deposition advertised. Existing clock-only and
independent-gravity profiles remain supported. No new control transport or authority
path was introduced; all 22 operations use the established guarded dispatcher.

From the program directory, use fresh canonical absolute output paths:

```sh
make BUILD_DIR=/private/tmp/particle-my-p1b-build test-p1b
python3 tools/run_corpus.py --binary /private/tmp/particle-my-p1b-build/particle_sim \
  --profile fixed_planes_v1 --output /private/tmp/particle-my-p1b-corpus
/private/tmp/particle-my-p1b-build/particle_sim_result_reader \
  /private/tmp/particle-my-p1b-corpus/result.psa --ledger
/private/tmp/particle-my-p1b-build/particle_sim_result_reader \
  /private/tmp/particle-my-p1b-corpus/result.psa --particle 1
```

For sanitizer qualification, use a separate fresh build root with
`CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'`.
The [boundary corpus](../examples/boundary_corpus.json) contains 35 commands and
118 checks covering all 22 operations. It exercises scenario/reset/restart,
collector deposition, copied observations, frozen replay and refusals. The earlier
33-command particle and 26-command foundation corpora also remain runnable.
Explicit corpus output is create-only and stays for review. Automatic smoke
fixtures are retired on success and retained on failure.

| Gate | Strict and ASan/UBSan result |
| --- | --- |
| Build/compile | Fresh strict C11 builds; first-party, pinned donor and executable hashes verified |
| Targeted native | 134 boundary-descriptor parser allocation failures, late impact-budget/candidate/staged rollback, maximum six-plane/4096-deposit/64-track/256-entry v3 round trip; all P1a/P0 native tests pass |
| Broad physical/legacy smoke | 970 strict / 997 sanitizer P1b checks; 1375/1402 P1a checks; 217 schema and 406 clock checks per lane; 384/394 persistence checks; CLI and all three corpora pass |
| Independent oracles | Decimal quadratic hit-time/rebound/remaining-time, restitution energy/tangent, tilted plane, refinement at common final time, thin-domain high speed, grazing, orthogonal corner, eight/just-over impact budget, rest and capture |
| Restart/frozen ownership | Before/at/after impact and deposition restart matches; frozen reader has no boundary advancement, particle/clock advancement, mutation or dispatcher owner |
| Prior artifacts | 131 checks across 16 P0.4/P0.5/P1a fixtures and both new engines; old checkpoints refuse exactly, frozen results read, all prior evidence bytes preserved |

No required verification gate was skipped. Maximum measured component error is
1.9984014443252818e-15 against the predeclared absolute1e-8 + relative1e-10
acceptance tolerance. This is local analytical model qualification, not calibration
against physical equipment or a universal cross-platform error bound.

The maximum fixture includes six planes, 4096 deposits, 64 wrapped tracks and
4096 clock observations; its v3 result is 1,331,024 bytes. Strict local ABI:
session2,668,736 bytes, clock2,296,160 bytes. Conservative simultaneous owned
allocation bound47,589,376 bytes (<64 MiB). One strict CLI inspection of this
fixture measured15,695,872 bytes maximum RSS on this Mac; that route-specific
measurement is distinct from owned allocation bounds and performance guarantees.

Boundary state adds cumulative impact count, rebound loss and deposition loss.
A deposited compact particle row appends `;1;COLLECTOR_ID` to the P1a row; airborne
rows retain the previous representation. Track event5 records first deposition;
subsequent model-step records retain frozen particle data. Removed deposits move
to the removed ledger once. Resting support has no hidden persisted cache: it is
reconstructed from fixed planes and exact stored position/velocity. Replay validates
collector/contact, immobility, finite energy, impact-count bounds and retained frozen
history without solving. Checksums remain content identity, not authentication.

Geometry is pinned from committed core_collision3d0.1.1 source/header/VERSION;
only its allocation-free gap query is adopted. Response, support, continuous hit
search, budget, collectors, energy and accepted-state transactions stay app-local.
No shared source/API/version changed. No moving/nonplanar geometry, nonorthogonal
simultaneous contact solver, friction/rolling, particle contacts, mechanically stable
piles, airflow, drag, UI, MCP, remote execution or physical calibration is claimed.
