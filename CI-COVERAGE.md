# What the continuous integration checks, and what it does not

This fork merges a change only when every check of its pull request has passed. That rule is worth as much as
the checks behind it, so this page lists what they cover and, more importantly, what they leave out: for each
gap, why it is there and what has to be true before it is closed. Whoever changes a workflow, switches a test
off or finds something the CI overlooks updates this page in the same pull request.

State: 2 January 2027.

## What runs

| Workflow | Runs for | Machines | What it checks |
| --- | --- | --- | --- |
| Conda CI | Pull requests to `master` and `release/**`; pushes to them; by hand; daily on macOS 26 | Ubuntu 24.04, macOS 15 (Apple Silicon); macOS 26 daily on `master` and on each release branch, or by hand | The recommended installation: every dependency from conda-forge, nothing downloaded during the build. The whole unit test suite; a project built outside the source tree; an installed copy, its unit tests, and `cell_division` run from it with and without the ParaView export. On macOS every step runs with the runner's active SDK, and the ParaView tests and that export run once more from the installation, last. Before that, the unit tests again with `-Dabmio=ON`, in the same build folder, against abm-io built at a fixed commit; and the classes of every demo described to abm-io and compiled (`test/abmio-demos.sh`), not run |
| Ubuntu CI | Pull requests to `master` and `release/**`; pushes to them | Ubuntu 24.04, 26.04 | Upstream's installation, with the bundled ROOT and ParaView: build with ParaView, benchmarks and libgit2; the whole unit test suite |
| Ubuntu System CI | Pull requests to `master` and `release/**` | Ubuntu 24.04, 26.04 | Upstream's installation again: a project made with `biodynamo new`; the unit tests under valgrind (24.04 only); every demo; the system tests in `test/system`; the notebooks (24.04 only) |
| macOS System CI | By hand only (choose macOS 15, 26 or both) | macOS 15, 26 (Apple Silicon) | What the Ubuntu System CI runs, minus valgrind and the notebooks, with every dependency from conda-forge as in the Conda CI: a project made with `biodynamo new`; every demo; the system tests in `test/system`; `makefile_project`. Each item runs on its own and the run's summary lists them all, with the time each took and any module file ROOT wrote into the environment. `sbml_integration` and `cell_division_gpu` are listed as not run (SBML is off; no GPU). About 23 minutes per machine. First runs 49122015642 and 49126141506 (13 December 2026) and 49129733561 (14 December): every item passed on both, with SDK 15.5 and 26.5 active and no 14 SDK used, and ROOT wrote no module file |
| repository-check | Pull requests to `master` and `release/**`; pushes to them | Ubuntu 22.04 | clang-format 14 and the copyright headers. It stays on 22.04, whose default clang-format is version 14; on 24.04 the default is newer and formats differently. Before 22.04's runners are retired, it must install clang-format 14 explicitly or the code be reformatted |

Boost is found through its own CMake files (policy CMP0167, set since 29 November 2026; CMake 3.30 deprecated
its `FindBoost` module). Without Boost, configuration only warns and leaves out `RegulatoryNetwork` and its
tests, so the Conda CI (BioDynaMo and the project outside the tree) and the Ubuntu CI fail when CMake did not find
Boost.

A release branch, such as `release/1.07`, gets the same checks as `master`. GitHub starts scheduled runs on
the default branch only, so the daily run on `master` starts the macOS 26 run on each release branch ("Platforms"
below).

A pull request is checked once: pushes to other branches start nothing, because the pull request runs the same
checks on the same commit.

Ubuntu 22.04 was dropped from the Ubuntu CI and the Ubuntu System CI on 17 November 2026 (patch 0061). Its standard
support ends in spring 2027, and the fork's users install on 24.04 and newer. In its last days it failed with the
flocking crash described below in every one of the eight attempts of run 44082356609, and with the matrix's
fail-fast setting each such failure also cancelled the 24.04 and 26.04 jobs; fail-fast is now off, so every system
reports its own result. The notebooks moved to 24.04 with it.

The Ubuntu System CI did not run in this fork before 14 November 2026. GitHub had kept it switched off, and it
started when pull request #32 changed its file. Valgrind, the demos and the notebooks were therefore first
exercised here on that day, and what they found is recorded below.

## Switched off in this fork

