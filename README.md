# e9w39pv2vfdsxv — Hyper-AFD

This repository contains the implementation of **Hyper-AFD**, the algorithm for discovering
*all approximate functional dependencies (AFDs)* proposed in the paper
*Discovering All Approximate Functional Dependencies Efficiently*, together with a **C++17 port
of Pyro** used as the state-of-the-art baseline for comparison.

## Repository layout

* `./` — Hyper-AFD: the AFD discovery algorithm from the paper
* [`pyro_tane_cpp/`](pyro_tane_cpp/README.md) — C++17 port of Pyro (and TANE), the baseline

## Compile
```
g++ main.cpp -O2 -std=c++17 -o hyperafd
g++ encode_file.cpp -O2 -std=c++17 -o encoder
g++ calculate_accuracy.cpp -O2 -std=c++17 -o accuracy_calculator
```
## Usage
Refer to configuration.json for usage details 
### AFD Discovery
```
./hyperafd -f configuration.json
```
### Data Encoding
```
./encoder -f configuration.json
``` 
### Accuracy Comparison
```
./accuracy_calculator -f configuration.json
``` 

## Output

`hyperafd` writes two files:

* `<name>_hyperafd.json` — the discovered minimal AFDs (one entry per LHS, 0-based column indices):
  * `lhs`: LHS attribute indices,
  * `rhs`: list of RHS attributes for which this LHS is a minimal AFD,
  * `sup`: support π(X → A), i.e. the (estimated) fraction of tuple pairs that agree on X,
  * `err`: per-RHS error ε(X → A), i.e. the (estimated) fraction of tuple pairs that violate the dependency.
* `<name>_stati_row<rows>col<cols>.txt` — statistics: sampled agree-set count (`agr_size`), sampled tuple-pair count (`sample_size`), `minimal_afd_size`, `maximal_non_afd_size`, and the per-component timing breakdown.

**Important:** the `err` and `sup` values in the JSON are **estimates from the sample, not exact values**. Hyper-AFD computes the *true* error only for non-AFDs, which are exactly validated against the data; AFDs themselves are never exactly validated, so their error and support are estimated from the sampled frequency agree sets.
## Comparison 
We compare **HyperAFD** with the state-of-the-art algorithm pyro [https://doi.org/10.14778/3192965.3192968]

The C++ port of Pyro used in the comparison lives in [`pyro_tane_cpp/`](pyro_tane_cpp/README.md)
(see its README for build/usage); the original Java implementation is available at
https://github.com/sekruse/pyro/releases

## Experiment setup 
### Null Handling
Our experiments assume distinct NULL markers are semantically different (e.g., "" ≠ "" ≠ ?). In general, NULL = NULL semantics tend to produce more spurious dependencies and increase runtime, as treating all NULL as equal introduces additional tuple-pair agreements that may not reflect the intended data semantics. Pyro treats all NULL as equal by default, and its NULL != NULL configuration appeared non-functional in our environment, so we used the following workaround.

Preprocess the data with $encoder$ before running either Hyper-AFD or Pyro. This maps each distinct missing-value marker to a unique numeric placeholder (e.g., "" → 1, "" → 2, "A" → 3, "A" → 3), aligning Pyro's built-in equality semantics with our assumption.
Note: Running on the original data without this encoding may yield different dependency sets and runtimes from those reported in the paper. However, both algorithms remain correct and comparable under either setting; the encoding is only required to match the exact experimental configuration in the paper.
### Encoder
$encoder$ generates a transformed dataset that is equivalent to the original for AFD discovery, differing only in that identical NULL markers within the same column are replaced by distinct numeric values. This allows Pyro to effectively treat NULL != NULL while using its default configuration.
