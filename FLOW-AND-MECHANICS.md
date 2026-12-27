# Flow and tissue mechanics: solved outside, exchanged through files

*Design note, 27 December 2026. It records three decisions, the requirements they rest on, and what is still open.
Nothing described here is implemented in this fork, and nothing needs to be built yet.*

Models of living tissue need forces that BioDynaMo does not compute: the flow of blood over a vessel's lining,
the stress inside its wall, the deformation of a matrix. The first model that needs them is
[ATHEoRyOfeverything](https://github.com/markomanka/ATHEoRyOfeverything), a model of arterial walls. Its
requirements, with the evidence for each, are in `docs/heartbeat-and-growth.md` there (R1 to R8 are requirements,
D1 to D4 desiderata), beside `docs/flow-and-mechanics.md`. This note is only about what falls to BioDynaMo.

## Decided

1. **Flow and wall mechanics are solved outside BioDynaMo.** No solver becomes a dependency of BioDynaMo.
   Established open-source solvers exist, and each brings its own meshes, libraries and release cycle; taking one
   in would repeat with it what this fork is undoing with ROOT.
2. **The heartbeat reaches the cells as a summary per place; only growth moves the geometry.** The simulated space does
   not pulsate. The summary must include the delay between peak shear and peak stretch, because in cell culture that
   delay alone changes the endothelium (Amaya 2015, https://doi.org/10.1371/journal.pone.0129952). It can be
   refuted: the tests and their pass marks are set in questions 13 and 14 of the requirements.
3. **The exchange with the solver starts through files**, when the geometry has changed enough, not at every time step.
   abm-io is the natural place for the files' format.

## Three clocks

| Clock | When | What happens |
| --- | --- | --- |
| Cells | Every step of the model (one hour) | Cells act; the tissue they add is counted by place and kind, and the wall stays where it is |
| Wall and solver | Lumen area changed by 3 % at any place, or 3 days | The wall moves by the growth accumulated, then flow and stress are solved on the new geometry |
| Heartbeat | Inside the solver only | One beat of flow with a rigid wall, and two still states of the wall, diastole and systole |

- **The 3 % must be read from the growth accumulated**, not from the wall, which has not moved yet.
- **No step may move the surface by more than 5 µm** (R3). In a mouse carotid, 3 % of the lumen area is 3.8 µm, so one move
  per solution is enough. Above a lumen radius of about 330 µm it is not: in a human carotid of 3 mm, 3 % is 45 µm,
  and the wall has to move in several steps between two solutions.
- **A run ends when three quarters of the lumen are gone.** Turbulence, clotting and collapse decide what follows,
  and none of them is modelled.

## What it costs

Measured on 27 December 2026 with ATHEoRyOfeverything's Python model, in a scratch copy with the 3 % rule added: four fits,
flow every hour as the reference, until 56 days or until three quarters of the lumen are gone.

| Fit | Three quarters gone | Solutions of flow | Largest error of the intima | Largest error of shear |
| --- | --- | --- | --- | --- |
| M6 | Never | 19 | 1.8 % | 3.3 % |
| M6+M7 | Day 43 | 53 | 1.2 % | 3.6 % |
| M6+M8 | Day 43 | 53 | 1.3 % | 3.7 % |
| M7+M8, M11c, M13r, with M6 | Day 27 | 46 | 0.5 % | 3.1 % |

Errors are read once a day from day 14. A fixed 3 days without the rule left shear up to 76 % wrong at day 42. At about 40 seconds
per solution of flow and wall, the time reported for a small model of a mouse aorta on a laptop (Pfaller 2024,
https://doi.org/10.1016/j.cma.2024.117259), 53 solutions take about 35 minutes. A finer mesh costs more, at least in proportion.

**Considered and set aside:**

- *A solution at every step*, 1344 in 56 days, about 15 hours at the same price: it would remove errors that are already
  smaller than the difference between equally treated mice.
- *Every heartbeat resolved*: 4.8 thousand million steps of 1 ms.

**Limits:** the Python model computes shear with Poiseuille's formula, one value per ring. In it the position of the wall acts only through
flow, so it cannot tell a wall that moves every hour from one that waits for the solver. Both points are to be tested
again in 3D (R2).

## Working hypotheses

Each can be replaced without touching the three decisions.

| Topic | Hypothesis | Alternative kept open |
| --- | --- | --- |
| Solver | [FEBio](https://febio.org) (MIT licence) first, for flow and wall together | [svMultiPhysics](https://github.com/SimVascular/svMultiPhysics) (BSD) as an independent check; OpenFOAM or OpenLB for flow alone |
| Coupling | Files | [preCICE](https://precice.org), if files prove too slow or the two sides must iterate within a step |
| Space | A map of displacements, applied when the wall moves | A space that deforms continuously, for a tissue that needs it |
| What drives growth | Only the tissue that cells add | A target stress, which did not hold in the banded mouse carotid (Eberth 2009, https://doi.org/10.1097/HJH.0b013e32832e8dc8) |

### Can the solvers represent the wall?

The material measured in mouse carotids is a neo-Hookean ground with four families of exponential fibres: one along
the vessel, one around it and two diagonal (Eberth 2009, https://doi.org/10.1007/s10439-009-9686-1; Ferruzzi 2011,
https://doi.org/10.1093/cvr/cvr195). Answered by reading the solvers' source code. Neither has been run.

| Solver | Source read | Four fibre families? |
| --- | --- | --- |
| FEBio | `32f11dd`, 23 December 2026 | **Yes, without a plug-in**: a `solid mixture` of one `neo-Hookean` and four `fiber-exp-pow` materials, each with its own direction |
| svMultiPhysics | `9baca56`, 19 December 2026 | **Not as it is**: its arterial material (Holzapfel-Gasser-Ogden) has two families, so the four need a new material in its code |

For a family with energy `b1/(4 b2) (exp(b2 (I4 - 1)^2) - 1)`, the form used for the measured constants, FEBio's
parameters are `ksi = b1/2`, `alpha = b2`, `beta = 2`. Two differences have to be checked in the first test. FEBio's
fibres carry load only when stretched. The measured law assumes a wall that keeps its volume, while this mixture is
compressible, so it needs either a stiff volume term or the `uncoupled` versions of the same materials. How FEBio takes
the prestress of the living vessel (R7) has not been looked at.

svMultiPhysics can therefore check the flow, or a wall simplified to two families, but not the measured wall, until the
material is added there.

## What BioDynaMo will need

**Not scheduled:** these wait for ATHEoRyOfeverything to be ported to BioDynaMo (its version 0.4.0), after its
experiment on a healthy vessel without cells.

| Need | From | When |
| --- | --- | --- |
| **Values given from outside on the lumen's surface**, that a cell looks up by its position, around the vessel as well as along it | R1, R6, R8 | 0.4.0 |
| **Growth counted by place and by kind of tissue**, before the wall moves | R4 | 0.4.0 |
| **A displacement map** that moves cells, matrix and substances together. Cells and amounts are conserved, so concentrations change with the volume | R3 | 0.4.0 |
| **A diffusion grid confined to the wall.** For a human carotid artery, not for a mouse; already in [SKUNKWORKS.md](SKUNKWORKS.md#requests-from-models-built-on-this-fork) | Earlier request | With a human vessel |
| Values by depth, in intima and media | D1 | 0.6.0 |
| Elastin left, by place, and an outer wall that can move | D3 | After 0.6.0 |

The versions are ATHEoRyOfeverything's. The map is the hard part here: BioDynaMo's diffusion grid is regular and does not
move, so either the substances are carried across the fixed grid, or diffusion is computed on the undeformed shape
with coefficients that depend on direction. Which one is open. The design should not assume a fixed outer wall.

What has to be saved so that a run can resume is abm-io's side: the wall, its growth not yet applied, its mechanical
state, the last summary received and the state of the 3 % rule.

## Open

- Whether pulse, mean or rate of change drives growth, and whether the number of beats acts by itself. Heart
  rate stays an input, so that beats can be counted.
- Whether two still states are enough, and whether the summary holds: tested in ATHEoRyOfeverything before its port. A
  negative result there changes this note.
- Whether the wall in BioDynaMo is a mesh, or voxels from which a mesh is made for the solver only.
- Which measured vessels serve as reference cases. They are to be used one at a time, never as the printed average of
  their constants, which describes a wall stiffer than nearly all of them.
