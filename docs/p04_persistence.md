# Particle persistence formats

The opt-in `axial_three_sphere_coupled_plastic_v1` law selects v10 scenario,
checkpoint, and result artifacts. Checkpoint resume requires the matching engine
identity and profile version. The result reader inspects retained observations
without running the solver. A `.psr` recording is a separate presentation format.

The explicit Coulomb support and flight transition law selects v9. The isolated
event-Coulomb arrival law selects v8. Cold contact uses v6 and frictionless
contact uses v7. Mixed support and flight and shared-body simultaneous groups
are refused by the v8 arrival law. V6 contact artifacts carry quaternion,
spin, and contact diagnostics. V1–v5 profile codecs remain supported.

## Operations

| Operation | Args | Effect |
| --- | --- | --- |
| scenario_save | path | Publishes the accepted authored descriptor. |
| scenario_open | path, artifact_id | Validates and starts that descriptor at tick zero in a new live generation. |
| checkpoint_save | path | Publishes complete resumable clock state and retained history, bound to this engine build. |
| checkpoint_open | path, artifact_id | Validates engine/profile/state and restores numerical time/history. |
| result_export | path | Publishes frozen observations from a completed run. |
| result_open | path, artifact_id | Imports frozen observations for copied inspection in replay mode. |
| artifact_inspect | path | Read-only validation and identity/provenance inspection, without replacing the live session. |

Save/open/export are guarded mutations with the P0.2 instance, expected_revision
and request_id envelope. They each increment revision once on acceptance. The
accepted request cache binds operation, path and expected artifact identity, and
retains its accepted artifact ID for a duplicate reply. Failed requests consume
neither ID nor revision. A cached duplicate does not reread a subsequently changed
or deleted file; use artifact_inspect for its current state.

Save/open/export operations require the current live clock to be paused or complete. Saves
require an accepted live experiment. Result export requires completion. A frozen
result refuses run, step, pause, reset and save/export commands. Explicit replace,
scenario_open or checkpoint_open can start/restore a live experiment; no command
continues a solver from an observation result.

Inspect a file before opening it:

```json
{"schema":"particle_sim_command_v1","op":"artifact_inspect","args":{"path":"/private/tmp/my-experiment/checkpoint.psa"}}
```

Use its returned artifact ID and the current live session guards:

```json
{"schema":"particle_sim_command_v1","op":"checkpoint_open","instance":"CURRENT_INSTANCE","expected_revision":"0","request_id":"1","args":{"path":"/private/tmp/my-experiment/checkpoint.psa","artifact_id":"ID_FROM_ARTIFACT_INSPECT"}}
```

Changing content between inspection and open refuses as artifact_id_mismatch.
The input bytes and accepted state are preserved. Opening the wrong artifact kind
also refuses; changing its extension does not change its meaning.

## Meaning and identities

Scenario identity is SHA-256 of the admitted descriptor's fixed-order, compact
UTF-8 JSON representation. Name, profile, frame and exact decimal-string time
settings all participate. It is independent of filesystem location and producer
engine. No binary64 coefficients exist in the current zero-particle profile;
future coefficient-bearing formats must establish their own exact round trip.

Each artifact uses a versioned text header and JSON payload. The header declares
kind, producer engine ID, payload byte length and payload SHA-256. The artifact ID
hashes the entire file, including the header. Unknown schemas, duplicate keys,
invalid UTF-8, nonfinite values, changed/truncated bytes, mismatched descriptor
identity and invalid state/history refuse. Checksums identify content; files are
not signed or authenticated provenance.

The engine ID binds first-party source/build inputs, compiler/flags, and pinned
cJSON, core_sim exact-time and shared SHA-256 source/header inputs. A checkpoint
requires the exact current engine ID. Strict and sanitizer builds therefore have
different identities and refuse each other's checkpoints. There is no implicit
migration or tolerance relaxation. Scenarios and frozen results are portable across
engines that understand their exact admitted schema/profile.

Checkpoint payload includes the descriptor, source session/revision/request high-water
provenance, source generation, exact completed steps/ticks, paused/complete mode,
and every retained observation pair. Import validates contiguous sample indices,
clock-derived exact ticks, the required retained count and terminal-mode consistency.
It reconstructs clock/history values directly, without calling the advance path.
The current profile has no hidden material, particle ID, ledger or RNG state.
A future profile must add complete native state before claiming restart support.