| Workflow | State | Note |
| --- | --- | --- |
| macOS CI | By hand only, since pull request #10 | Upstream's installation on macOS, through Homebrew and the bundles. It cannot pass: Homebrew disabled `python@3.9` on 15 October 2026 and `CMakeLists.txt` requires it. The macOS System CI, run by hand on 13 December 2026 in the same form (49093105266 on `master`, 49093108378 on `release/1.07`), stopped at CMake's configure step on macOS 15 and 26 for that reason; its macOS 14 jobs never started, because GitHub no longer accepts the `macos-14` label ("The configuration 'macos-14-arm64-us-default' is not supported"), and not, as recorded then, because the others failed. The macOS System CI now uses conda-forge (patch 0079); the Conda CI covers the rest |
| Singularity Integration | By hand only, since 26 November 2026 | Its definition (`Singularity`, Ubuntu 20.04) clones upstream BioDynaMo, `github.com/BioDynaMo/biodynamo`, and checks out the pull request's branch, which does not exist there, so it built upstream's `master`. It never checked this fork, although it ran on every pull request: its passes before 26 November say nothing about the fork's code. Reinstate when the definition builds the fork's commit and passes |
| Sonar Source Analysis | Disabled by hand | Needs a SonarCloud project and token that the fork does not have |
| Build and push devcontainer image | Disabled by GitHub, as in every fork | Never ran here |
| Update gitpod integration repository | By hand only | Not used |

One thing runs on a schedule: the Conda CI on macOS 26, every day at 03:17 UTC on `master`, which starts the same
run on each release branch (see *Platforms*). Upstream
ran the Ubuntu System CI every night at 3:00 UTC; here `master` changes only through pull requests, which
have already run it. GitHub did start the nightly run in the fork, but late: on 15 November 2026 it began at
10:28 UTC.

## Platforms

The same policy holds in abm-io (`docs/QUALITY-GATES.md` there), since the two are to be adopted together; a
change to it is made in both repositories, by a pair of pull requests.

- **Ubuntu: the two newest LTS releases GitHub hosts**, today 24.04 and 26.04, on every pull request.
- **macOS 15 on every pull request**, through conda-forge.
- **macOS 26 every day**, at 03:17 UTC on the default branch and, started from that run, on the latest
  commit of each `release/**` branch; and by hand on any branch (Conda CI, "Run workflow", with
  `newest_macos` ticked), through conda-forge. It reports and does not block merges, because macOS runners
  are often short.
- **A release, or a recommendation of a commit, needs a passing macOS 26 run on that exact commit**, linked
  where the release or recommendation is stated. A run that never got a machine (cancelled with runner
  `none`, or queued with no jobs) is a missing check, not a pass; so is a pass on another commit.
- **Both move together.** When GitHub hosts a new Ubuntu LTS or macOS release, both repositories take it,
  and drop the oldest, in the same pair of pull requests.

