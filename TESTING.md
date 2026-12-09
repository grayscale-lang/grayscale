# Grayscale Language Testing Guide

## Quick Start

To run the full test suite, use:

```bash
make selfhost test
```

Every `make` target takes the compiler first. `make selfhost <target>` tests the compiler written in Grayscale (`selfhost/`), which is the one to use; `make grayc <target>` tests the C compiler (`grayc/`), which exists to build `selfhost`. `test-unit`, `test-e2e`, `test-ubsan` and `test-asan` exercise the C compiler only, so they work only with `grayc`. Run `make help` for the full list.

---

## Compiler Tests

The Grayscale compiler has a comprehensive test suite written in C, located in `grayc/tests/`.

### Unit Tests

Unit tests validate individual compiler components:

- **Lexer Tests** (`grayc/tests/test_lexer.c`): Token scanning, keyword recognition, literal formats, comment handling, attribute tokens, operator disambiguation, and edge cases.
- **Parser Tests** (`grayc/tests/test_parser.c`): Declarations, imports, control flow, structs, enums, function references, attributes, map/array types, visibility, grouped params, compound assignments, and parser error codes.
- **Typechecker Tests** (`grayc/tests/test_typechecker.c`): Scope management, type resolution, expression inference, built-in return types, error detection, enum/map type resolution, bigint types, and error code coverage.
- **Module Table Tests** (`grayc/tests/test_module_table.c`): Per-module symbol table — scope creation, file-to-module attribution, qualified/unqualified resolution, visibility, aliases, and name mangling.
- **Util Tests** (`grayc/tests/test_util.c`): Arena allocator (create, alloc, alignment, multi-block, oversized, strdup/strndup), growable buffer (create, append, growth, formatting, indentation), and scope (lookup, define/update, hash rebuild, many symbols, immutability).
- **Runtime Tests** (`grayc/tests/test_runtime.c`): GrayArena (create, alloc, alignment, multi-block, oversized, reset, usage, scope save/restore, nested scopes), GrayString (lit, new, eq, concat, format, c_string_dup, empty), GrayArray (new, push, growth, set, from, typed macros, copy, multiple element sizes), and GrayMap (new, i64/string keys, has, remove, overwrite, clear, insertion order, rehash, copy, float normalization).
- **Panic Tests** (`grayc/tests/test_panics.c`): Fork-based tests that verify runtime panic codes (P-codes) are correctly emitted. Covers sized arithmetic overflow, encoding (base64/hex), array/string bounds, math domain errors, strconv, random, range length, time, strings, builtins, IO, bigint casts, and bigint parsing.
- **Stdlib Tests** (`grayc/tests/test_stdlib.c`): Unit tests for stdlib modules and builtin conversions — strings (case, trim, search, transform, split/join, chars, classification), arrays (modify, access, query, transform, computation, sort), maps (keys/values, membership, equality, merge), math (arithmetic, rounding, powers, logs, trig, properties, factorial/gcd/lcm/prime), fmt (padding, center, hex/binary/octal, float formatting), encoding (base64, hex, URL encode/decode with roundtrip), strconv (parsing, result variants, formatting, query), json (encode/decode, validation, pretty-printing, result variants, roundtrip), io (file read/write, append, line/byte IO, directories, path manipulation, result variants), regex (validation, match, find/find_all, replace, split, result variants), random (seeded reproducibility, range bounds, shuffle, sample), mem (arena usage, reset, raw copy/zero/set), runtime (arena and heap usage, call depth, function names), and builtins (to_string and string_to conversions, UTF-8 helpers).

### End-to-End Tests

E2E tests (`grayc/tests/test_codegen.c`) compile Grayscale programs, run them, and verify output. Covers variables, control flow, functions, data structures, string features, structs, enums, maps, pointers, runtime checks, and more.

**Running:**

```bash
# From repo root
make grayc test-unit   # unit tests (lexer + parser + typechecker + module_table + util + runtime + panics + stdlib)
make grayc test-e2e    # e2e codegen tests

# Individual test suites (from grayc/)
./grayc/tests/test_lexer
./grayc/tests/test_parser
./grayc/tests/test_typechecker
./grayc/tests/test_module_table
./grayc/tests/test_util
./grayc/tests/test_runtime
./grayc/tests/test_panics
./grayc/tests/test_stdlib
./grayc/tests/test_codegen
```

### Integration Tests

Integration tests compile and run `.gray/.grayscale` programs end-to-end through the full compiler pipeline.

**Structure:**

