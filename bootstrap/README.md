# Stage 0 snapshot evaluation (#3755)

Use one compressed C snapshot as the candidate for native CI verification.
Keep the default bootstrap unchanged until the supported hosts can build and
run it. A snapshot needs one artifact per seed revision and uses the C
toolchain already required by the runtime. Prebuilt compilers save the local
C compilation step but require separate binaries for each host and ABI.

## Reproduce on macOS ARM64

The experiment used revision `90c1f6dad8e6c34515fb3b083d932ec543c02b51`.
On the machine producing the snapshot, run the standalone compiler from
the repository root with the relative input path shown below.

```sh
selfhost/build/selfhost_grayc.bin build selfhost/driver/main.gray -c -q all -o seed.c
shasum -a 256 seed.c
```

The uncompressed file was 9,651,849 bytes (about 895 KB with gzip).
Its SHA-256 was `6384ad50adcce685c407802bed4eb3b98a488eaec39b17f203239bb50f661093`.
This records the experiment only. No seed is published or pinned by the build.

Copy only seed.c into a clean checkout of that revision. The shared library
needs grayc/Makefile and the runtime, stdlib, util and vendor directories under
grayc/src, including the SQLite amalgamation. The experiment omitted the
handwritten compiler sources and executable entirely.

```sh
make -C grayc libgrayrt.a
cc -std=c11 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -D_DARWIN_C_SOURCE \
  -DGRAY_GENERATED_C=1 -ffp-contract=off -fbracket-depth=4096 \
  -ffunction-sections -fdata-sections -O0 \
  -isystem grayc/src/runtime -isystem grayc/src/stdlib -isystem grayc/src \
  seed.c grayc/libgrayrt.a -Wl,-dead_strip -lm -o seed.bin
make selfhost build SEED=./seed.bin
selfhost/build/selfhost_grayc.bin build selfhost/driver/main.gray -c -q all -o final.c
cmp seed.c final.c
```

Apple Clang 17 built the seed. Stage 2 matched the conventional build
byte for byte, reproduced seed.c exactly, and the packaged CLI compiled a
program that printed 42 with a fresh cache.

## Cross-target evidence

Zig 0.16.0 compiled the unchanged seed.c with the same compile flags and
`-target x86_64-linux-gnu` or `-target x86_64-windows-gnu`. Each target
used a clean runtime tree with `CC="zig cc -target $target"` and
`UNAME_M=x86_64`. Set `OS=Windows_NT` for Windows. Link with
`-Wl,--gc-sections -lm` and the target archive, adding `-lpthread -ldl`
on Linux or `-lws2_32 -lbcrypt` on Windows.

Linux linked an x86-64 ELF executable. On Windows the runtime build failed
in grayc/src/stdlib/io.c because is_link is called before its static
declaration. The failure occurs while building the runtime independently
of seed.c.

In a disposable Windows runtime tree, adding a forward declaration for
`is_link` and rebuilding the object archive with `zig ar rcs` exposed a
second blocker. Zig could not link `strptime` from the runtime time module.
Verify this with native MinGW-w64 before attributing it to Windows generally.
No runtime changes were made to the repository.

Neither cross target was executed. Before switching defaults, run the
seed, both compiler stages and a CLI smoke test on native Linux and Windows.
Compare failures against the conventional bootstrap on each host. Keep
platform binaries as a fallback if a target cannot use the same generated C.
