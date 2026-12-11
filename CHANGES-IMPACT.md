# Changes and their effect on results

Which changes in this fork can make a model give different results, so that a reader who knows the exact version
used in a piece of work (for example `v1.07.12-a3cb5a5a`, from `biodynamo --version`) can tell whether a later
version fixes something that matters for it.

## The two lines every commit carries

Since 10 December 2026 every commit ends with two trailers, beside `Signed-off-by`:

```
Results: changed (flocking demo: boids no longer reach NaN positions)
Scope: demo, library
```

**`Results`** is `changed` or `unchanged`, optionally followed by a short note in brackets.

- `changed`: a simulation run with the same inputs, parameters and seed can now produce different numbers,
  in agent states, exported data or printed values; a run that used to crash and now completes counts too.
- `unchanged`: no simulation output can differ. New functions that nothing calls yet, build and CI changes,
  tests and documentation are `unchanged`. So is a crash turned into a clear error message, since no result
  existed before.

**`Scope`** names what was changed, one or more of:

| Value | Meaning | Who is affected when `Results: changed` |
| --- | --- | --- |
| `library` | `libbiodynamo` and its headers | Every model using that part |
| `demo` | Code under `demo/` | Anyone who ran that demo or copied its code into a model |
| `build` | CMake, installation, environment files | Possibly everyone, through a different compiler or library |
| `ci` | Workflows and their scripts | Nobody's results |
| `test` | Tests only | Nobody's results |
| `docs` | Documentation only | Nobody's results |

## Asking what changed since a version

For commits from 10 December 2026 on:

```
git log --no-merges --format='%h  %(trailers:key=Results,valueonly,separator=%x3B )  [%(trailers:key=Scope,valueonly,separator=%x3B )]  %s' a3cb5a5a..origin/release/1.07
```

Replace `a3cb5a5a` with the commit in the version string, and `origin/release/1.07` with the line of interest
(`origin/master` for the work towards 2.0). Commits before that date carry no trailers; they are classified in
the table below, which covers everything since v1.06.

## Commits before the convention

The commit and the date are those on `master`; the two changes also copied onto `release/1.07` have their own
commits there, given in the note. `v1.06` stands for the changes from upstream 1.05 to the v1.06 tag, which are
described in [RELEASE-1.06.md](RELEASE-1.06.md).