Until 11 December 2026 the macOS 26 run was weekly (Mondays at 04:00 UTC, `master` only). What the record
showed then: the scheduled runs of 23 and 30 November 2026 passed, as did one started by hand on 21 November;
GitHub created the scheduled runs about ten hours late, between 14:01 and 14:54 UTC; the run of 7 December
(47844811449) stayed queued four days with no jobs at all and was cancelled on 11 December; `release/1.07`,
created on 8 December, had had no scheduled run. GitHub-hosted runners have no queue priority. A daily run
at an off-peak minute leaves at most a day without a result when one run is lost. Since patch 0076, a job of
the scheduled run starts the run on the release branches. It is the only job in the Conda CI whose token may
start workflows (`actions: write`); it runs on the schedule only, never for a pull request, and uses no
third-party action. Its first scheduled run, on 12 December (49009337481), failed: GitHub listed `release/v1.06`
first, refused to start a workflow there because that branch predates `workflow_dispatch`, and the job stopped
before `release/1.07`. Since patch 0077 such a branch is skipped with a notice, and any other refusal fails the
job only after every branch has been tried. The same run's macOS 26 build failed one unit test,
`SchedulerTest.Backup`, in the installed-tree tests only: it expected the backup file at an exact step, which holds only
if the scheduler starts its first step within 300 ms of being constructed (it took about 470 ms). Since patch 0078 the
test checks the interval itself: no backup sooner than `backup_interval`, none missed, at least one in the run. The first scheduled run after patches 0077 and 0078, that of 13 December (49143072772,
`master`), was created at 17:51 UTC, 14½ hours after its slot. Its release-branch job skipped `release/v1.06` with
the notice and started `release/1.07` (49143090356), as patch 0077 intends. Neither macOS 26 job got a machine:
GitHub cancelled each 15 minutes after creating it ("The job was not acquired by Runner of type hosted even after
multiple attempts", with a notice of capacity constraints on macOS arm64 runners). Both jobs were rerun at 05:00
UTC on 14 December and passed, `SchedulerTest.Backup` included, in the tree and from the installation: `master` at
`ee79c7ac` (job 151407091062) and `release/1.07` at `09e5a542` (job 151407109087). GitHub created the scheduled
runs of 12 and 13 December in the European evening (18:20 and 17:51 UTC), when macOS runners were short, and a job
that gets no machine is now cancelled after 15 minutes instead of waiting, as the run of 7 December did. Whether to
move the slot was watched until 26 December (see below); meanwhile a run started by hand in the early morning (UTC)
gives the result for a commit. If the scheduled run is itself lost, as on 7 December, the release branches get no run
that day either. Should hosted capacity stay short, a paid larger macOS runner or a Mac someone provides would take
the scheduled and by-hand runs, never pull requests.

**16 to 26 December 2026: why most daily macOS 26 runs did not pass.** Of 59 macOS 26 jobs that did not pass, 28
never got a machine, one was superseded and 30 failed for a real reason: conda-forge had published fast_float 9 on
14 December, VTK 9.7.1 asks for version 8, and its package does not say so, so CMake stopped at its configure step.
Linux was exposed in the same way: a `release/1.07` environment solved after that date did not configure. The
failures had been taken for more of the shortage, because both show as a red run; reading each job's log told them
apart. `master` passed again on 25 December without a change, and its environment now gets VTK 9.7.2, which
works with fast_float 9. `release/1.07` cannot, since its Abseil pin holds it to VTK 9.7.1, so its
`environment.yml` asks for fast_float 8 since patch 0080, and the macOS 26 run on the resulting commit `32c3f883`
passed on 27 December. GitHub created the daily runs between about 09:00 and 10:40 UTC in this period, earlier in the
day than before, and machines were still short, so moving the slot is not the remedy.

**27 and 28 December 2026: pull requests too.** The Conda CI's macOS 15 job of #83, #86, #87 and #88 got no machine at
the first attempt and was cancelled without running a step. The maintainer's merge script, `pr-from-patch` (not in
this repository), counts `cancelled` as not passed and stops there, even if the job passes later, so each of the four
needed the job started again and the merge taken up again from the maintainer's computer. A workflow on GitHub that
restarts only the jobs that got no machine is planned, as in abm-io.

**Two merges without a macOS run, by the maintainer's decision, on `release/1.07`:** patch 0079, the macOS System CI,
which runs by hand only and changes no code of BioDynaMo, and patch 0080, which repairs the environment itself. Both
had every Linux check, and the pass on `32c3f883` covers both. They are not a precedent: a change to the library waits
for a machine.

Here the code-style job still runs on Ubuntu 22.04, for its clang-format 14, which is a tool and not a
platform under test; it has to move before GitHub retires 22.04 runners in spring 2027.

## What is not checked

"Next" in the last column means a change that is planned now; the entry is rewritten when it lands.

