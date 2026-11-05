# Pyro (C++)

A C++17 port of **Pyro**, the algorithm for discovering *approximate functional dependencies (AFDs)*
and *approximate unique column combinations (AUCCs)* from the paper:

> Sebastian Kruse, Felix Naumann. *Efficient Discovery of Approximate Dependencies.* PVLDB 11(7): 759–772, 2018.

The port is a faithful, single-node re-implementation of the `pyro-core` module of the original
Java repository (https://github.com/sekruse/pyro). It depends only on the C++ standard library.

* Reference paper: S. Kruse, F. Naumann. *Efficient Discovery of Approximate Dependencies*, PVLDB 11(7): 759–772, 2018, https://doi.org/10.14778/3192965.3192968

## Build

```bash
cd pyro_tane_cpp
make              # produces ./pyro and ./tane
# or
cmake -S . -B build && cmake --build build -j
```

## Run

```bash
./pyro --input testdata/person.csv --max-fd-error 0.21 --max-ucc-error 0.11 --seed 1
```

Output:

```
AFD: [First name] -> [Gender] # error: 0.200
AFD: [Last name] -> [Gender] # error: 0.000
...
AUCC: [First name, Last name] # error: 0.10
...
```

### Options

| Option | Description | Default |
|---|---|---|
| `-i, --input <file>` | CSV/TSV file to profile | required |
| `--max-fd-error <e>` | Maximum AFD error | `0.01` |
| `--max-ucc-error <e>` | Maximum AUCC error | `0.01` |
| `--sample-size <n>` | Initial agree-set sample size (`0` disables sampling) | `1000` |
| `--sample-booster <f>` | Sample boost in nested search spaces | `10` |
| `--seed <n>` | Random seed | random |
| `--error-dev <d>` | Error deviation around the thresholds | `0` |
| `--estimate-only` | Skip exact error calculations | off |
| `--estimate-confidence <c>` | Confidence level for error estimates (unset/`NaN` = point estimate) | unset |
| `--launchpad-order <o>` | `error` or `arity` | `error` |
| `--no-defer-launchpads` | Do not defer unsuccessful launchpads | off |
| `--nary-intersection-size <n>` | PLIs per n-ary intersection | `4` |
| `--caching-probability <p>` | Probability to cache a calculated PLI | `0.5` |
| `--memory-budget-mb <mb>` | Shrink PLI/sample caches when live PLI cache bytes exceed 85% of this budget (`0` disables) | `0` |
| `--delimiter <c>` | Field delimiter (auto-detected otherwise) | auto |
| `--max-cols`, `--max-rows` | Column/row limits | all |
| `--has-header` / `--no-header` | Treat the first line as a header row / as data | `--has-header` |
| `--null-equal-null` / `--no-null-equal-null` | Treat two NULLs as equal / distinct | `--null-equal-null` |
| `--no-fds`, `--no-keys` | Disable FD / UCC discovery | both enabled |
| `--check-estimates` | Verify error estimates (debug) | off |
| `--report` | Print performance counters | off |
| `-h, --help` | Usage | |

## TANE (C++)

The repository additionally contains a C++17 implementation of **TANE** (the levelwise FD/key
discovery algorithm), built as a second binary `./tane` that shares the CSV loader,
`PositionListIndex`, and output format with `./pyro`.

> Y. Huhtala, J. Kärkkäinen, P. Porkka, H. Toivonen.
> *TANE: An Efficient Algorithm for Discovering Functional and Approximate Dependencies.*
> The Computer Journal 42(2): 120–125, 1999. https://doi.org/10.1093/comjnl/42.2.100

```bash
./tane --input testdata/person.csv --max-fd-error 0.01 --max-ucc-error 0.01
```

By default the FD and UCC error is the paper's **g3** measure, i.e. the minimum fraction of
rows that must be removed:

```
e(X -> A) = 1 - (sum over c in pi_X of max{|c'| : c' in pi_{X u {A}}, c' subset c}) / |r|
e(X)      = 1 - |pi_X| / |r|
```

`--fd-error-measure g1prime` / `--ucc-error-measure g1prime` switch to Pyro's pair-based
g1' error, which makes TANE's discovered dependency sets directly comparable to `./pyro`.

| Option | Description | Default |
|---|---|---|
| `-i, --input <file>` | CSV/TSV file to profile | required |
| `--max-fd-error <e>` | Maximum AFD error | `0.01` |
| `--max-ucc-error <e>` | Maximum AUCC error | `0.01` |
| `--fd-error-measure <m>` | `g3` or `g1prime` | `g3` |
| `--ucc-error-measure <m>` | `g3` or `g1prime` | `g3` |
| `--max-arity <n>` | Stop after n-ary lattices | unlimited |
| `--delimiter <c>`, `--max-cols`, `--max-rows` | As for `./pyro` | — |
| `--has-header`, `--no-header`, `--null-equal-null`, `--no-null-equal-null` | As for `./pyro` | — |
| `--no-fds`, `--no-keys` | Disable FD / UCC discovery | both enabled |
| `--report` | Print performance counters | off |
| `-h, --help` | Usage | |

In exact mode (`--max-fd-error 0 --max-ucc-error 0`) TANE applies its key pruning; for
approximate thresholds keys are not pruned (cf. the modified `TaneX` in the Java repository),
so the lattice — and hence the runtime — can grow quickly. TANE has no sampling and is not
competitive on wide relations (e.g. the 30-column `diabetic_30c_encode.csv`); use `./pyro`
for those.

## Correctness

The implementation was validated against an independent brute-force enumerator:

* Paper Table 1 (`testdata/person.csv`): 17 AFDs and 5 AUCCs match exactly.
* 20 random datasets (seeds 1–5, 6/8 columns, 30/60 rows): all match.
* 10-column dataset: 360 AFDs and 45 AUCCs match with default sampling, `--sample-size 0`,
  and small samples under different seeds.

TANE was validated similarly:

* Exact mode (`--max-fd-error 0 --max-ucc-error 0`) matches `./pyro` on `testdata/person.csv`,
  and its `g1prime` approximate results (17 AFDs / 5 AUCCs) match `./pyro`'s dependency sets.
* The `g3` error measure and the discovered minimal AFD/AUCC sets were checked against an
  independent brute-force enumerator on 144 random cases (3 seeds × 12 datasets × 4 threshold
  pairs) — all match. The `g1prime` measure matches `./pyro` on random datasets as well.

## Scope

Ported: `pyro-core` algorithm + a CSV CLI (replacing the Metanome wrapper).

Not ported: Akka/Scala distributed execution, Metanome/Metacrate integration, the remaining
comparison algorithms (Ducc/Dfd/Fdep), and FD scoring. The Java RSS-based memory watchdog is
replaced by an opt-in cache shrink (`--memory-budget-mb`).

The `./tane` binary is an independent C++ implementation of the TANE algorithm (see above);
it is not part of the Pyro design document.
