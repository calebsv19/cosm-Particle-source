# P1a independent gravity profile — frozen implementation contract

Selected 2026-10-16 through P1a.1–P1a.5. Stop before P1b. This document freezes
acceptance criteria before implementation; qualification results are recorded at closeout.

Profile `independent_gravity_v1` uses schema `particle_sim_experiment_v1`, the existing
exact timebase, and right-handed Z-up metres. Each particle is one sphere: stable
nonzero integer-string ID, material slot1..32 (opaque label), authoritative binary64
mass kg and radius m, position m and velocity m/s. No density rule, RNG, pair force,
contact, drag or fluid. Additional descriptor keys: gravity vector, escape box
`{min:[x,y,z],max:[x,y,z]}` and tracked_ids. Physical scalars are finite decimal
strings (canonical output17 significant digits, lossless binary64 including signed zero).
Particle object keys: id,mass,radius,material,position,velocity. Canonical files may
use the equivalent bounded semicolon particle row; object input remains supported.

Limits:4096 live particles,32 material slots,64 lifetime tracked IDs and256 retained
entries per track. Entries include creation, each model step, removal/escape;
same-time events have distinct monotonic entry numbers. The existing4096 clock
observations remain a separate bounded ring. Commands remain1MiB/4096 JSON nodes/
4MiB parser arena/1024 steps. Max particles per *single* request is also constrained
by those command limits;4096 is reachable through bounded creation. Files remain
16MiB. Physical artifact v2 uses65536 nodes/8MiB parser arena and8MiB encoder cap;
clock-only artifact v1 retains its existing32768-node/4MiB parser contract.
No unbounded particle history. Refuse before exceeding budgets; measure owned
struct sizes and a conservative simultaneous-allocation bound below64MiB separately
from process RSS. Cache stores canonical semantic SHA-256 identities, not64 arrays.

Mass/radius:1e-12..1e12. Position/velocity components:abs<=1e12; gravity abs<=1e6.
Step duration <=1e6 seconds, run horizon <=1e9 seconds. Escape bounds are finite,
abs<=1e12 and strictly ordered; initial/created centers must be inside inclusive box.
`endpoint_center_box_v1`: test centers after each accepted model step; outside exits
exactly once at that step's exact time. Radius is physical metadata but does not
change this explicitly center-based escape rule. No continuous escape-time claim.

Per model step, stage every particle using v'=v+g*dt,
x'=x+(v+0.5*g*dt)*dt. Checked exact clock remains authoritative; dt is binary64
step_ticks/ticks_per_second. Reject nonfinite/out-of-range candidates atomically.
No autonomous advance. Pause required for create/remove/reset/persistence;
complete runs can be inspected/edited/reset but cannot advance beyond terminal.
Reset restores authored particles/settings in a new generation. IDs are scoped by
generation; within one generation they increase and are never recycled, including
removed/escaped IDs. Authored IDs strictly increase; creation assigns high-water+1.
Checkpoint imports assign a fresh live generation and retain producer provenance.

Ledger: initial+created=airborne+escaped+removed (deposited=0 in P1a).
Counts exact checked uint64; masses sum in stable ID order, finite and<=1e24.
Conservation tolerance64*DBL_EPSILON*max(1,total input/output mass). No particle is
silently culled. All command state, IDs, ledger, clock, tracks and reply readiness
stage before one allocation-free commit. Failed and duplicate requests preserve state.

New public operations: particle_create {particle:<object without id>,track:<bool>},
particle_remove {id}, particle_read {id}, trajectory_read {id[,entry]}, ledger {}.
Reads return copied bounded records; absent/evicted records refuse. inspect returns
compact descriptor/ledger summary for physical profiles; no bulk4096-particle reply.
Scenarios store authored input; checkpoints/results include live particle state,
ledger, high-water ID and retained trajectories. Frozen reader links no advancement.

Independent analytical acceptance: zero, horizontal, vertical and oblique constant
gravity; at identical exact times use absolute1e-9 + relative1e-11 for x/v over the
qualified moderate-scale fixtures, before seeing outcomes. dt/dt2/dt4 should show
roundoff for this exact law; no invented convergence order. Restart matches exact
native binary64/retained data; same-build ordered-step grouping is bit-identical.
Test boundary/just-over limits, duplicate IDs, nonfinite scalars, overflow, zero/
negative mass/radius, late particle failure, allocation/staged failure, ID exhaustion,
compaction, track eviction, creation/removal/escape conservation and frozen replay.
Full strict+ASan/UBSan compile, targeted physical tests, prior P0 regression and
usable particle corpus are required for P1a.5. No P1b geometry or impacts.