| What | State | Why | Reinstate when |
| --- | --- | --- | --- |
| The demos with dependencies from conda-forge | Not run. The Conda CI runs `cell_division` only; the other demos run with upstream's bundles | Never added when the Conda CI was written | Next: the demos in the Conda CI's Linux job |
| Single precision (`-Dreal_t=float`) | Not built anywhere | Only the Ubuntu 20.04 leg used `float`, and upstream removed that leg (#408) | Next: one leg of the Ubuntu System CI built with `float` |
| Errors a demo prints | Ignored. A demo passes when it prints "Simulation completed successfully!" and at least one demo wrote a ParaView state file. `flocking` used to set `pos_gamma` with a type name ROOT cannot find (`bdm::MathArray<real_t,3>`), so its value was silently ignored; corrected in patch 0062 to `bdm::MathArray<double,3>`, which a build with `-Dreal_t=float` would not read | The demo script looks for nothing else | Next: make an "Error in <...>" from a demo fail it |
| GPU code: CUDA, OpenCL, `mechanical_forces_op_gpu_test`, `cell_division_gpu` | Not built, not run | No runner has a GPU | A machine with a GPU is available as a self-hosted runner |
| SBML: `-Dsbml=ON`, `sbml_integration` | Not built, not run | Off in every workflow; its dependency is not in `environment.yml` | Step 2 decides whether SBML stays |
| Demos and system tests on macOS on every pull request; Intel Macs | The macOS System CI runs them by hand only; Intel Macs are not covered anywhere | macOS runners are scarce; GitHub's hosted macOS 15 and 26 runners are Apple Silicon | By hand before each release. Whether to add them to the daily macOS 26 run is open |
| In-situ visualization on macOS | Six tests compiled out (`#ifndef __APPLE__` in `integration_test.cc`) | As in upstream: not supported there | In-situ visualization is supported on macOS |
| abm-io from an installed BioDynaMo, and with upstream's installation | The unit tests with `-Dabmio=ON` run in the build folder only, with conda-forge | Only unit tests use abm-io so far | Step 3, item 4: checkpoints through abm-io |
| Spack | Not tested | No workflow | A user needs BioDynaMo on a cluster through Spack |
| Five unit tests: `DISABLED_DiffusionTest.WrongParameters` and `.ModelInitializer`, `DISABLED_Force.GeneralSphereCylinder` and `.GeneralCylinder`, `DISABLED_NeuronSomaNeuriteElementTest.Displacement` | Switched off in the source | As in upstream; no reason recorded | Tried one at a time: each is switched on, or deleted with the reason |
| Notebooks with dependencies from conda-forge | Not run; they run with upstream's bundles on Ubuntu 24.04 only. Tried on macOS 15 on 14 December 2026 (49129733561, `diag/macos-conda-system`), with Jupyter added and `SDKROOT` at the runner's 14.5 SDK: ROOT's kernel started, and the first cell of `ST01-model-initializer` gave no reply within nbconvert's 180 s. Whether it hung or was slow was not established | They use ROOT's notebook kernel | Step 2, with the `xeus-cpp` kernel |
| Valgrind on part of the unit tests | Excluded in `cmake/Testing.cmake`: the death tests and the ParaView integration tests, which start other processes, and, as in upstream with no reason recorded, `IOTest.InvalidRead`, `SchedulerTest.Backup`, `ResourceManagerTest.SortAndForEachAgentParallel*`, `InlineVector*`, `NeuriteElementBehaviour.*`, `MechanicalInteraction.*`, `DiffusionTest.*Convergence*` and `AgentVectorTest.Equality` | Other processes cannot be followed; the rest is inherited | The inherited exclusions are tried one at a time, like the switched-off tests |
| `pvbatch` aborting at the end of a demo | Seen once, 18 November 2026, Ubuntu 24.04 System CI (job 134933731720): `multiple_simulations` failed when `pvbatch`, started to write the ParaView state file, aborted creating its window (`vtkXOpenGLRenderWindow::CreateAWindow`, SIGABRT). Rerun | Not known; possibly the virtual display after more than an hour of valgrind | It happens twice in a row, or on another system |
| ROOT's `TStreamerInfo::Build` errors in `system multi_simulation` | Printed on macOS in every run of the macOS System CI since 13 December 2026: ROOT has no dictionary for `bdm::TimingAggregator::timings_` (`map<string,vector<Long64_t> >`), so that member is not streamed. The test passes | Upstream's ROOT I/O | As the entry below; it must be handled before an "Error in <...>" fails a demo |
| ROOT's `TStreamerInfo::Build` errors in `DiffusionTest.IOTest` | Printed in every run: ROOT cannot stream `ParallelResizeVector::data_` automatically, because its length is a 64-bit integer. The test passes | Upstream's ROOT I/O | Step 3, when abm-io replaces ROOT I/O; or earlier, if the test is made to check the round trip of that member |
| Valgrind on the demos | Not run: valgrind runs on the unit tests only | The demos take minutes each without valgrind and would take hours with it | A demo that misbehaves only in some runs, as `flocking` did: run that one under valgrind in a throwaway workflow |
| Valgrind on more than one machine | Ubuntu 24.04 only | The other legs check the same code and each took 10 to 15 minutes | Not planned |
| cpplint and clang-tidy | Run on Ubuntu 22.04 for pull requests, as reports: they cannot fail the job | As in upstream | Not planned |
| Benchmarks | Built, never run | Timings on shared runners mean little | A dedicated machine is available |

## Explained

- **Two demos are not described to abm-io** (patch 0085, 2 January 2027). `binding_cells`: each T cell holds a ROOT histogram
  (`TH2I`) as part of its state, which abm-io has no form for; leaving it out would lose it from a checkpoint in
  silence, so the demo stays a known failure until the histogram is replaced (step 2). `sbml_integration`: needs libRoadRunner,
  which the environment does not have. Corrected on the way, with no change of results: `binding_cells` had two
  `const` members in a behavior, now constants of the class; two headers of `epidemiology` did not include what they
  use.

- **HDF5 is pinned to its build without MPI** (patch 0084). Found on 2 January 2027, on Linux, while adding abm-io:
  conda-forge has HDF5 2.3.1 without MPI and with Open MPI, both satisfied `environment.yml`, and the solver took one in an
  installation and the other in every dry run minutes later. With the Open MPI build, linking a program to HDF5 stops
  with `libfabric.so.1: undefined reference to getrandom@GLIBC_2.25`: HDF5 then needs Open MPI, which needs libfabric,
  built for a newer glibc than the 2.17 that conda-forge's compilers link against. abm-io writes one file per
  process and does not need HDF5's MPI part. The pin changes no other package, on Linux or macOS.

- **`flocking` crashed in the Ubuntu System CI** with a segmentation fault in
  `UniformGridEnvironment::AssignToBoxesFunctor`, first in job 132518363490 (Ubuntu 24.04) on 14 November 2026, and
  from 17 November on Ubuntu 22.04 in nearly every run. 960 runs outside the System CI did not reproduce it. The
  grid check added for it (patch 0060) named the cause in job 134803235513: boids at position (nan, nan, nan) at
  the first update. `Boid::acceleration_accum_scalar` was read in the first step before it had ever been set, and
  whenever the memory happened to hold a NaN, the boid's position became NaN. Fixed in patch 0060 by starting it at
  zero. The grid now stops a simulation with "Agent ... is outside the grid" and the agent's details instead of
  crashing, for any agent it cannot place.

  Valgrind would have reported the uninitialized read, but it runs only on the unit tests, not on the demos: see
  the table above.

- **Every job with upstream's installation failed on 26 November 2026** (Ubuntu CI, Ubuntu System CI, both
  systems; job 139960259800 among them) while building OptimLib: `fatal error: armadillo: No such file or
  directory`. OptimLib's `configure` clones Armadillo from `gitlab.com/conradsnicta/armadillo-code` when it finds
  no headers, and hides the clone's errors; on 26 November that repository asked for credentials. The Conda CI was
  not affected, since it passes the environment's Armadillo. Fixed in patch 0066: upstream's installation takes
  Armadillo from the system (`libarmadillo-dev`, added to the Ubuntu package lists and to the Ubuntu CI), and
  configuration stops with a message when the headers are missing.

