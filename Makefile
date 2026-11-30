BUILD_DIR ?= build
.PHONY: build run test run-headless-smoke test-p02 test-p03 test-p04 test-p05 test-p1a test-p1b test-p2a test-p2b corpus clean
build:
	python3 tools/build.py --output "$(BUILD_DIR)"
run: build
	"$(BUILD_DIR)/particle_sim" --capabilities
test: build
	"$(BUILD_DIR)/contact_rest_test"
	"$(BUILD_DIR)/contact_response_test"
	"$(BUILD_DIR)/contact_pairs_test"
	"$(BUILD_DIR)/lifecycle_test"
	"$(BUILD_DIR)/command_test"
	"$(BUILD_DIR)/clock_test"
	python3 tests/run_persistence_native.py "$(BUILD_DIR)/persistence_test"
	python3 tests/command_smoke.py "$(BUILD_DIR)/particle_sim"
	python3 tests/clock_smoke.py "$(BUILD_DIR)/particle_sim"
	python3 tests/run_persistence_smoke.py "$(BUILD_DIR)/particle_sim"
test-p02: test
test-p03: test
test-p04: test
test-p05: test run-headless-smoke
	python3 tests/corpus_smoke.py "$(BUILD_DIR)/particle_sim"
test-p1a: test-p05
	"$(BUILD_DIR)/particles_test"
	python3 tests/run_particles_smoke.py "$(BUILD_DIR)/particle_sim"
test-p1b: test-p1a
	"$(BUILD_DIR)/boundaries_test"
	python3 tests/run_boundaries_smoke.py "$(BUILD_DIR)/particle_sim"
test-p2a: test-p1b
	"$(BUILD_DIR)/airflow_test"
	python3 tests/run_airflow_smoke.py "$(BUILD_DIR)/particle_sim"
test-p2b: test-p2a
	"$(BUILD_DIR)/physics_field_test"
	python3 tests/run_physics_field_smoke.py "$(BUILD_DIR)/particle_sim" "$(PRODUCER_BUILD)"
corpus: build
	python3 tools/run_corpus.py --binary "$(BUILD_DIR)/particle_sim" --output "$(CORPUS_DIR)"
run-headless-smoke: build
	python3 tests/smoke.py "$(BUILD_DIR)/particle_sim"
clean:
	@echo "No automatic cleanup. Remove only verified task-owned disposable output explicitly."
	@exit 2

# macOS native read-only viewer. Use fresh, separate absolute output roots.
viewer:
	python3 tools/build_viewer.py --backend "$(BUILD_DIR)" --output "$(VIEWER_BUILD)"

# Discovery-only gate; no contact response/profile is admitted.
.PHONY: test-p4b
test-p4b: build
	"$(BUILD_DIR)/contact_pairs_test"

.PHONY: test-p4c
test-p4c: build
	"$(BUILD_DIR)/contact_response_test"

.PHONY: test-p4d
test-p4d: build
	"$(BUILD_DIR)/contact_rest_test"

.PHONY: test-p4e
test-p4e: build
	python3 tests/p4e_wire.py "$(BUILD_DIR)/particle_sim" "$(BUILD_DIR)/particle_sim_result_reader" "$(P4E_OUTPUT)"
