# Installing this fork of BioDynaMo

This fork (see [SKUNKWORKS.md](SKUNKWORKS.md)) can take every dependency from a community-maintained package
ecosystem. That is the recommended way to install it:

| Method | Dependencies come from | Status |
| --- | --- | --- |
| **conda-forge** (recommended) | conda-forge, through `environment.yml` | Linux and macOS (Apple Silicon); tested by the Conda CI workflow |
| Spack | Spack, for HPC clusters | Supported by the same CMake option; not yet tested in CI |
| Upstream method | `prerequisites.sh`, Homebrew or apt, and prebuilt ROOT and ParaView bundles downloaded from CERN | Linux only. On macOS it stopped working on 15 October 2026, when Homebrew disabled `python@3.9` (see *Upstream method*) |

With conda-forge or Spack, CMake runs with `BDM_SYSTEM_DEPENDENCIES=ON`: it takes ROOT, ParaView, Python, MPI and
the other libraries from the active environment, and downloads nothing. The option is switched on automatically
when the active conda environment contains ROOT; `-DBDM_SYSTEM_DEPENDENCIES=ON` or `OFF` overrides that.

ROOT is still needed for now. It is a temporary bridge, which the fork's ROOT-free I/O removes (see the plan in
SKUNKWORKS.md); after that, `root` simply disappears from `environment.yml`.

## conda-forge