- **Three demos read data members that were never set**, found on 28 November 2026 by a static check
  (`cppcheck`, uninitialized members) of the demos, which valgrind does not cover. All three are inherited
  unchanged from upstream. In `monolayer_growth` a daughter cell copied its mother's initial volume into its
  time-in-phase counter (`delta_t_ = mother->vinit_` instead of `vinit_ = mother->vinit_`): with the demo's
  20-unit cells that counter started near 4189 time units, so every daughter left G1 at its first step, and
  its own `vinit_` stayed unset. In `regulatory_networks` the cell made with the default constructor added to
  an unset `trail_`, which the demo exports to ParaView. In `tumor_concept` the cells around the tumour
  never set `can_divide_`; they have no growth behaviour, so it was not read. Fixed in patch 0067 with the
  copy corrected and default values for those members. `monolayer_growth` results change on purpose;
  `v1.07` reproduces the old ones. The demo checks did not notice, because they look only for "Simulation
  completed successfully!".

- **The findings of the static check in the library, gone through one by one** on 27 December 2026 (`cppcheck` 2.23,
  `--enable=warning,portability --max-configs=1`, `src/core` and `src/neuroscience`: 85 findings; an earlier run
  had given three more). Real, and fixed in patch 0083:
  - `MathArray::at` accepted an index equal to the size, and read one element past the end (3 findings);
  - `Param::MergeJsonPatch` ended in a segmentation fault when the merged parameters could not be read, as with
    `{"bdm::Param":{"_typename":"TNamed"}}`; it now stops with a message;
  - a `RegulatoryNetwork` without its equations, as one restored from a backup is, since a backup does not
    contain them, had an ODE method that was never set, and `std::bad_function_call` ended the program;
    it now stops with a message;
  - the dimensions of the three environments before their first update (6 findings), and the speed of a
    default-constructed `Chemotaxis`, were never set; they are now zero.

  Left as they are, with the reason:

  | Findings | Number | Why |
  | --- | --- | --- |
  | Class that owns memory without a copy constructor or assignment | 28 | Copying one would free memory twice. The library copies only unset prototypes (`ReductionOp`, `VisualizationOp`); a model that copies one after giving it its functions would crash |
  | Members of new-agent events | 14 | Set by `Agent::CreateNewAgents` before anything reads them |
  | Members set by a later call: the exporters, `MortonOrder`, `AgentUidGenerator` and others | 18 | Set before they are read |
  | `NeuriteElement` | 6 | Set in the constructor's body, in the `.cc` file, which the check of the header does not see |
  | `FixedSizeVector` | 4 | Deliberate: its size is 0 |
  | Result of `malloc` not checked | 3 | Only without memory at start-up |
  | `Box::operator=` leaves out the time stamp; a function call inside an `assert`; a file read without its MPI settings | 3 | No box is assigned; the call changes nothing; not a defect |

  The demos gave 7 findings, none of them a value read before it is set. The check does not run in CI.

