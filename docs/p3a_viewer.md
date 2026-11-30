# P3a copied-result inspection

P3a supplies validated copied snapshots and exact retained-time/particle/ledger/
provenance inspection for v1–v5 results and checkpoints. No numerical state is
advanced by rendering; opening a checkpoint does not resume it. Scenario artifacts
are refused, and failed opens preserve the current snapshot and inspection state.

For the current viewer, see the [build guide](building.md) and the
[experiment workspace guide](basic_usability.md).

Artifact formats, exact clock bounds, history gaps and physical profile admission
remain unchanged. No interpolation or full-history reconstruction is implied.
