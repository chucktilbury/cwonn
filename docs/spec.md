# Engram Grid: Toy Simulator Spec (v0.4, draft)

## 1. Goal
Test one claim: a network of identical, integer-only, threshold cells, with no spontaneous activity, can learn simple logic by reward-driven local weight changes, using traveling waves of single-tick pulses as its "processes". The design must keep learning new tasks without destroying old ones, and must be portable later to small integer-only MCUs with event-driven cells.

Out of scope for now: MCU hardware, fault tolerance/journal server, asynchronous analog cells, character recognition.

## 2. Model

### Cell
| Field | Type | Notes |
|---|---|---|
| threshold | int16 | fire if input sum > threshold |
| active | 1 bit | active exactly 1 tick after firing |
| refractory | uint8 counter | cell cannot fire while > 0 |

### Edge (directed, stored at the receiver)
| Field | Type | Notes |
|---|---|---|
| source, target | index | topology is data |
| weight | int8 (-127..127) | negative = inhibition |
| plasticity | uint4 (0..15) | limits step size; rises when changes are kept |

- Accumulator: int16, saturating arithmetic. No floating point anywhere.
- Special cells: input cells (driven externally, ignore the sum rule) and output cells (latch the first firing).

### Dynamics (synchronous tick, written as an event queue so it can later become asynchronous)
1. A cell fires if `refractory == 0` and the sum of weights on edges from active sources > threshold. Cells never fire spontaneously.
2. A firing cell is active for exactly 1 tick, then enters refractory for N ticks.
3. Inputs are injected every K ticks. Several waves may be in flight; they must not interact.
4. Defaults: N = 2, K = 4 (K >= N + 2, plus one per hop of neighborhood radius).

### Encoding
- Dual-rail: each bit uses two cells, a "0" cell and a "1" cell. Silence never carries information.
- Inputs: A (2 cells), B (2 cells), opcode (2 bits, 4 cells) = 8 input cells.
- Outputs: result bit as a dual-rail latch pair (2 cells).
- Opcodes: AND, OR, XOR, NOT (NOT ignores B).
- Later analog inputs: thermometer code (several special cells, each firing above its own level).

### Trial end
A trial ends when the output is valid (exactly one rail latched), or the activity count reaches 0 (wave died), or the tick budget is reached. No valid output counts as wrong with the worst score. Latches are cleared after reading.

## 3. Topology (stored in the network file)
- **Flat:** 16x16 grid, inputs on the left edge, outputs on the right.
- **Tapered:** 8 -> 32 -> 32 -> 12 -> 2, each cell wired to a local window of 6 to 8 cells in the previous layer.
- **Shortcut variant:** either layout plus a few random long-range edges.
- Fan-in 4 to 12 is the target; make the neighborhood size a parameter (including hex-like and larger radius).
- Reserve a pool of spare, weakly connected cells for recruitment.

## 4. Initialization (starting guesses; tune by sweep)
- Forward edges: weight 20..60. Other edges: -20..20. Mild forward bias from inputs toward outputs.
- Threshold about 1.5 x a typical forward weight.
- Tune until a single pulse crosses the grid, does not echo, and dies at the output (branching ratio about 1).

## 5. Learning
Weights are constant within a trial and updated between trials.

**Phase 1 (toy):**
- Score = number of correct output bits over the case set (smooth, 0..N).
- Per trial, perturb 1 to 3 edges (or thresholds, rarely) that fired during the trial. Step +/-1..4; 1 in 20 steps is +/-16. Anneal step size over time.
- Keep the change only if the score improves; otherwise revert.
- Updates happen only on a reward/punishment signal; with no signal, nothing changes.
- Plasticity counter: +1 when a change is kept, -1 when reverted; allowed step size shrinks as it rises (consolidation).
- Unused edges drift 1 unit toward 0 every ~1000 trials; used edges are exempt.
- Regression guard: before keeping an update, run the earlier tasks' cases and roll back on a drop.
- Global learning on/off flag.

**Phase 2:** per-edge decaying eligibility traces plus reward-modulated, spike-timing-style updates; compare against Phase 1.
**Phase 3 (if scaling stalls):** layer-by-layer training with local targets.
**Replay:** keep stored example cases of earlier tasks and mix them into later training.

## 6. Task scaling
- N-bit operands: input cells grow with N; cases = 2^(2N+2) (16 at N=1, 64 at N=2).
- Test exhaustively up to about 256 cases; above that sample randomly and keep a held-out set.

## 7. Infrastructure
- Versioned network file: seed, topology, per-cell and per-edge values; fully reproducible.
- Seeded RNG; bit-exact integer behavior (so an MCU port can be compared exactly).
- Configurable integer widths (find the minimum that still learns).
- Logging of activity, accuracy curves, and a simple visualizer of waves.
- Validation first: a hand-wired AND network.

## 7a. Implementation notes for Cwo (cwoagc)
Checked against the cwoagc docs and stdlib:
- **Integer types:** use `int8`, `int16`, `int32`, `uint8`, `uint16` aliases.
- **Signed overflow raises `OverflowException`** (no wraparound, cannot be disabled). Unsigned wraps. Therefore write explicit `sat_add` / `clamp` helpers that compare before adding (or widen to `int` and clamp on the way back). Never let an intermediate signed value overflow. Add a test that drives every weight and threshold to its limits.
- **No RNG in the stdlib.** Implement a small deterministic integer PRNG (e.g. xorshift32 on `uint32`). Keep shift counts in range (out-of-range shifts raise `ArithmeticException`). The same PRNG should be portable to an MCU.
- **Binary file I/O:** `File` (`cwo/file.cwh`) reads and writes `char[]` arrays with offsets. Write small pack/unpack helpers for int8, int16, and int32 values in the network file (fixed byte order, version header).
- **Containers:** `Vec`, `Deque`, `Map`, and `Set` (generics) are available for the event queue and edge lists.
- **Layout:** prefer structure-of-arrays (separate `int16[]` thresholds, `int8[]` weights, `uint8[]` refractory counters, and so on) over an object per cell. It is faster, avoids GC churn, and mirrors the MCU layout. Check whether arrays of structs are acceptable before using them.
- **Project layout and build:** a new app directory following `docs/guide/08-application-layout.md` and the coding standard (`docs/guide/10-coding-standard.md`), built and tested with `scripts/setup`, `build`, and `build check` (never raw cmake).
- **Tests:** add to the existing test suite conventions under `tests/`.

## 8. Test plan
1. Hand-wired AND produces correct outputs.
2. Single pulse: travels forward, no echo, dies at the output.
3. Stream of pulses K ticks apart gives the same outputs as pulses injected alone.
4. Learn AND, OR, NOT, then XOR on the flat grid.
5. Sequential learning: after each new task, re-test all earlier ones.
6. Sweep fan-in, topology, N, K, and integer width; compare with a random network and a small MLP baseline.
7. Damage 10% of cells; measure accuracy and retraining time.

## 9. Success criteria (to confirm)
- 100% on all cases for each operation.
- At most a 5% drop on earlier tasks after learning a new one.
- At least 90% accuracy with 10% of cells damaged, and recovery to 100% with modest retraining.
- Reproducible from a seed.

## 10. Risks and open items
- Random-perturbation learning may not scale beyond a few hundred cells.
- XOR may expose limits of the wave rules.
- Wave-interaction leakage between in-flight pulses must be measured.
- All numeric values above are starting points.
- Deferred: asynchronous/leaky-integrator cells, MCU signaling and clocking, flash endurance, fault tolerance, character recognition.
