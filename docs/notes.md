# Implementation notes

## Network file (version 1)

Big-endian. Magic `ENGR`, version, seed, Spec fields (including `inhib`),
input/output cell indexes, per-cell kind and threshold, per-edge src, dst,
weight, plasticity, used flag, and a trailing checksum. Bit flips,
truncation and bad magic raise ParseException. Saving a loaded net gives
identical bytes.

## Decisions on spec ambiguities

- Threshold test is strict (`acc > thr`). Refractory blocks exactly N ticks
  after the active tick. K must be >= N+2 (K=3, N=2 loses pulses).
- Both output rails latched = invalid output (case scores 0).
- Opcode inputs: A0 A1 B0 B1 OP1_0 OP1_1 OP0_0 OP0_1; op = 2*op1+op0, with
  AND=0 OR=1 XOR=2 NOT=3. Only N=1 bit tasks; multi-bit scaling (spec 6)
  deferred.
- "Mild forward bias": forward weights 20..60, other edges -20..20.
- Default init: the plain spec init flooded the grid (branching ratio far
  above 1, both rails firing). `Spec.inhib` (default 40%) makes that share of
  forward edges inhibitory and base threshold is 45 (radius 3, one lateral
  edge). With this about 40% of single pulses cross to exactly one output
  rail; this is a calibration choice, not from the spec.
- Learning: step +/-1..4 (1 in 20: +/-16) capped by plasticity and an
  annealing schedule; strict keep-if-better by default, optional
  accept-equal; decay every 1000 trials on unused edges; thresholds
  perturbed 1 time in 20. Replay of earlier tasks = regression guard cases.

## Cwo limitations met

- Signed overflow throws, so all arithmetic uses `sat::` helpers.
- No String concatenation operator and no adjacent literal concatenation;
  nested quotes inside f-string expressions fail.
- Anonymous enums are rejected; `finalize` is reserved.
- No generic containers over primitives; arrays are grown by hand.
- The CLI library is not installed, so it is vendored in `vendor/cli`;
  positional values are read with `positional_at`.
