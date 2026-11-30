# Third-Party Notices for kd-mummer4 (BeagleMUM)

This package (`kd-mummer4` 0.1.0rc1, internal codename `BeagleMUM`) is a Modified Version derived from `mummer4/mummer` under the Artistic License 2.0. Upstream copyright notices, license text, and acknowledgements are preserved verbatim in `LICENSE.md`, `COPYRIGHT`, and `ACKNOWLEDGEMENTS`.

Pursuant to Section 4 of the Artistic License 2.0, all changes from the Standard Version are documented in `CHANGES_FROM_UPSTREAM.md`, the package is distributed under a distinct name (`kd-mummer4` / `kd-nucmer`), and installation does not interfere with installing or running the Standard Version (`mummer4`).

## Upstream and Bundled Components

1. **MUMmer 4** (`v4.0.1`, commit `eb734606f2d516f42a0e0dce7a116bfb88ec1ebf`)
   - Source: https://github.com/mummer4/mummer
   - Authors: Guillaume Marcais, Arthur L. Delcher, Adam M. Phillippy, Rachel Coston, Steven L. Salzberg, Aleksey Zimin, and contributors (see `ACKNOWLEDGEMENTS`)
   - License: Artistic License 2.0 (see `LICENSE.md`)

2. **libdivsufsort / compactsufsort headers** (`include/compactsufsort/`)
   - Source: Bundled in upstream `mummer4/mummer` `v4.0.1`
   - Copyright: Yuta Mori (libdivsufsort, MIT License) and MUMmer 4 contributors
   - License: MIT License / Artistic-2.0

3. **DisjointSets lock-free union-find** (`include/mummer/dset.hpp`)
   - Source: Bundled in upstream `mummer4/mummer` `v4.0.1`
   - Author: Wenzel Jakob
   - License: Permissive / upstream bundled under `mummer4`

4. **Jellyfish parser & thread_pipe headers** (`include/jellyfish/`, `include/thread_pipe/`)
   - Source: Bundled in upstream `mummer4/mummer` `v4.0.1`
   - Author: Guillaume Marcais (included directly in `mummer4` under Artistic-2.0)

5. **Optional OpenMP runtime (`libomp`, only when compiled with `HAVE_OPENMP=1`)**
   - Default build (`HAVE_OPENMP=0`) uses standard C++17 `std::thread` and POSIX threads with zero external library linkage beyond system `libc++`/`libstdc++` and `libpthread`.
   - Opt-in `HAVE_OPENMP=1` on macOS links Homebrew LLVM `libomp` (Apache-2.0 WITH LLVM-exception).