Opening assigns a new *live observation generation* and retains the saved source
generation/session in origin provenance. Numerical clock values and history are
restored exactly; physical/native values do not get rounded or advanced. Session
instance, command revision/high-water and retry cache remain current, so old live
observation identities and command IDs cannot silently reappear. The saved transport
counters are provenance, not a request to rewind current protocol guards.

Exports made after an import bind their immediate parent artifact ID. Results also
bind source run identity (session plus generation), source revision, descriptor,
producer engine and every retained observation. A result contains the latest at
most 4096 observations, with their actual indices; it does not pretend to hold the
entire history of a longer run. Native checkpoints likewise preserve the complete
*retained* ring. Logical histories survive ring wrap and continued stepping.

## Solver-free result reader

A separate executable is built without lifecycle, mutable clock, advance or command
dispatch modules:

```sh
/private/tmp/your-owned-build/particle_sim_result_reader /absolute/path/result.psa
/private/tmp/your-owned-build/particle_sim_result_reader /absolute/path/result.psa 3
```

It validates the embedded descriptor/state/observations and prints copied JSON for
the latest or selected retained sample, clock bounds and producer/artifact identity.
It needs neither the original scenario/checkpoint files nor their producer engine
binary/source at read time. It links only read/codec/observation helpers and pure
exact-time/digest primitives. It does not run or resume a numerical engine. Exit 0
means success, 2 validation/IO refusal and 3 reader setup/output failure.

## Filesystem and resource contract

Paths must be absolute, shorter than 4096 bytes, with components at most 255 bytes,
no control characters or dot/empty components, and an existing parent directory.
Every parent is opened without following symlinks, as is the final input. Use
/private/tmp rather than the /tmp symlink. The program creates no parent folders.
Inputs must be regular files; symlinks, FIFOs and directories refuse without blocking.

Files are create-only. A private random sibling is exclusively created, fully
written, synced and closed; a no-replace link publishes the complete file. The
owned sibling is removed and the directory is synced. Occupied files, directories
and symlinks are preserved byte-for-byte. There is no overwrite operation.
Errors before publication leave accepted state unchanged and attempt to remove
the owned stage; the qualified failure cases leave no stage behind.
Once published, sync/cleanup status is returned in an accepted publication receipt:
directory_synced and temporary_removed. A post-publication sync uncertainty is never
reported as a refusal that might invite duplicate publication under a new ID.

Per-file limit 16 MiB, including header; bounded file JSON allows 32768 value nodes,
depth 16 and 64 object members. Command JSON remains 1 MiB/4096 nodes. Each parser uses
a 4 MiB arena; each read buffer is bounded before allocation. Encoding uses a 1 MiB
scratch ceiling, sufficient for all admitted 4096-record artifacts. Session/cache is
457496 bytes on the qualified local ABI. Even nested request/file decoding stays
below the 64 MiB owned-memory envelope; this is not an OS RSS sandbox. No allocation
occurs per simulated step, and no file references a mutable external payload.

## Qualification and stop

Strict and ASan/UBSan gates pass SHA vectors, native exact snapshot/state preservation,
97 file-parser allocation failures, arena/staging/allocation/write/sync/publication
refusals and the explicit post-publication sync receipt. Wire/file tests cover exact
continuation versus uninterrupted runs, all 4096 retained records, maximum uint64
time, UTF-8 names, independent Python SHA checks, malformed/checksummed-invalid
payloads, wrong engine/kind/identity, input preservation, filesystem refusals and
inclusive 16 MiB admission. The standalone reader has no advance/init/dispatch symbols
and reads results after the authored scenario file is removed.

The sanitizer lane additionally refuses the strict build's checkpoint and reads
its frozen result. Previous clock/schema/lifecycle qualification also passes.
Compact compiler/source/dependency identities and selected checkpoint/result examples
are retained privately for P0.5 review. Stop before P0.5 foundation qualification;
no particle numerics, UI, MCP, source commit, release or installation is included.
