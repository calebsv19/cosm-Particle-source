# P0.2 schema admission and shared dispatcher

Historical P0.2 contract, implemented and verified 2026-10-16.
[P0.3](p03_clock.md) now adds exact-time/control/observations and supersedes the
capability/operation list below; schema/envelope/guard rules remain in effect. This checkpoint admits experiment descriptors;
it does not execute the authored time settings. Capabilities report simulation
time, physical motion and scenario-file IO as unsupported. P0.3 owns clock controls.

## Use

Build from the program root with an explicit fresh `BUILD_DIR`. Run:

```sh
/private/tmp/your-owned-build/particle_sim --request < examples/validate.json
/private/tmp/your-owned-build/particle_sim --agent-stdio
```

`--request` reads one complete JSON document from stdin, writes one JSON reply and
exits 0 on success or 2 on refusal. `--agent-stdio` reads one JSON object per line,
flushes one reply per line, and retains session state until EOF. Command refusal
leaves the stream usable and does not make its normal EOF exit nonzero. An oversized
frame is drained through newline before the next frame. Input/allocation/output
transport failures exit 3; a process restart creates a fresh instance. No runtime
files, external services, desktop attachment or global MCP registration are used.

Both transports call `ps_dispatch`; future UI/MCP adapters must use that dispatcher.
`--capabilities` prints the same capability object included by its dispatcher command.
No agent step is required during routine execution.

## Command envelopes

Read-only commands use exactly these fields:

```json
{"schema":"particle_sim_command_v1","op":"inspect","args":{}}
```

- `capabilities`: empty args; returns operations, limits and supported features.
- `inspect`: empty args; returns copied JSON of the accepted descriptor or null,
  instance/revision, highest accepted request ID and current retry-cache count.
- `validate`: args containing exactly `experiment`; returns its admitted normalized
  descriptor with `validation_scope=descriptor_only`, without changing session state.
- `replace`: same experiment arg plus required instance, expected_revision and
  request_id envelope fields; stages and validates before replacing the descriptor.

Read `inspect` in the same agent process before constructing a replacement:

```json
{"schema":"particle_sim_command_v1","op":"replace","instance":"INSTANCE_FROM_INSPECT","expected_revision":"0","request_id":"1","args":{"experiment":{"schema":"particle_sim_experiment_v1","profile":"clock_only_v1","name":"Example","coordinate_system":"right_handed_z_up_meters","timebase":{"domain":"1","ticks_per_second":"1000"},"step_ticks":"1","total_steps":"1000","particles":[]}}}
```

A single-request CLI process has a fresh instance and is most useful for validation.
Mutating an existing session uses its persistent agent process or the native API.
Instance is a random 128-bit process-session guard; it is not an authentication
credential or simulation seed. There is no shared session between processes.

Replies carry schema `particle_sim_reply_v1`, boolean ok, instance, decimal-string
revision and error (null on success). Successful replacement increments revision
once and returns accepted_revision plus duplicate=false. Refusals preserve accepted
descriptor, revision, request allocator high-water and retry cache. Transport delivery
failure cannot promise receipt; retry/reconciliation applies within the same live
session. No durable recovery is supplied in P0.2.

Accepted request IDs must increase, starting above zero. The last 64 accepted
replacement records cache normalized descriptor and original expected revision.
An identical semantic retry returns duplicate=true and original accepted_revision
without mutating state. The envelope's revision always reflects current state.
Changed contents under a cached ID refuse as request_id_conflict. Once evicted,
an ID at/below the high-water mark refuses as expired_request_id. This prevents
an old request from being executed twice without unbounded history. Failed requests
do not reserve IDs. Reordered keys/whitespace are semantically identical.

## Experiment v1

Exactly these fields are required; unknown/missing fields refuse:

| Field | Accepted meaning |
| --- | --- |
| schema | particle_sim_experiment_v1 |
| profile | clock_only_v1 |
| name | 1–256 decoded UTF-8 bytes, no control characters |
| coordinate_system | right_handed_z_up_meters |
| timebase | Exactly domain and ticks_per_second |
| domain | Nonzero uint64 decimal string |
| ticks_per_second | Decimal string, 1–1,000,000,000 |
| step_ticks | Nonzero uint64 decimal string |
| total_steps | Decimal string, 1–1,000,000 |
| particles | Empty array only |

All integer strings use canonical digits: no sign, whitespace, leading zeroes,
decimal point or exponent. `step_ticks * total_steps` must fit uint64. Integer
JSON numbers are refused for these fields to avoid lossy 64-bit admission.
These are descriptor checks only; no exact-time core API or clock advancement is
adopted until P0.3. No material, forces, field or nonempty particle profiles exist.

## Resource and parser boundaries

Whole request: at most 1,048,576 bytes, including the embedded experiment and
whitespace. Agent framing newline is excluded. UTF-8 JSON only; depth at most 16
(root object/array is level one), 4096 value nodes, 64 members per object. Object
keys do not add value nodes. Duplicate decoded keys refuse at every object level,
including escaped-equivalent names. Invalid number grammar, nonfinite numerical
results, invalid UTF-8/surrogates, NUL bytes/decoded NUL, trailing data and BOM refuse.

Strict preflight runs before cJSON allocation. cJSON 1.7.18 is workspace-linked
from the existing shared/shape external source; build pins source/header SHA-256.
No shared source/API or version is modified. Scoped parser hooks use a 4 MiB arena;
no per-node allocation can exceed it. Hooks reset to cJSON defaults after parsing;
only this serial process owns their use. Concurrent calls are unsupported.

A transport uses one input buffer of at most 1 MiB plus a fixed session/cache and
4 KiB reply; one parser arena exists per request and is always released. No request
history payload copies are accumulated. The 64 MiB proposed overall foundation
budget is not approached by these fixed allocations; process RSS/system libraries
are separate and are not a hard OS memory sandbox. Future models need their own
accounted capacity admission. Qualification injects failure before arena allocation
and at every parser allocation of an ordinary replacement; response/refusal still
leaves accepted state intact. Transport allocation failure exits without mutation.

## Verification and next boundary

Strict and ASan/UBSan builds pass native lifecycle, parser allocation/refusal and
wire tests. Native tests cover depth/node/member boundaries, retry eviction and
revision exhaustion. Wire tests compare CLI/agent diagnostics; cover schema/type/
range/unknown/duplicate/nonfinite/Unicode failures, exact uint64 values, maximum
names and request bytes, rejected replacements, stream recovery and subsequent
successful replacement. Historical P0.1 lifecycle order/cleanup still passes.

Build helper recognizes owned compiler dSYM output and compiles the pinned donor
with a donor-only SDK deprecation exception. First-party warnings remain errors.
Compact proof is retained privately; disposable binaries are retired at closeout.

Stop before P0.3. Clock/run/step/pause/reset, observation history, scenario-file IO,
checkpoint/result persistence, physical particles and UI remain later checkpoints.

P0.4 now supplies bounded file persistence and frozen replay; see
[persistence contract](p04_persistence.md). Earlier stop/capability statements
above describe the historical checkpoint.
