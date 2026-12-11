# cwonn - engram grid toy simulator

Implementation of `docs/spec.md` (v0.4) in Cwo (cwoagc). Event-queue
simulation of a grid of threshold cells with int8 edge weights, int16
thresholds, a 1-tick activity pulse and refractory period, plus a Phase 1
learning loop (perturb fired edges, keep if better, plasticity, decay,
regression guard) on a logic task (AND, OR, XOR, NOT).

## Build and test

    scripts/setup          # configure, start a project shell (bin/ and
                           # scripts/ on PATH); then use build, build check
    scripts/build          # builds bin/cwonn (library in lib/)
    scripts/build check    # builds and runs the tests (ctest)
    scripts/build clean    # removes build/, bin/, lib/

Needs the installed cwoagc (`~/opt/cwoagc/bin` or on PATH) and clang. The
CLI library from the cwoagc repo is vendored in `vendor/cli/` and built into `lib/libcli.a`.
Executables go to `bin/`, libraries to `lib/`; the project shell from
`scripts/setup` puts `bin/` and `scripts/` on PATH, so run `cwonn ...`
directly (otherwise use `bin/cwonn`).

## Run

    cwonn info [--seed S --topology flat|tapered|and ...]
    cwonn run --task and|or|xor|not|all [-n net.bin]
    cwonn wave --task and          # text visualizer, one frame per tick
    cwonn learn --task all --trials 30000 -s 7 --accept-equal \
        --log curve.csv -o net.bin
    cwonn --help

`learn` options: `--no-learning` (flag off), `--accept-equal` (keep neutral
changes), `--log` (accuracy curve CSV). `-o` saves the network file, `-n`
loads it (exact round trip, see `docs/notes.md`).

## Layout

- `src/satmath` saturating helpers; `rng` xorshift32; `net` Spec/Net (SoA);
  `sim` tick dynamics; `topo` builders; `task` logic tasks; `netfile`
  versioned binary file; `learn` Phase 1; `trace` accuracy log and visualizer;
  `main.cwo` driver. `tests/run_*.cwo` are the tests.

## Test status

All 5 ctest targets pass: saturation limits, PRNG/seed reproducibility and
file round trip, hand-wired AND, single pulse (forward, no echo, dies),
pulse stream equals isolated pulses, topology builders, learner
determinism / learning-off / regression guard.

## Learning results (spec test-plan item 4), honest report

Default flat 16x16 grid, 4 cases per single task, tick budget 40, no tuning
beyond choosing the default init (see notes). Results depend strongly on the
seed and on `--accept-equal`:

- Seed 7, CLI, 20000 trials: strict keep-if-better gave AND 4/4, OR 3/4,
  XOR 4/4, NOT 4/4; with `--accept-equal` AND 4/4, OR 4/4, XOR 4/4, NOT 2/4.
- Seed 1, strict, 50000 trials: almost no change is ever kept (a single
  perturbation rarely changes any output); AND 3/4, OR 1/4, XOR 2/4, NOT
  2/4. With accept-equal: AND 4/4, OR 1/4, XOR 2/4, NOT 2/4.
- Combined 16-case task (all ops, one net): 12/16 to 15/16 after 30000
  trials depending on mode and seed; not reliably solved.

So single gates are often learned; the combined opcode task is not
reliably learned, and results are not robust across seeds.

See `docs/notes.md` for spec ambiguities and Cwo limitations.