## Qualified P1a.5 checkpoint — 2026-10-16

P1a.1–P1a.5 are implemented and locally verified. Capability checkpoint `P1a`
advertises physical motion and 22 operations; `clock_only_v1` remains available.
All changes stay in this chat's initial uncommitted headless tree at `0.1.0-dev`.

From the program directory, choose fresh canonical absolute output paths:

```sh
make BUILD_DIR=/private/tmp/particle-my-p1a-build test-p1a
python3 tools/run_corpus.py --binary /private/tmp/particle-my-p1a-build/particle_sim \
  --profile independent_gravity_v1 --output /private/tmp/particle-my-p1a-corpus
/private/tmp/particle-my-p1a-build/particle_sim_result_reader \
  /private/tmp/particle-my-p1a-corpus/result.psa --particle 1
/private/tmp/particle-my-p1a-build/particle_sim_result_reader \
  /private/tmp/particle-my-p1a-corpus/result.psa --trajectory 1
```

Use a separate fresh build root with
`CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'` for sanitizers.
The [particle corpus](../examples/particle_corpus.json) runs 33 commands and 110
checks covering all 22 public operations. The retained foundation corpus covers
its original 17 clock-only operations with 26 commands and 89 checks. Each runner
uses the same guarded public dispatcher and records concrete requests/replies,
artifact hashes and independent frozen readback. Explicit output remains for review;
automatic smoke fixtures retire on success and remain on failure.

Frozen reader options: `PATH [SAMPLE]`, `PATH --ledger`, `PATH --particle ID`, or
`PATH --trajectory ID [ENTRY]`. No mutable clock, motion, creation/removal or command
dispatch owner is linked. Particle/trajectory read replies are copies. Trajectory
entry `sample` maps to exact ticks as `sample * step_ticks` in its result clock;
multiple authoring events at one exact time retain distinct entry numbers.

| Verification gate | Result |
| --- | --- |
| Build/compile | Fresh strict C11 and ASan/UBSan builds; pinned donor, source and executable hashes verified |
| Targeted native | 107 physical-replace and 21 physical-step parser allocation failures; candidate/staged and late numerical rollback; exact grouped motion; ID exhaustion/compaction; maximum particle/track/history round trip; physical parser boundary and just-over refusal |
| Broad physical/legacy smoke | 1375 strict and 1402 sanitizer physical checks; 217 schema and 406 clock checks per lane; 384/394 persistence checks; CLI/capability and both corpora pass |
| Analytical oracle | Independent Fraction formulas, zero/vertical/oblique gravity and dt/dt2/dt4 at identical exact times; maximum absolute component error 1.1368683772161603e-13 against the predeclared tolerances |
| Prior evidence | 67 checks across 8 P0.4/P0.5 artifacts and both new engines; exact-engine checkpoint refusals, portable frozen replay, prior evidence unchanged |

No required verification gate was skipped. Strict local ABI: session 2,470,928 bytes,
clock 2,131,704 bytes, snapshot 2,460,608 bytes. Conservative simultaneous owned
allocation bound: 46,533,616 bytes (<64 MiB), distinct from OS/process overhead.
The maximum fixture includes 4096 particles, 64 tracks with 256 retained entries
each and 4096 clock observations; its checkpoint is 1,260,686 bytes. One strict CLI
inspection of that fixture measured 14,794,752 bytes maximum RSS on this Mac.
This measurement is one route, not a universal RSS/performance promise.

Native checkpoint state preserves exact binary64 values, including signed zero,
canonical row data and logical retained history. Ring slots/padding are not persisted.
Compact particle rows are `id;material;mass;radius;x;y;z;vx;vy;vz`. Track rows prefix
`sample;event;` to a particle row; event codes are 0 initial, 1 step, 2 created,
3 removed, 4 escaped. Strings bound parser nodes without rounding coefficients.
Physical v2 files cannot be read by older clock-only readers; new readers accept
both versions. Checkpoint compatibility still requires exact engine identity.
Retry identities use SHA-256 of framed canonical mutation data; this provides bounded
semantic retry comparison under the existing content-hash identity assumption,
not authentication. No checksums claim a trustworthy external producer.

P1a proves this declared dilute constant-gravity model on the tested local build.
It does not qualify contact, deposition, piles, drag, fluids, UI, MCP, hardware,
physical calibration or cross-platform floating reproducibility. P1b fixed boundaries,
continuous impacts and deposition remain unstarted. No release/install/adoption,
VERSION change, commit, new worktree or remote operation was performed.
