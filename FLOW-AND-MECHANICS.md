# Flow and tissue mechanics: solved outside, exchanged through files

*Design note, 27 December 2026, amended on 30 December and 1 January 2027. It records three decisions, the requirements they rest on, and what is still open.
Nothing described here is implemented in this fork, and nothing needs to be built yet.*

Models of living tissue need forces that BioDynaMo does not compute: the flow of blood over a vessel's lining,
the stress inside its wall, the deformation of a matrix. The first model that needs them is
[ATHEoRyOfeverything](https://github.com/markomanka/ATHEoRyOfeverything), a model of arterial walls. Its
requirements, with the evidence for each, are in `docs/heartbeat-and-growth.md` there (R1 to R8 are requirements,
D1 to D4 desiderata), and in `docs/pulsation-and-concentrations.md` (R9 to R15, D5, D6), beside
`docs/flow-and-mechanics.md`. This note is only about what falls to BioDynaMo.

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
| Wall alone | 5 µm of growth waiting at any point of the surface | The wall moves by the growth accumulated; flow is not solved again |
| Wall and solver | Lumen area changed by 3 % at any place, or 3 days | The wall moves by whatever growth is waiting, then flow and stress are solved on the new geometry |
| Heartbeat | Inside the solver only | One beat of flow with a rigid wall, and two still states of the wall, diastole and systole |

- **The 3 % must be read from the growth accumulated**, not from the wall, which has not moved yet.
- **No step may move the surface by more than 5 µm** (R3), and since 1 January 2027 this has a trigger of its own, the
  second row. Neither 3 % of the lumen area nor 3 days is enough to keep to it:

  | Case | The surface moves between two solutions |
  | --- | --- |
  | Mouse carotid, lumen radius 251 µm, growth even around it | 3.8 µm: one move |
  | The same, growth on half of the circumference | 7.6 µm: two moves |
  | The same, growth on a quarter | About 15 µm: four moves, the last one small |
  | Human carotid, lumen radius 3 mm, growth even around it | 45 µm: nine moves or more |
  | Mouse carotid, 3 days at the fastest growth expected (below), without the 3 % rule | 8 µm |

  As the lumen narrows, 3 % of its area is less tissue, and fewer moves are needed. Until 1 January 2027 this note said that
  one move per solution is enough in a mouse: that holds only for growth even around the vessel.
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

**The tissue may grow up to 2.3 times faster than assumed** (30 December 2026). ATHEoRyOfeverything corrected one input: 1,800 µm² of
section per day is the growth of the lipid stain; the intima grows by about 1,700 to 4,100 in life (its
`docs/corrections-2026-12-30.md`, row 11). The requirements stand. For this note:

- The table above stays as measured. Its fits were made before the corrections and are to be redone.
- The number of solutions should rise much less than the growth. Closing three quarters of the lumen in steps of 3 % takes
  about 46 at any speed, and the limit of 3 days adds at most 18 in 56 days: about 65 at most. This is an estimate for
  one place on the vessel, not a run. A fit that never closed, such as M6, could change most.
- How often the grid of the substances is made again does not depend on the speed of growth, only on how much the tissue
  grows and where (*How substances move with the tissue*).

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

The versions are ATHEoRyOfeverything's. The design should not assume a fixed outer wall.

### How substances move with the tissue

**Agreed on 27 December 2026 (R9 to R11, R15): substances live on a grid attached to the tissue.** Today BioDynaMo's
diffusion grid is regular and fixed in space, and substances stay on it. A wall moving through such a grid
creates a pump that does not exist in the tissue.

The other way, carrying the values across a fixed grid at every move, was tried on a slab of 34 µm moved by 20 µm
and back, outside BioDynaMo, in one dimension, with a profile that falls to a third every 10 µm. R9 allows 0.1 %:

| Method | Total | Largest error after 1 round trip | After 50 | After 1000 |
| --- | --- | --- | --- | --- |
| Interpolation | Up to 2.7 % lost | 3 to 8 % | 30 to 52 % | 60 to 66 % |
| Amounts conserved, first order | Exact | 1 to 7 % | 27 to 48 % | 59 to 62 % |
| Amounts conserved, second order | Exact | 1 to 5 % | 12 to 31 % | 40 to 61 % |

(Voxels of 1.5 and 3 µm, errors relative to the peak.) Conserving the amounts is not enough: every transfer smears the profile.

What follows from the agreement:

- **The grid is the wall at its average pressure, as it was when the grid was last made**, not the unloaded shape: the
  diffusion coefficients were measured in walls under pressure.
- **Diffusion on it depends on direction.** With `c` the concentration in the water of the tissue as it is now, `φ` the share
  of water, `D` the measured coefficient, `F` the deformation since the grid was made and `J` its change of volume:

  ```
  d(J φ c)/dt = Div( J F⁻¹ (φ D) F⁻ᵀ Grad c ) + J (made - removed, per volume of tissue as it is now)
  ```

  with `Div` and `Grad` taken on the grid. `φ` is a field, set to one constant for now: diffusion evens out the
  concentration in the water, and between a fatty core and the tissue around it that is not the same thing. BioDynaMo's
  solvers take one coefficient per substance, so this is new work.
- **New tissue brings volume and no substance**: amounts stay and concentrations fall.
- **The grid is made again rarely**: when a voxel has doubled its volume or one side is twice as stretched as another. How often that
  happens is below. Amounts must then be exact. Free substances may be 5 % off each time, since diffusion
  removes the error: at least ten minutes of it must pass before cells read them, with voxels of 3 µm at most.
- **Held substances stay off the grid**: crystals, matrix, and the LDL retained on it. Cells carry them, or
  points that move with the tissue; such points are passive, a table and not agents, like the matrix. Nothing removes an error in
  them, so on a grid they may be only 0.5 % off each time and 5 % in a run. That is within reach only for a soft layer at least seven
  voxels wide at half height: with voxels of 1.5 µm and the second-order method, one transfer of a sharp layer of 6 µm is
  on average 5 to 7 % off, and of 12 µm 3 to 4 % (two independent calculations, sum of the absolute differences over the total).
- Substances are solved on the state averaged over the beat. There is room for a factor on their entry by place and time, a drift and a
  factor on diffusion, all without effect at first (R12, R13).

**How often the grid is made again** (1 January 2027). Computed on a ring of 251 µm, from an intima of 1 µm until three quarters
of the lumen are gone, where a run ends, by ATHEoRyOfeverything and here independently, with the same result:

| Where the tissue grows | Times the grid is made again |
| --- | --- |
| Evenly through the intima | 8 |
| In a layer under the surface, 50, 45 or 40 µm deep | 9 (at 40 µm the tenth is almost due) |
| 30 µm deep | 11 |
| 20 µm deep | 13 |
| 10 µm deep | 21 |

- At the surface the stretch decides, not the volume: as the surface moves inward, the tissue there shortens around the vessel and
  thickens towards the centre, so one side is twice the other before the volume has doubled. A count of doublings alone
  gives about two fewer.
- All this is for growth even around the vessel. Uneven growth also shears the grid, and may need more.
- Cells that enter at the surface add tissue without stretching what is there, and need fewer.
- **So a run does not rely on "fewer than ten".** It counts its new grids, adds up the error of each, and reports both. The limit for
  anything held on the grid is the sum, 5 % in a run. Held substances stay off the grid, so nothing depends on the count.
- The count and the sum are saved in the checkpoint, as BioDynaMo's own state: otherwise a run stopped and resumed would
  start them again from zero.

**The order within a step**, the same at every step, whether the grid is made again or not:

1. cells act, and read the concentrations; what they release or take up is an amount, placed on the grid as it is;
2. if it is time, the wall moves by whatever growth is waiting, the grid is made again if needed, and flow is solved again if
   it is due, always after the wall has moved;
3. substances diffuse for the whole step, and the entry from the blood uses the new surface;
4. a checkpoint may be written.

Substances also diffuse once before the first step. Cells then never wait, and no values they read earlier have to be saved, as long as a step
lasts ten minutes or more. BioDynaMo already runs cells, then diffusion, then the backup. Two things in it need care:

- **Newborn cells join the simulation only after diffusion** ("tear down iteration"), at positions given before the wall
  moved. The map has to be applied to them too, or they must join before step 2; otherwise they are left behind.
- An operation added by a model runs after diffusion ("continuum"), not before it. Moving the wall needs a place of its own.

The first tests to write need no flow, and the first three no cells:

1. a slab moved back and forth 1000 times keeps its profile within 0.1 % (R9);
2. a closed box swollen by 10 % keeps its amounts, and its concentrations fall by 9.1 % (R10);
3. on a grid sheared by 0.5, a round spot stays round in space and its variance grows by `2 D t` in every direction, within 2 %.
   The equation above passes it in a small trial outside BioDynaMo, within 0.1 %;
4. a cell that divides in the step in which the wall moves: both daughters move with the tissue;
5. a run stopped at a checkpoint and started again gives the same result as one never stopped, with the checkpoint right after
   a new grid, and between two new grids.

What has to be saved so that a run can resume is abm-io's side: the wall, its growth not yet applied, its mechanical
state, the last summary received and the state of the 3 % rule.

**A checkpoint holds the map from the grid to the tissue, never `F` alone** (28 December 2026):

- `F` is always worked out from the map, so the two cannot disagree. `F` alone does not say where the tissue is.
- Positions are never rebuilt from the grid's origin and spacing: those describe the grid as it was made, not the
  tissue as it is.
- A checkpoint without the map is refused, with a message that says so. As long as the map is kept in a table of
  BioDynaMo's own, abm-io cannot know that it is missing, and this check is BioDynaMo's.

## Open

- Whether pulse, mean or rate of change drives growth, and whether the number of beats acts by itself. Heart
  rate stays an input, so that beats can be counted.
- Whether two still states are enough, and whether the summary holds: tested in ATHEoRyOfeverything before its port. A
  negative result there changes this note.
- Whether the wall may wait for the solver. The test, in 3D: the same growth with the wall moved every day, and moved only at each
  solution. If the intima differs by more than 2 % or a cell by more than 5 µm, the wall moves every day and only the flow
  waits.
- Where the tissue grows, through the intima or in a thin layer under its surface: not decided in ATHEoRyOfeverything. It
  sets how often the grid is made again, and so does growth that is uneven around the vessel, not computed yet.
- Whether the wall in BioDynaMo is a mesh, or voxels from which a mesh is made for the solver only.
- Which measured vessels serve as reference cases. They are to be used one at a time, never as the printed average of
  their constants, which describes a wall stiffer than nearly all of them.
