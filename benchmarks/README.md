# Grayscale benchmark suite

Real-shaped Grayscale programs, timed end to end. Run with:

```
make selfhost benchmark
```

This builds `gray`, generates input fixtures, compiles and runs each workload,
prints the results, and writes `benchmarks/results.json`.

When a saved `benchmarks/results.json` exists, three tables print in this order:

1. **Prior to Latest**: the saved run's medians, printed before the suite starts.
2. **Latest Run**: the run that just executed, printed row by row as each workload
   completes.
3. **Difference (Latest subtracted by Prior to Latest)**: per workload, the
   absolute difference and percentage for `compile_ms`, `run_ms` and `bin_kb`,
   for example `-7.7 (-4.0%)`. A negative value means Latest is faster or smaller.

With no saved `results.json`, only the Latest Run table prints, followed by
`No run prior to Latest`. All three tables use medians.

These are **Grayscale-only absolute numbers** — how fast the compiled binaries
run, how long `gray build` takes to compile them, and how big the binaries are.
There is no C/Go/Rust baseline, no ratio, no regression gate, and no CI job.
POSIX only; the `make` target prints a notice and exits 0 on Windows.

## Workloads

| Name | Bound by | What it does | Exercises |
|------|----------|--------------|-----------|
| `json_roundtrip` | stdlib | Decode a large JSON array to `#json` structs, re-encode, repeat | json, structs, arrays, strings, arenas |
| `raytracer` | language | Render a small fixed scene to an in-memory buffer | float math, structs, recursion |
| `lexer` | language | Tokenize a large generated source file | char/byte scanning, string building |
| `life` | language | N generations of Game of Life on a fixed grid | integer arrays, tight loops, copy semantics |
| `kvstore` | stdlib | Replay a generated SET/GET/DEL log against a map | `map[string:string]`, string splitting |
| `sha256` | stdlib | Hash a large generated blob in chunks, many times | crypto, io, string slicing |
| `vm` | language | Run the dillo64 stack VM on three cores through a multiply-accumulate loop split across three modules, then fault a fourth | distinct aliases, `when` dispatch, `(T, Error)` returns, multi-module calls, struct functions, maps, `u128` math, generics |
| `compile_stress` | language | Time `gray build` on a large generated `.gray` file | full compiler pipeline (compile phase only) |

## Layout

```
benchmarks/
  README.md      this file
  run.gray       orchestrator: builds, times, writes results.json, prints the tables
  gen.gray       writes deterministic fixtures into .gen/
  runner.c       ~90-line CLOCK_MONOTONIC stopwatch, compiled once by run.gray
  workloads/     the workload .gray sources (git-tracked)
  .gen/          generated fixtures + built binaries (gitignored)
  results.json   latest run, read as Prior to Latest by the next run (gitignored)
```

`runner.c` runs a command `K` times after one discarded warmup and reports
min / median / mean wall time. `cc` is the only tool assumed present —
`date +%N`, `python3`, and `hyperfine` are not.

`run.gray` wipes `.gen/` at the start of every run and regenerates it; the
fixtures are deterministic and rebuild in under a second, so there is nothing
to cache or clean up by hand.

## Running one workload

The workload sources are ordinary programs. Build and run one directly:

```
gray build benchmarks/workloads/lexer.gray -o /tmp/lexer && /tmp/lexer
```

If `BENCH_GEN` is not set, a workload looks for fixtures in `benchmarks/.gen/`
relative to its own location, so generate them once first with
`gray build benchmarks/gen.gray -o /tmp/gen && /tmp/gen` from the repo root (or any prior `make selfhost benchmark`).

## Knobs

| Env var | Default | Effect |
|---------|---------|--------|
| `BENCH_RUNS` | 5 | Run-phase iterations per workload |
| `BENCH_COMPILE_RUNS` | 3 | Compile-phase iterations per workload |
| `GRAY` | `../gray` | Compiler binary to benchmark |
| `GRAY_CC` | gray's pick (`CC`, then `clang`, `gcc`, `cc`) | C compiler `gray build` uses; recorded in the output and `results.json` |
| `BENCH_GEN` | `benchmarks/.gen` | Fixture directory a workload reads |

## results.json

```json
{
  "timestamp": "...", "commit": "...", "gray_version": "...",
  "c_compiler": "...", "c_compiler_version": "...",
  "machine": { "os": "...", "arch": "...", "kernel": "...", "cpu": "...", "cores": 8 },
  "config": { "run_runs": 5, "compile_runs": 3 },
  "workloads": [
    {
      "name": "life",
      "compile_ms": { "min": 0.0, "median": 0.0, "mean": 0.0 },
      "run_ms":     { "min": 0.0, "median": 0.0, "mean": 0.0 },
      "binary_bytes": 0
    }
  ]
}
```

`run_ms` is `null` for `compile_stress`.