- `integration-tests/pass/core/` — Core language feature tests covering arrays, control flow, structs, enums, maps, pointers, named returns, type inference, builtins, C interop, bigint types, generics, and more.
- `integration-tests/pass/stdlib/` — Stdlib module tests covering all stdlib modules.
- `integration-tests/pass/new/` — Project template tests (basic, cli, lib, multi, server_minimal, server_normal, client_minimal, client_normal).
- `integration-tests/pass/warnings/` — Warning detection tests covering all W-code warnings.
- `integration-tests/pass/multi-file/` — Multi-file import tests covering imports, aliases, structs, enums, private visibility, transitive imports, directory imports, and more.
- `integration-tests/pass/stress/` — Stress tests (core and stdlib).
- `integration-tests/fail/errors/` — Error detection tests covering compiler error codes (E1xxx–E9xxx) and runtime panics.
- `integration-tests/fail/multi-file/` — Multi-file error detection tests covering cross-module type errors, private access violations, circular imports, and module-level visibility.
- `integration-tests/pass/test-command/` and `integration-tests/fail/test-command/` — Tests for `gray test` and its `#test` functions.
- `integration-tests/pass/check-directory/` and `integration-tests/fail/check-directory/` — Tests for `gray check` on a directory.

**Running:**

```bash
make grayc test-integration
make selfhost test-integration

# Run the runner directly
./grayc/grayc scripts/run_tests.gray -o run_tests.bin && ./run_tests.bin && rm run_tests.bin
```

### Sanitizer Tests

ASan (AddressSanitizer) and UBSan (Undefined Behavior Sanitizer) builds catch memory bugs and undefined behavior.

```bash
# UBSan — runs on all platforms
make grayc test-ubsan

# ASan + UBSan — Linux recommended
make grayc test-asan
```

### Testing with a Specific Compiler

Two environment variables choose the compiler, and they apply to different suites:

- `GRAY_CC` is the compiler that builds user programs. It applies to `make grayc test-integration`, `make selfhost test-integration` and `make grayc test-e2e`.
- `CC` is the compiler that builds `grayc` itself. It applies to `make grayc test-unit` and the sanitizer suites.

```bash
GRAY_CC=gcc-11 make grayc test-integration
GRAY_CC=clang  make grayc test-e2e
GRAY_CC=tcc    make selfhost test-integration

CC=gcc-11 make grayc test-unit
CC=clang  make grayc test-ubsan
```

Run `make clean` when you switch compilers. Object files built by one compiler do not link with another's, and `make` does not rebuild them when `CC` changes.

TinyCC does not support the sanitizers. Homebrew GCC on macOS does not ship with the sanitizer libraries, so use `clang` for `test-ubsan` and `test-asan` there.

### Vendored Dependency Checks

`scripts/check_vendor.gray` verifies the recorded SHA256 of every third-party C
source file under `grayc/src/vendor/` against `grayc/src/vendor/MANIFEST.toml`
and reports OSV.dev advisories for each pinned version. It exits non-zero on a
hash mismatch, a missing file, or a tracked-directory file the manifest does not
list; advisories are informational and do not fail it.

```bash
./grayc/grayc scripts/check_vendor.gray -o check_vendor.bin && ./check_vendor.bin && rm check_vendor.bin
```

---

## Running Everything

```bash
make selfhost test
```

This builds the compiler, then runs the integration tests with it. `make grayc test` builds the C compiler and runs its unit tests, e2e tests, and integration tests in sequence.

---

## CI

Tests run automatically on every pull request to `main` via GitHub Actions:

| Job | Platform | What runs |
|-----|----------|-----------|
| `selfhost` | Ubuntu, macOS | build, `check-error-codes`, `gray verify`, `gray fmt --check`, integration tests, stray-binary check |
| TinyCC | Ubuntu | `selfhost` integration tests with `GRAY_CC=tcc` |
| Clang | Ubuntu | `selfhost` build and integration tests with `CC=clang` |
| `grayc` | Ubuntu, macOS | unit, e2e and integration tests, plus UBSan (and ASan on Ubuntu) |
| Windows | Windows | disabled until MinGW is replaced by TinyCC |

CI workflow: `.github/workflows/ci.yml`

A separate **Vendor Audit** workflow (`.github/workflows/vendor-audit.yml`) runs
`check_vendor` monthly, on manual dispatch, and on any pull request that
touches `grayc/src/vendor/**` or the check script.

---

## Windows

```bash
make grayc test-unit       # C unit suites
make grayc test-e2e        # end-to-end codegen tests
make grayc test-integration # integration tests (runs via scripts/run_tests.ps1)
```

Or, with no POSIX shell:

```powershell
.\scripts\test.ps1                 # unit suites
.\scripts\test.ps1 -KeepBinaries   # leave the test .exe files in place
```

`test_panics` is the one suite that does not run on Windows: it forks a child
process per case to capture the panic, and Windows has no `fork`. The runner
prints an explicit `SKIPPED` line for it rather than omitting it, so the gap is
visible in the output.

See [Building from Source -> Windows](CONTRIBUTING.md#windows) for setup.
