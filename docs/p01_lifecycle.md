# P0.1 lifecycle qualification

2026-10-16. Headless scaffold only; no physical model.

`src/main.c` delegates to `particle_sim_app_main`. `src/app/lifecycle.c` owns
bootstrap → config_load → state_seed → subsystems_init → runtime_start → run_loop
→ shutdown. Bootstrap admits only help/capabilities/proof switches. Configuration
has no file input; state seeding establishes only host initialization state;
subsystems init has no solver/GUI. Runtime start allocates a tiny owned context;
run_loop verifies readiness and returns immediately. Shutdown frees/nulls it and
clears seeded state. CLI reporting occurs after cleanup.

Native test injection is private to the lifecycle API, not exposed in the CLI.
Tests fail before each of six pre-shutdown stages, checking prefix order, one
shutdown, cleared state and released runtime. The run-loop failure tests cleanup
after successful allocation. These do not simulate every OS allocation failure.
One hundred repeated lifecycles also pass under ASan/UBSan. No leak-sanitizer or
physical-accuracy claim is made.

Build helper accepts only empty or matching marked output roots, checks unexpected
contents/symlinks, compiles all translation units every time and records compiler,
flags and source hashes. No stale object reuse or recursive cleanup. It builds
both the CLI and native test; `test` runs the native test, and
`run-headless-smoke` separately checks CLI behavior. Aggregate commands rebuild
intentionally; direct test/binary commands may reuse the just-verified output.

Qualification order: strict compile; native lifecycle tests; CLI capability,
argument-refusal and proof smoke; separate ASan/UBSan compile/tests/smoke. Foreign
occupied-output refusal preserved a sentinel. Application wrote no runtime files.
All passed locally on Apple Silicon with Homebrew clang 22.1.8.

Source remains uncommitted; compact identities and logs are retained privately.
The verified disposable binaries were removed after tests exited. Rebuild for use.
P0.2 admission/dispatcher, P0.3 clock and P0.4 persistence remain unimplemented.