| Commit | Date | Subject | Scope | Results |
| --- | --- | --- | --- | --- |
| v1.06 | 2026-11-03 | The move to conda-forge, C++20 and new random numbers | library, build | changed: random numbers come from Philox4x64-10 instead of ROOT's TRandom3, so stochastic runs differ number for number (they agree statistically); user-defined distributions now follow `random_seed` and are separate per thread. The branch `before-philox` reproduces 1.05 |
| bebef020 | 2026-11-03 | Conda CI: allow starting a run by hand | ci | unchanged |
| a1915c57 | 2026-11-04 | RANDOM-NUMBERS.md: what per-agent streams would need | docs | unchanged |
| d8645e78 | 2026-11-04 | RANDOM-NUMBERS.md: what an existing model has to change | docs | unchanged |
| 11f46a43 | 2026-11-06 | SKUNKWORKS.md: why plugin loading cannot leave ROOT yet | docs | unchanged |
| 2eb0a683 | 2026-11-07 | docs: abm-gen's parser, the released 1.06, and the open HDF5 binding | docs | unchanged |
| 9bdad0a7 | 2026-11-11 | Tests for logging and for the two probability densities | test | unchanged |
| 57bb2664 | 2026-11-11 | thisbdm: say so when the macOS SDK is too new for ROOT's interpreter | build | unchanged |
| c00d69cf | 2026-11-13 | Conda CI: report which macOS SDK ROOT's interpreter uses | ci | unchanged |
| 54607201 | 2026-11-13 | docs: on macOS the ParaView export needs a macOS 14 SDK | docs | unchanged |
| 6fbda14d | 2026-11-13 | docs: name the step that ends the macOS limit for notebooks | docs | unchanged |
| 0a8b1975 | 2026-11-13 | Tests: what the ParaView export of agents must produce | test | unchanged |
| c501eafe | 2026-11-13 | Conda CI: run the ParaView tests on macOS with the active SDK, last | ci | unchanged |
| 1b4483a9 | 2026-11-14 | CI: move actions/checkout and actions/cache to their Node 24 versions | ci | unchanged |
| cadaa0c6 | 2026-11-14 | Valgrind: suppress the possible leak of a joined std::thread's stack | ci | unchanged |
| a8c40383 | 2026-11-15 | ParaView: create the adaptor and the agent arrays without ROOT's interpreter | library | unchanged: same exported data, checked by the tests of 0a8b1975 |
| 5c5c4235 | 2026-11-15 | thisbdm: the macOS SDK warning no longer says the ParaView export fails | build | unchanged |
| 5a2c408e | 2026-11-17 | docs: the ParaView export no longer needs a macOS 14 SDK, and why now | docs | unchanged |
| c4d37e04 | 2026-11-18 | flocking: start the acceleration accumulator at zero; the grid names an agent it cannot place | demo, library | changed (flocking demo): boids no longer reach NaN positions and crash. The grid change only replaces a crash with an error message |
| 772f5556 | 2026-11-19 | CI: one run per pull request, valgrind on one machine, no Ubuntu 22.04; a ledger of gaps | ci, docs | unchanged |
| 07bd4189 | 2026-11-19 | CI: macOS steps on the active SDK; flocking reads its pos_gamma; two entries in the ledger | demo, ci, docs | changed (flocking demo): `pos_gamma` from `bdm.json` (10000) is now used instead of the default (1000) |
| 4b779166 | 2026-11-20 | Version 1.07.0; release notes for the ParaView export without the interpreter | build, docs | unchanged |
| 510ee972 | 2026-11-21 | CI: the platform policy shared with abm-io; macOS 26 weekly | ci, docs | unchanged |
| 460df6e0 | 2026-11-23 | CMake: stop when the active conda environment has no ROOT | build | unchanged |
| f185f541 | 2026-11-26 | Armadillo from the system for upstream's method; Singularity by hand | build | unchanged in code; with upstream's installation method OptimLib now uses the system's Armadillo instead of one cloned at build time, whose version may differ |
| 33110c00 | 2026-11-27 | RELEASE-1.07.md: the macOS validation, #43 to #47 | docs | unchanged |
| ba00f708 | 2026-11-28 | Demos: three agents read data members that were never set | demo | changed (`monolayer_growth`: daughter cells no longer skip G1; `regulatory_networks`: `trail_` starts at 0). `tumor_concept` unchanged |
| ea6f720a | 2026-11-29 | DiffusionGrid: SetConcentration holds a voxel at a value | library, test | unchanged: a new function |
| ed22e0b8 | 2026-11-29 | CMake: Boost through its own CMake files (CMP0167); the CI checks it | build, ci | unchanged |
| f77c0960 | 2026-11-29 | SKUNKWORKS.md: a diffusion grid that fits the domain, requested | docs | unchanged |
| 11a220f9 | 2026-12-08 | Agents and behaviours befriend abm-io's type descriptions | library, test | unchanged: a friend declaration |
| a0cb703f | 2026-12-09 | SKUNKWORKS.md: step 3 started, and the order abm-io comes in | docs | unchanged |
| 2a1cf329 | 2026-12-09 | binding_cells: T-cells connect to a monocyte under its lock | demo | changed (`binding_cells`): no crash when two T-cells reach a monocyte together, and a monocyte no longer takes more than three T-cells. On `release/1.07`: dc0a7dfc |
| c89d1f93 | 2026-12-09 | CI: release branches get the same checks as master | ci, docs | unchanged. On `release/1.07`: fdca6229 |
| 7ccfa5c9 | 2026-12-10 | SKUNKWORKS.md: version 2.0 as the anchor, two lines, and how to cite | docs | unchanged |

On `release/1.07`, the line presented to the consortium, the changes since v1.07 that can change results are
ba00f708 (demos) and dc0a7dfc (`binding_cells`); none touches the library.

## What a version string does not fix

The commit fixes the source, not the environment: `environment.yml` names minimum versions, so the same commit
built later gets newer compilers and libraries. For published work, keep the exact environment beside the
version string (`conda list --explicit > environment-lock.txt`, in the environment used). Runs on more than one
thread are not reproducible bit for bit, since the order of operations varies between runs.