- **`biodynamo view` did not find ParaView from conda-forge**, seen on 27 December 2026: it looked only in the
  bundle's folder. Fixed in patch 0083: without a bundle it uses the `paraview` on the path. Folders with
  spaces in their names now work too. No check covers the command, since it opens a window.

- **`binding_cells` crashed in the Ubuntu 24.04 System CI** on 9 December 2026 (job 148092739658, on the pull
  request of patch 0071, which changes no code). The backtrace stops in
  `std::vector<AgentPointer<TCell>>::_M_realloc_insert`, called from `ConnectWithinRadius::Run` in an OpenMP
  worker. T-cells run that behaviour in parallel and connect to a monocyte with `Monocyte::ConnectTo`, a
  `push_back` that nothing locked: two T-cells choosing the same monocyte at once could grow its vector together,
  and one wrote into memory the other had freed. Inherited unchanged from upstream, and intermittent; the same
  demo passed the day before. Fixed in patch 0072: the monocyte's free places are checked again, and taken,
  under its own lock. A monocyte can no longer take more T-cells than its maximum, which the race allowed.

- **Programs that used `RegulatoryNetwork` from a source file alone did not start** ("undefined symbol: vtable for
  bdm::RegulatoryNetwork"), found on 2 January 2027. The class was missing from the dictionaries built into `libbiodynamo`,
  which hold its virtual table, so only a model that included it in a header of its own got one. Inherited
  unchanged from upstream. Fixed in patch 0086, with the class's first unit test; the demo `regulatory_networks` includes
  it in its headers, so the checks had not noticed.

## Reading a failed check

- A macOS job that is cancelled with "The job was not acquired by Runner of type hosted" never started: GitHub
  had no machine. Run it again. Nothing else is rerun before its log has been read.
- Valgrind reports on the thread-local storage of threads started with `std::thread` are suppressed in
  `util/valgrind-bdm.supp` (pull request #34): the allocation is made by glibc while it creates the thread.
- `apt-get update` answered with 403 (run 49259611783), or an installer's download answered with 503 (job
  161012672138, 27 December 2026, a file from raw.githubusercontent.com): the server refused, and nothing of
  BioDynaMo ran. Run it again once.
- "Not acquired" and a failed configure step look the same in the list of runs. Open the job: a job without a
  machine has no steps.
