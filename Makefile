# =====================================================================
# librtsync root Makefile (POSIX Real-Time Synchronization Library)
# ENSAH - GI-GL S5 - Mini-Projet n°8
# =====================================================================

BUILD_DIR ?= build

.PHONY: all build test examples bench doc clean help

all: build

build:
	cmake -B $(BUILD_DIR) -S .
	cmake --build $(BUILD_DIR)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

examples: build
	cmake --build $(BUILD_DIR) --target example_sensor_pipeline example_control_loop

bench: build
	cmake --build $(BUILD_DIR) --target bench_sync bench_queue
	@echo "=== Running Synchronization Benchmarks ==="
	@$(BUILD_DIR)/bench_sync || $(BUILD_DIR)/bench_sync.exe
	@echo "=== Running Queue MPMC Benchmarks ==="
	@$(BUILD_DIR)/bench_queue || $(BUILD_DIR)/bench_queue.exe

doc:
	doxygen Doxyfile
	@echo "Documentation generated under docs/html/index.html"

clean:
	cmake -E remove_directory $(BUILD_DIR)
	cmake -E remove_directory docs/html
	cmake -E remove_directory docs/latex

help:
	@echo "Available targets:"
	@echo "  all      - Build librtsync and all binaries (default)"
	@echo "  test     - Run the 7 unit test suites via ctest"
	@echo "  examples - Build usage examples"
	@echo "  bench    - Build and execute latency & throughput benchmarks"
	@echo "  doc      - Generate HTML documentation with Doxygen"
	@echo "  clean    - Remove build artifacts and generated documentation"