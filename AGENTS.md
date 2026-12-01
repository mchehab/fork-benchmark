# Repository Guidelines

## Project Structure

This repository provides an external benchmark for CSB (`~/csb`) to measure process-launch throughput under concurrent workers, approximating LLM agent fork workloads. It compares `fork`, `posix_spawn`, and `vfork` with static and dynamic executables. It is a process-creation proxy, not an LLM inference or end-to-end agent benchmark. Code is in `src/forks_test.c`; `src/ls_static.c` is the helper for static cases. `Makefile` builds into generated `bin/`, and `run` launches one case. Do not commit generated binaries.

## Build and Development Commands

- `make` builds all six benchmark variants and the static helper.
- `make clean` removes generated binaries under `bin/`.
- `./run fork-dynamic --duration 2 --workers 4` builds and runs one case. Names are `fork`, `posix_spawn`, or `vfork`, each with `-dynamic` or `-static`.
- `./bin/forks_test-fork-dynamic --duration 2 --workers 4` runs an already-built variant directly.

Build on the target machine with a POSIX C compiler and pthread support; static cases also require static system libraries. `CC` and `CFLAGS` can be overridden for `make`; `run` honors `CC`.

## CSB Integration and Benchmark Semantics

Keep `key=value;` output compatible with CSB's parser. Case names and executable paths are used by CSB configs in `config/bm-external/forks_test/`; coordinate interface changes with those configs and `doc/bm-external/forks_test.md`. Keep duration, worker synchronization, and child commands consistent across process APIs. Document workload changes that may shift throughput; do not present results as end-to-end LLM agent performance.

## Coding Style

Use C11 and match the existing style: tabs for indentation, braces on their own lines for functions and control blocks, descriptive `snake_case` identifiers, and uppercase names for macros. Keep compiler warnings clean; the normal build enables `-Wall -Wextra -Werror`. Preserve SPDX license headers in source files.

## Testing

No standalone test framework is configured. For C or build changes, run `make` and smoke-test affected variants, e.g. `./run posix_spawn-static --duration 1 --workers 1`. Check parseable output and usage errors for invalid arguments. For measurement changes, compare affected cases with the same worker count and duration and report expected metric shifts.

## Commits and Pull Requests

Git history is unavailable in this checkout, so no established commit format can be confirmed. Use a short imperative subject, such as `Add validation for worker count`. Pull requests should explain the benchmark or build behavior changed, include the commands used to validate it, and note platform-specific requirements or changes to reported metrics.
