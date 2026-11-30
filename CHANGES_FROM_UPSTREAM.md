# Changes from Standard Version MUMmer 4.0.1

Pursuant to Section 4 of the Artistic License 2.0, this document records how `kd-mummer4` (`0.1.0rc1`, codename `BeagleMUM`) differs from Standard Version `mummer4/mummer` `v4.0.1` (`eb734606f2d516f42a0e0dce7a116bfb88ec1ebf`).

## Renamed entrypoints for side-by-side coexistence

`kd-mummer4` installs its public entrypoints under `kd-*` names (`kd-mummer4`, `kd-nucmer`, `kd-promer`, `kd-mummer`, `kd-delta-filter`, `kd-show-coords`, `kd-show-snps`, `kd-show-diff`, `kd-show-aligns`, `kd-show-tiling`, `kd-dnadiff`) and keeps the internal MUMmer binaries and helper scripts isolated in a co-located `libexec/` directory. Installing `kd-mummer4` does not overwrite or prevent installing or running standard `mummer4`.

## Non-standard features and portability fixes

1. **New C++ launcher (`src/kd/kd_mummer4_main.cc`)**:
   - Adds `--doctor` to report build architecture, threading mode, host CPU/RAM, and internal binary presence.
   - Adds advisory `--memory-budget <SIZE>` to bound `nucmer` suffix-array chunking (`--batch`) and thread counts (`-t` / `-qthreads`) so large assemblies do not exceed laptop RAM. Explicit user `--batch` or `-t` flags always take precedence.
   - Adds `--version` reporting `kd-mummer4 0.1.0rc1 (mummer 4.0.1)`.
2. **Portable zero-autotools `Makefile` and pre-generated `src/umd/nucmer_cmdline.hpp`**:
   - Commits the official `v4.0.1` release tarball's Yaggo-generated `src/umd/nucmer_cmdline.hpp` so builds require only a C++17 compiler and `make` (no `autoconf`, `automake`, `libtool`, or `yaggo`).
   - Compiles at portable `-O3 -std=c++17` with static `libumdmummer.a` (zero `-march=native`, zero `-mcpu=native`, zero macOS `-bind_at_load` warnings), supporting default portable `std::thread` (`HAVE_OPENMP=0`) and opt-in OpenMP (`HAVE_OPENMP=1`, including macOS Homebrew `libomp`).
   - Generates relocatable Perl and shell helper scripts (`dnadiff`, `promer`, `mummerplot`, `delta2vcf`, `exact-tandems`) using `FindBin` / `dirname` instead of hardcoded install paths.
3. **ARM64 CAS yield hint (`include/mummer/dset.hpp`)**:
   - Adds `#elif defined(__aarch64__) || defined(__arm64__) __asm__ __volatile__ ("yield\n");` alongside the existing x86 `pause` hint in `DisjointSets::try_lock`.
4. **Upstream `promer.pl` bug fixes (`scripts/promer.pl`)**:
   - Fixes missing trailing `@` on `@BIN_DIR@`, `@LIBEXEC_DIR@`, and `@LIB_DIR@` so `promer` resolves its companion binaries instead of failing with literal `@BIN_DIR`.
   - Passes `-qthreads 1` when invoking `mummer` so translated query sequences stay in input order as required by `postpro` on multi-contig genomes.
5. **Upstream `--batch` double-suffix-array peak RAM fix (`src/umd/nucmer_main.cc`)**:
   - Calls `aligner.reset()` before `new mummer::nucmer::FileAligner(...)` across reference batches so the previous batch's suffix array is freed before the next batch's suffix array is allocated, preventing 2x peak RAM spikes during `--batch` / `--memory-budget` runs.

## Scientific algorithm parity

All core alignment, suffix-array construction, clustering, delta-filtering, and coordinate-reporting algorithms remain bit-identical to upstream `mummer4` `v4.0.1`.
