# P0.3 exact clock, controls and copied observations

Implemented and verified 2026-10-16. This is the zero-particle clock_only_v1
foundation. Exact model time and control are functional; particle motion and
scenario/checkpoint/result persistence belong to later checkpoints.

## Control commands

The P0.2 command/reply schemas, instance/revision guards and semantic retry cache
continue to apply. Guarded mutations now include:

| Operation | Exact args | Behavior |
| --- | --- | --- |
| replace | experiment descriptor | While paused or complete, starts a new generation at tick zero with sample zero; replaces descriptor. |
| step | {"steps":"N"} | While paused, advances exactly N model steps. Refuses a request past terminal time. |
| run | {"steps":"N"} | Advances up to N model steps, clipping only at the authored terminal step. Remains in run mode until pause or completion. |
| pause | {} | Disables run mode without advancing time. |
| reset | {} | While paused or complete, starts a new generation of the same experiment at tick zero. |

N is a canonical decimal string in 1..1024. One model step advances exactly the
experiment's step_ticks. This freezes the roadmap's proposed 1024-tick command
budget as 1024 *model steps*, not 1024 base-timebase ticks. A step may span many
base ticks. Total authored model steps remain at most 1,000,000.

Run is a synchronous bounded batch. Further advancement requires another explicit
run command. No worker, timer, UI frame, AI call, observation read or wall-clock
accumulator advances it. Pause takes effect between batches; there is no mid-batch
interrupt. Step/reset/replace refuse with pause_required while run mode is active.
At terminal time run mode clears automatically. Further run/step refuses with
run_complete until reset or replacement. Pause accepts an already paused/complete
state; every accepted mutation, including a no-op pause, increments revision once.

Each mutation carries the same instance, expected_revision and request_id fields
as P0.2. Retry identity includes operation and steps (or normalized replacement
experiment). Reusing an ID with another operation or amount refuses as a conflict.
An identical cached retry returns the original accepted_revision without advancing
or recording twice. Its envelope revision describes the current live session.
Request IDs/cache persist through reset/replace and are never rewound.

## Exact time ownership

The pinned workspace core_sim0.8.1 core_sim_time.c/.h owns checked model-time
arithmetic and reduced rational conversion. Particle Sim owns the clock state,
control policy, accepted candidate, observation ring and command transaction.
No core_sim scheduling/worker/solver module or physical equations are linked.
Build identities bind the exact source, header and VERSION hashes. No shared API
or version changed. The exact-time module itself has no floating-point clock.

Time is domain + ticks_per_second + integer ticks. JSON keeps each integer as a
canonical decimal string; seconds are a reduced numerator/denominator pair of
strings. No approximate seconds field controls stepping. Maximum tick and rational
values remain lossless beyond the binary64 exact-integer range. A scenario whose
terminal tick product overflows is refused by admission. Checked additions still
refuse overflow or timebase mismatch without changing accepted state.

## Read-only observation path

The existing inspect reply now includes clock, or null before an experiment is
accepted. Read time with empty args to obtain clock mode, completed/total steps,
step_ticks, first retained sample, retained count and the latest observation.
Observe with empty args copies the latest observation. To request a retained sample:

```json
{"schema":"particle_sim_command_v1","op":"observe","args":{"generation":"1","sample":"2"}}
```

An observation contains schema particle_sim_observation_v1, generation, sample
index, domain, ticks_per_second, ticks, exact rational seconds and particle_count=0.
Instance identity is supplied by its enclosing reply. This describes clock state;
it does not claim any particle trajectory or physical result.

Each generation records sample zero and one record per accepted model step, even
when several steps are grouped into a command. Samples do not contain command
revision, transport identity or wall time, so equal generations and authored inputs
produce identical clock histories under different batch/inspection cadence.

The fixed ring retains the latest 4096 samples. For more than4095 completed steps,
old records are evicted; first_sample and sample_count report that explicitly.
Requesting an evicted/future sample or another generation returns
observation_unavailable. Reset/replacement discards old ring contents and increments
generation; clients must retain their own previously copied observations if needed.
Generation exhaustion refuses atomically. No silent index wrapping or substitution.

The native accessor copies a PsObservation value into caller-owned storage;
serialized replies also use caller-owned output. No pointer aliases mutable session
or ring storage. Reading/altering a returned copy cannot change accepted state,
advance time or consume an ID/revision. Observation reads can be repeated freely.
There is no disk observation replay or checkpoint reopening in P0.3.

## Atomicity and resource bounds

Clock controls execute against a staged value, including candidate ring writes.
The response is prepared before clock/descriptor/revision/retry-cache commit, which
has no allocation or callbacks. Parsing, count/mode/horizon errors, overflow,
identity conflicts and staging failure preserve the entire accepted session.
Transport output failure still cannot guarantee delivery; use the existing retry
and inspect rules within the same live process. No durable restart claim is made.

The admitted session is185800 bytes on the qualified local ABI. Clock/ring storage
and staged copies are fixed and bounded. Transport input is at most1MiB, parser
arena4MiB, reply4KiB, and parser staging never grows with run length. This stays
below the proposed64MiB owned-memory envelope; it is not a hard OS RSS sandbox.
There is no allocation per model step. Failed parser and staged-control tests
preserve history and request bookkeeping as well as the current timestamp.

## Qualification

Strict and ASan/UBSan compilation pass. Native qualification covers grouped exact
histories,1,000,000 model steps, ring eviction, copied output/native value isolation,
maximum admitted uint64 tick, reduced rationals, generation exhaustion,21 parser
allocation failures for a step plus post-staging refusal. Deliberately malformed
native clocks test output preservation after a late overflow/timebase mismatch;
these are defense tests, not admitted authored scenarios.

Independent Python Fraction oracles cover exact rational time, controls/refusals,
terminal clipping, grouping equivalence, inspection/wall-time independence, retry
behavior, reset generations and ring bounds through the actual agent dispatcher.
P0.2 schema/transport and P0.1 lifecycle suites also pass. There is no renderer in
this checkpoint; real native UI/FPS qualification remains later work.

Public quickstart: [README](../README.md). Original command protocol:
[P0.2](p02_protocol.md), with these P0.3 additions superseding its old capability
list. Stop before P0.4 save/open/checkpoint/result implementation.

P0.4 now supplies bounded file persistence and frozen replay; see
[persistence contract](p04_persistence.md). Earlier stop/capability statements
above describe the historical checkpoint.