You need a conda installer: [Miniforge](https://github.com/conda-forge/miniforge) (recommended), Mambaforge or
micromamba. On macOS, also install Apple's command line tools: `xcode-select --install`.

```bash
git clone https://github.com/markomanka/biodynamo.git
cd biodynamo
conda env create -f environment.yml        # or: mamba env create / micromamba create
conda activate biodynamo
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
source build/bin/thisbdm.sh                 # in each new shell, after conda activate
bdm config
```

What the environment contains:

| Package | Role |
| --- | --- |
| `c-compiler`, `cxx-compiler`, `cmake`, `ninja`, `make`, `git`, `pkg-config` | Toolchain: GCC on Linux, Clang on macOS |
| `llvm-openmp`, `openmpi` | Shared-memory (OpenMP) and distributed (MPI) parallelism |
| `libboost-devel` | Boost-based behaviours, such as `RegulatoryNetwork` |
| `python` | Python 3.11 or later; ROOT and ParaView are built against it |
| `root` | ROOT 6.36 or later; temporary |
| `paraview` | ParaView 6.2 or later, with Qt 6 and legacy Catalyst for in-situ visualization; optional |
| `hdf5`, `lz4-c`, `pyyaml` | For abm-io (`-Dabmio=ON`); HDF5 in its build without MPI |
| `tbb-devel`, `eigen`, `expat`, `liblzma-devel`, `fast_float`, `exprtk` | Development files that ParaView's and VTK's CMake packages look for, which conda-forge does not install with them; only needed with ParaView |
| `libxslt` | `xsltproc`, which ParaView uses to document BioDynaMo's ParaView plugin; only needed with ParaView |

Optional additions:

- **Without ParaView:** delete the `paraview` line and the packages listed under it before
  creating the environment, and add `-Dparaview=OFF` to the `cmake` command.
- **NUMA awareness** (Linux, multi-socket servers): `conda install -c conda-forge libnuma` before running `cmake`.
  Without it, NUMA support is switched off with a message.
- **Memory checks** (Linux): `conda install -c conda-forge valgrind`.
- **abm-io** (for developers; see below): `-Dabmio=ON`.

To update the environment after `environment.yml` changes: `conda env update -f environment.yml --prune`.

### With abm-io

[abm-io](https://github.com/markomanka/abm-io) will replace ROOT's input and output (step 3 of
[SKUNKWORKS.md](SKUNKWORKS.md)). So far BioDynaMo only describes its agents and behaviors, and those of a model, to
abm-io, so **there is nothing in it yet for simulations**: checkpoints still go through ROOT. BioDynaMo neither
downloads nor builds it. Install it first, in the same environment, with the Clang its generator needs, then
name its prefix:

```bash
conda install -c conda-forge clangxx=18 python-clang=18
git clone https://github.com/markomanka/abm-io.git ../abm-io
git -C ../abm-io checkout d24168eb27c373e438361f1b1173e6d63afe713e
cmake -G Ninja -S ../abm-io -B ../abm-io/build -DCMAKE_BUILD_TYPE=Release \
  -DABMIO_BUILD_TESTS=OFF -DABMIO_BUILD_BENCHMARKS=OFF -DCMAKE_INSTALL_PREFIX=$PWD/../abm-io/install
cmake --build ../abm-io/build --parallel && cmake --install ../abm-io/build
cmake -B build -Dabmio=ON -DCMAKE_PREFIX_PATH=$PWD/../abm-io/install
cmake --build build --parallel
```

Use that commit, the one the Conda CI tests: the released 0.5.1 has a declaration that GCC refuses, and before its 1.0
abm-io may change its file format and its interface. GCC still compiles everything on Linux; Clang is only asked for
its include directories. Keep both Clang packages at one major version, and on macOS at that of the
environment's compiler.

A model built on such a BioDynaMo is described too, by `bdm_add_executable`, and the compiler checks that each
of its agents and behaviors can be saved. This adds about 40 seconds to a build. Each header with an agent or a behavior
must include what it uses, because it is read alone. A member abm-io cannot save, such as a ROOT histogram or a `const`
member, stops the build; `-Dabmio=OFF` in the model leaves the description out.

## Known issues

- **macOS, ParaView from conda-forge (resolved, October 2026):** build 1 of conda-forge's ParaView 6.2.0 for
  Apple Silicon linked a library that no package ships (`libvtkcgns`), so programs loading ParaView stopped at
  start-up with "Library not loaded: libvtkcgns". Build 2 fixes it
  ([conda-forge/paraview-feedstock#342](https://github.com/conda-forge/paraview-feedstock/issues/342)). An
  environment created before needs updating: `conda env update -f environment.yml --prune`.

- **macOS, ROOT's interpreter with a macOS 15 or newer SDK (October 2026):** conda-forge's ROOT 6.40.04 cannot
  build its module for `<stdint.h>` when the active macOS SDK is 15.x or 26.x ("libc.modulemap: header 'stdarg.h'
  not found"): its module map expects `stdarg.h` among the SDK's headers, which these SDKs no longer ship. With a
  macOS 14 SDK it works; another SDK of version 15 or 26 does not help. Reported on 30 October 2026 as
  [conda-forge/root-feedstock#396](https://github.com/conda-forge/root-feedstock/issues/396); by 15 November it had
  received no reply.

  What it affects is whatever makes ROOT's interpreter read headers while running.

  **Simulations and the ParaView export are not affected** on `master` since November 2026 (pull request #35):
  creating the ParaView adaptor and exporting agents no longer use the interpreter. This was planned for step 3 of
  `SKUNKWORKS.md` and was brought forward, because the upstream report had no reply and current versions of macOS
  and Xcode come without a macOS 14 SDK. The macOS CI runs the ParaView tests and an export from a project outside
  the tree with the active SDK (15.5) and no 14 SDK, and fails if the dependency comes back. Version 1.06 as tagged
  still has the limitation: there the ParaView export needs a macOS 14 SDK.

  **ROOT's notebook kernel is still affected:** it interprets every cell, so it very likely fails in the same way;
  it has not been tested on macOS. Step 2 of `SKUNKWORKS.md` replaces it with the `xeus-cpp` kernel, as planned,
  and it is not worked around before then. Where a macOS 14 SDK is installed, for instance under
  `/Library/Developer/CommandLineTools/SDKs`, point `SDKROOT` at it before starting notebooks. `thisbdm.sh` checks
  the active SDK when it is sourced and, if it is too new, says what is and is not affected and prints the `export
  SDKROOT=...` line for the 14 SDK it finds, or says that none is installed. It does not set `SDKROOT` itself,
  because that variable also steers compilers.

  One failed attempt damages the environment. When the interpreter tries to read headers with SDK 15 or newer, it
  rebuilds a module file inside the conda environment (`lib/_Builtin_stdint.pcm`) and leaves it broken; later runs
  then fail even with a macOS 14 SDK ("'__stdarg_header_macro.h' file not found"). This was seen in the CI.
  Creating the environment again gives a clean one.

  In-situ visualization is not supported on macOS, as in upstream.

- **Linux, ParaView with Abseil 20260817 (November 2026), resolved:** with ROOT in the environment, solvers
  fell back to ParaView 6.2.0 builds 0 and 1, which used symbols of Abseil 20260526 without requiring that
  version, and failed with "undefined symbol: _ZN4absl..." next to Abseil 20260817; `environment.yml` pinned
  `libabseil=20260526`. By 11 December 2026 both causes were gone: those builds now require Abseil 20260526
  ([paraview-feedstock#348](https://github.com/conda-forge/paraview-feedstock/issues/348), through
  conda-forge-repodata-patches-feedstock#1341), and ROOT 6.40.04 build 2 requires gl2ps 1.4.3
  ([root-feedstock#397](https://github.com/conda-forge/root-feedstock/issues/397)). The pin was removed; the
  environment now resolves to ParaView 6.2.1, VTK 9.7.2 and Abseil 20260817 on linux-64 and osx-arm64.

## Spack

```bash
spack env create biodynamo
spack env activate biodynamo
spack add cmake ninja openmpi boost python root paraview+python
spack install
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DBDM_SYSTEM_DEPENDENCIES=ON
cmake --build build --parallel
```

BioDynaMo needs ROOT's Geom, Gui and GenVector libraries, and ParaView's Catalyst, PythonCatalyst and
VTKExtensionsIOCore modules. This path is not yet tested in CI; please report problems.

## Upstream method

Follow BioDynaMo's [installation guide](https://biodynamo.org/docs/userguide/installation/) and leave
`BDM_SYSTEM_DEPENDENCIES` off (outside a conda environment it is off by default). CMake then downloads ROOT and
ParaView as before.

On macOS this no longer works. Homebrew disabled `python@3.9` on 15 October 2026 ("deprecated upstream"), and
the upstream build requires Python 3.9 at `$(brew --prefix)/bin/python3.9` (`CMakeLists.txt`, line 287), because
the prebuilt ROOT bundle is labelled for it. The macOS System CI of 13 December 2026 stopped there on macOS 15
and 26 ("Could NOT find Python3 ... Cannot run the interpreter"); see `CI-COVERAGE.md`. Homebrew also disables
`qt@5` on 19 May 2027. On macOS, use conda-forge. On Linux the upstream method still works: Python 3.9.1 comes
from pyenv, as in the Ubuntu System CI.

## Troubleshooting

- **"ROOT was not found in the environment"**: the environment is not active, or it lacks ROOT. Run
  `conda activate biodynamo` and check that `root-config --version` works.
- **"The active conda environment ... does not contain ROOT"**: CMake found a conda environment, but not this
  repository's (for example Miniforge's `base`, or one with ParaView alone). Activate the environment created from
  `environment.yml`; or, for the upstream method, deactivate conda or pass `-DBDM_SYSTEM_DEPENDENCIES=OFF`. Before
  this check (November 2026) such a configuration took the upstream method silently and stopped later, on macOS
  with "The link interface of target \"ParaView::protobuf\" contains protobuf::libprotobuf, but the target was not
  found".
- **"ParaView was not found in the environment"**: install `paraview` in the environment, or configure with
  `-Dparaview=OFF`.
- **A build directory configured with the upstream method**: start from an empty build directory, because CMake
  remembers earlier choices in its cache.
- **`thisbdm.sh` reports a ROOT version mismatch**: the environment's ROOT changed since the build. Rebuild, or
  recreate the environment with the version used before.
