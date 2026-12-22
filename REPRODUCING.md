# Reproducing the paper

This document describes how to reproduce the results of *Discovering All
Approximate Functional Dependencies Efficiently* (PACMMOD 5(1), SIGMOD 2027,
https://doi.org/10.1145/3875369).

## 1. Code version

The paper results correspond to the code state tagged **`sigmod27-paper`**
(`git rev-parse sigmod27-paper` gives the exact commit). The commit
`a0dfb38` ("Update Hyper-AFD implementation and config parsing") is the last
algorithm commit before the reproducibility files were added; later commits
only add scripts, configs and documentation.

The paper's randomized experiments were run with different random seeds per
run and averaged over five runs. The exact five-seed list was not recorded.
The released code defaults to `SEED = 42` (`config.h`). To reproduce the
five-run averaging, run with five distinct seeds, e.g. `1, 2, 3, 4, 5`; the
seed can be overridden without recompiling by adding `"SEED": "1"` to the run
configuration (or by changing `SEED` in `config.h` and rebuilding). The helper
scripts in `scripts/` use the default seed unless overridden.

```bash
git clone https://github.com/vwvbuian/e9w39pv2vfdsxv.git
cd e9w39pv2vfdsxv
git checkout sigmod27-paper
```

## 2. Environment

Paper setup:

| Item | Value |
|---|---|
| Machine | Intel Core Ultra 9 CPU, 32 GB RAM |
| OS | Windows 11 (build 10.0.26300); Pyro/TANE ports run under WSL2 Linux |
| Compiler (Hyper-AFD) | MSVC 14.44.35207, Visual Studio 2022 17.14, platform toolset v143, C++17, `/O2` |
| Compiler (ports) | GCC 13.3.0 (Ubuntu 24.04, C++17) under WSL2/Linux |

Hyper-AFD includes `immintrin.h` and therefore builds only for x86-64.
Relations may have at most 127 columns (`bssize = 128` in `FdCommon.h`).

## 3. Build

Hyper-AFD and its tools with MSVC (verified with the compiler above):

```bat
cl /O2 /std:c++17 /EHsc main.cpp /Fe:hyperafd.exe
cl /O2 /std:c++17 /EHsc encode_file.cpp /Fe:encoder.exe
cl /O2 /std:c++17 /EHsc calculate_accuracy.cpp /Fe:accuracy_calculator.exe
```

With GCC on x86-64 (alternative build):

```bash
g++ main.cpp -O2 -std=c++17 -o hyperafd
g++ encode_file.cpp -O2 -std=c++17 -o encoder
g++ calculate_accuracy.cpp -O2 -std=c++17 -o accuracy_calculator
```

The code also builds on x86-64 Linux with GCC (`g++ -O2 -std=c++17`),
producing equivalent dependency sets with comparable runtime.

Baselines (C++17 ports of Pyro and TANE):

```bash
cd pyro_tane_cpp && make     # produces ./pyro and ./tane
```

Note: the C++ port now names headerless columns `column1, column2, ...`
(1-based, matching the official Java Pyro), so `calculate_accuracy` can parse
its output directly (the previous `column_0` mismatch is fixed).

## 4. Datasets

### Availability

All datasets used in the experiments are provided in a single archive on
GitHub Releases:

https://github.com/vwvbuian/e9w39pv2vfdsxv/releases/download/Data/Data_GT_and_config.zip

It contains the twelve Table 3 CSV files, the clipped
`Data/ncvoter_Statewide_normalize.csv` (first 1,000,000 rows, `~`-separated,
quoted, header row), `GT/` and `configs/`. Unzip it to recreate `Data/`,
`GT/` and `configs/`.

`advwork` (Table 4, 16.5 GiB) is not included because of its size; it is
obtained from the AdventureWorks sample database page
(https://learn.microsoft.com/en-us/sql/samples/adventureworks-install-configure?view=sql-server-ver17&tabs=ssms)
and rebuilt with `scripts/sql/build_advwork.sql` (`configs/advwork.json`
expects `Data/advwork.csv`).

### Dataset provenance and preparation

| Dataset | Columns | Rows | Size [MiB] (actual file) | Source / preparation |
|---|---:|---:|---:|---|
| adult | 15 | 32.5k | 3.4 | fdhits benchmark collection (see note below); `;`-separated, header removed. |
| spots | 15 | 973.5k | 129.7 | fdhits benchmark collection (see note below); comma-separated, header row. |
| fd-reduced-30 | 30 | 250k | 67.9 | fdhits benchmark collection (see note below); comma-separated, header row. |
| diabetic_30c | 30 | 101.7k | 12.1 | UCI Diabetes 130-US hospitals (1999–2008): https://archive.ics.uci.edu/dataset/296/diabetes+130+us+hospitals+for+years+1999+2008 ; first 30 columns, comma-separated, header removed; also shipped standalone as `diabetic_30c.csv`. |
| atom | 31 | 160k | 28.5 | fdhits benchmark collection (see note below); `;`-separated, quoted, no header. |
| struct_sheet | 32 | 664.1k | 146.8 | fdhits benchmark collection (see note below); `;`-separated, quoted, no header. |
| ncvoter | 19 | 1.02M | 149.7 | fdhits benchmark collection (see note below); comma-separated, quoted, header row. |
| store_sales | 23 | 1M | 130.8 | TPC-DS SF1 `store_sales` fact table (https://www.tpc.org/tpcds/default5.asp); first 1,000,000 rows kept (deterministic head, 130.8 MiB). The paper's 379 is the full 2.88M-row source size. |
| tpcds_1 | 68 | 1M | 188.1 | TPC-DS SF1 `inventory` ⋈ `warehouse` ⋈ `item` ⋈ `date_dim`, first 1,000,000 rows kept; join in `scripts/sql/build_tpcds_1.sql`. |
| tpcds_2 | 63 | 1M | 399.1 | TPC-DS SF1 `store_sales` ⋈ `customer` ⋈ `customer_address` ⋈ `customer_demographics`, first 1,000,000 rows kept; join in `scripts/sql/build_tpcds_2.sql`. |
| tpcds_3 | 97 | 1M | 501.1 | TPC-DS SF1 `store_sales` ⋈ `customer` (INNER) with LEFT JOINs to `customer_address`, `customer_demographics`, `household_demographics`, `item`, `store`, `time_dim`, `date_dim` (97 columns), first 1,000,000 rows kept; join in `scripts/sql/build_tpcds_3.sql`. |
| ditag_feature | 13 | 3.96M | 340.2 | fdhits benchmark collection (see note below); `;`-separated, quoted, no header. |
| advwork (Table 4 only) | 73 | 776.3k | 16,538.9 | AdventureWorksDW `FactInventory` ⋈ `DimProduct` ⋈ `DimDate` ⋈ `DimProductSubcategory` ⋈ `DimProductCategory` (full relation, 776,287 rows; see https://learn.microsoft.com/en-us/sql/samples/adventureworks-install-configure). Join in `scripts/sql/build_advwork.sql`. |
| ncvoter_statewide (Fig. 9 only) | 67 | 1M | 3,877.7 | Statewide voter-registration export, `~`-separated; `Data/ncvoter_Statewide_normalize.csv` is the first 1,000,000 rows (raw source 3,877.7 MiB); exact URL not recorded. |

Most small benchmark relations (adult, spots, atom, struct_sheet,
fd-reduced-30, ditag_feature, ncvoter) come from the fdhits HiDrive dataset
collection used by several FD/UCC papers:
https://my.hidrive.com/share/rt.v.6myak#$/fdhits. They are also all shipped in `Data.zip` above, so the archive is
the primary source.

The TPC-DS joins were built SQL in `scripts/sql/`, and the run files keep the first 1,000,000 rows of each join.

### Preparing each file

Remove the header row:

* `Data/` files that contain a header row are marked `"HAS_HEAD": "TRUE"` in
  their configs (`spots`, `fd-reduced-30`, `ncvoter`, `store_sales`,
  `tpcds_1`, `tpcds_2`, `tpcds_3`, `advwork`, `ncvoter_statewide`); the other
  configs use `"HAS_HEAD": "FALSE"`. The encoder writes headerless output.
* Hyper-AFD's `HAS_HEAD` option can miscount tuples on some inputs; for the
  paper runs all inputs were first piped through the encoder, whose output
  (`ENCODE_FILE_PATH`) is headerless, comma-separated and has no NULL markers.

Encode NULLs (`NULL != NULL` semantics), so all algorithms compare on the same
encoded relation:

```bash
./encoder -f configs/<dataset>.json    # writes ENCODE_FILE_PATH
```

`WHICH_IS_NULL` is identical for every dataset, as in `configuration.json`:
`["?", "", "N/A", "Unknown", "None"]`. No dataset overrides the list.

## 5. Hyper-AFD

All configs are published in `configs/` (one per dataset, plus
`configs/ground_truth/` for the dual-NB ground-truth runs). The paper defaults
are:

```json
{
  "THRESHOLD": 0.01,
  "CONF": "999",
  "REFINER": "99"
}
```

`CONF` sets the significance level β of the Z-test. The Non-AFD Refiner (the
component that recovers maximal non-AFDs missed by the sampled hypergraph) is
configured through `REFINER`, which sets the Non-AFD Refiner trigger threshold γ = 1 − level:

| Value | z | Level (one-sided) | Used in paper as |
|---|---:|---:|---|
| `"80"` / `"0.2"` / `E0` | 0.92 | 0.20 | β = 0.2 |
| `"85"` / `"0.15"` / `E5` | 1.04 | 0.15 | β = 0.15 |
| `"90"` / `"0.1"` / `N0` | 1.28 | 0.10 | β = 0.1, γ = 0.9 (Non-AFD Refiner) |
| `"95"` / `"0.05"` / `N5` | 1.64 | 0.05 | β = 0.05 |
| `"99"` / `"0.01"` / `N9` | 2.34 | ≈0.01 | γ = 0.99 (Non-AFD Refiner) |
| `"999"` / `"0.001"` / `N99` | 3.09 | 0.001 | β = 0.001 (default `CONF`) |
| `"9999"` / `"0.0001"` / `N999` | 3.72 | 0.0001 | β = 0.0001 |
| `"NB"` / `"1e-12"` | 7 | ≈1.3·10⁻¹² | β = 10⁻¹² in Fig. 5; dual-NB ground truth |

Fig. 5 β-values correspond to the `CONF_PRE` levels E0, E5, N0, N5, N9, N99,
N999, NB. The JSON parser in this release accepts all of these level names,
the numeric β strings above, the historical shorthands (`"90"`, `"95"`,
`"99"`, `"999"`), and `"NB"`.

Fig. 6 γ-values are `REFINER = "99"` (γ = 0.99, level N9), `"90"` (γ = 0.9,
N0) and `"80"` (γ = 0.8, E0). In Fig. 6 the
Z-test (`CONF`) is fixed at `"NB"` (β = 10⁻¹², z ≈ 7), i.e. every candidate is
(near-)exactly verified; only the refiner trigger threshold γ is varied, so the
missing maximal non-AFDs measure the refiner's recall in isolation, excluding
Z-test interference.

Run:

```bash
./hyperafd -f configs/<dataset>.json
```

Outputs:

* `<name>_hyperafd.json` — minimal AFDs. `err` and `sup` are sample
  estimates. If `COLUMN_NAMES_FILE` is set in the config, column names with
  indices and a `filter_by` array are emitted (used for Table 4).
* `<name>_stati_row<rows>col<cols>.txt` — sampled agree sets (`agr_size`),
  sampled pairs (`sample_size`), `minimal_afd_size`, `maximal_non_afd_size`,
  per-component timing (`fas-sampler`, `hypergraph-sampler`,
  `rejection_auditor`, `non-afd refiner`, `hitting_sets`).
* If `"DUMP_MAXIMAL_NON_AFD": "TRUE"` is set (used by the ground-truth
  verification configs), `<name>_maximal_non_afd.json` is also written in
  the same `lhs`/`rhs` format as the AFD JSON, containing the maximal
  non-AFDs used to derive the hitting sets.

Sampling stops when at least 2·10⁶ pairs have been drawn and there are more
than 50 pairs per distinct agree set, or when there are more than 4·10⁵
distinct agree sets. For Fig. 4, set `"FIXED_SAMPLE": "<n>"` in the JSON
(equivalent to recompiling with `FIXED_SAMPLE` in `config.h`); for the five-run
averaging set `"SEED"`. Both are runtime config keys; no recompilation is
needed in this release.

### Column and row subsets for Fig. 9

The subsets are prefixes of the CSV files, not random samples:

* Columns: keep the first N columns in file order. `tpcds_3` (97 columns):
  N = 20, 25, …, 95, 97 (the old `col_100` label requested 100 and was capped
  at 97, i.e. all columns). `ncvoter_statewide` (67 columns):
  N = 20, 25, …, 65.
* Rows: keep the first M rows. M = 10%, 20%, …, 100% of 1,000,000 rows
  (100k, 200k, …, 1M), with columns fixed at 50 for `ncvoter_statewide` and
  80 for `tpcds_3`.
* They are obtained with the runtime config keys `"MAX_COLS"` and
  `"MAX_ROWS"` (`PreProcessor::truncate_rel`).

## 6. Baselines

Pyro (C++17 port) flags used in the recorded runs:

```bash
./pyro_tane_cpp/pyro --input <encoded>.csv --no-header \
  --max-fd-error 0.01 --no-keys > <name>_pyro.txt
```

`--no-keys` was used throughout (FD discovery only). The paper's five Pyro
runs did **not** fix `--seed`: Pyro ran with its default random seed per run
and the results were averaged over five runs (the exact random seeds were not
recorded). (Some internal rerun scripts passed `--seed 1` for specific
jobs; those were not the five-run protocol used for the paper.)
No non-default `--sample-size` was used. For the large scalability runs
(Fig. 9), `--memory-budget-mb 32000` was also passed and each run had a
2,000-second timeout.

TANE: its default error measure is g3; the paper uses g1, so pass `g1prime`:

```bash
./pyro_tane_cpp/tane --input <encoded>.csv --no-header \
  --max-fd-error 0.01 --fd-error-measure g1prime --no-keys > <name>_tane.txt
```

The ports read the first line as a header unless `--no-header` is given.

## 7. Ground truth and accuracy

### Ground-truth configuration (dual-NB + post-hoc verification)

Ground truth (Table 3, last column) was produced with the **dual-NB**
configuration: `"CONF": "NB"` and `"REFINER": "NB"` (both the Z-test and the Non-AFD Refiner at
z = 7, β ≈ 1.3·10⁻¹²; old source indices 16/16). Expanding this to
unconditional exact validation of every candidate is not practical and makes
the code effectively unrunnable, so the actual procedure is:

1. Run Hyper-AFD with the dual-NB config (`configs/ground_truth/<ds>.json`),
   dumping the maximal non-AFDs (`DUMP_MAXIMAL_NON_AFD = TRUE`).
2. Individually verify every maximal non-AFD against the data: its exact
   error must be ≥ α.
3. Compute the minimal hitting sets of the **complements** of the verified
   maximal non-AFDs (equivalently, minimal LHS sets that are not contained in
   any maximal non-AFD; `SimpleHitFind::find_cov` does this by inserting
   `~bits`); these are the minimal AFD candidates.
4. Verify every resulting minimal AFD against the data: exact error < α
   (valid) and removing any LHS attribute makes it invalid (minimal).
5. Because both the maximal side (step 2) and the minimal side (step 4) are
   verified against the data, the dual-NB result is accepted as the ground
   truth: the dual-NB setting is a very-close-to-exact configuration but is
   not theoretically guaranteed to be fully exact, and the post-hoc
   maximal/minimal verification is what justifies treating its result as GT.

By monotonicity of the error, if the maximal non-AFD list covers all non-AFD
sets, the minimal AFDs are exactly these minimal hitting sets of the
complements: step 2 checks that every blocker is truly a non-AFD, and step 4
checks that every produced AFD is valid and minimal.

All JSON attribute indices are **0-based**.

The released `accuracy_calculator` implements steps 2 and 4:

```bash
./hyperafd -f configs/ground_truth/<ds>.json
./accuracy_calculator -f configs/<ds>.json --verify-afd <name>_hyperafd.json
./accuracy_calculator -f configs/<ds>.json --verify-non-afd <name>_maximal_non_afd.json
```

Both verification modes check ALL entries against the data using the PLI
structures and report counts of invalid (`unfit`) and non-minimal (`overfit`)
AFDs, or falsely non-AFD entries. `scripts/run_gt_verify.sh <ds>` automates
this. The already verified ground truth for the twelve Table 3 datasets is in
`GT/`; alpha-specific ground truth for Fig. 7 is in `GT/alpha/`.

### Incompleteness (Table 3, "Incomplete")

Missing ground-truth minimal AFDs are counted by
`scripts/compare_incomplete.py`:

```bash
python3 scripts/compare_incomplete.py GT/<ds>.json <name>_hyperafd.json
# incomplete = |golden pairs| - |golden pairs ∩ produced pairs|
```

It reads the `lhs`/`rhs` pairs of both JSON files, so it counts what the
algorithm missed (unlike `cmp_with_golden`, which counts unmatched returned
AFDs).

### Validity of returned AFDs

```bash
./accuracy_calculator -f configs/<ds>.json   # uses SOTA_OUTFILE_PATH and HYPERAFD_OUTFILE_PATH
```

reports `overfit` (not minimal) and `unfit` (exact error ≥ α) for Hyper-AFD
and Pyro. The previously known `read_from_pyro` issue (`column_0` vs
`column1`) is fixed in the C++ port, which now emits `column1, column2, ...`.

## 8. Experiments

The `scripts/run_*.py` files are parameter-sweep drivers that invoke the
algorithm on the published configs. Plotting scripts are under
`scripts/plots/`.

| Paper result | Script | Notes / raw results |
|---|---|---|
| Table 3 (runtime, incompleteness) | `scripts/run_table3.py` | α = 0.01, β = 0.001, γ = 0.99; average of 5 runs (vary `SEED`); wall-clock from process start to end. |
| Fig. 4 (sample size) | `scripts/run_fig4_sample_size.py` | tpcds_1–tpcds_3; `FIXED_SAMPLE` ∈ {10⁵, 10⁶, 2·10⁶, 4·10⁶, 8·10⁶, 1.6·10⁷}; reports runtime and number of exact validations (`to_calculate`). |
| Fig. 5 (β) | `scripts/run_fig5_beta.py` | tpcds_3; β ∈ {0.2, 0.15, 0.1, 0.05, 0.01, 0.001, 0.0001, 10⁻¹²}; see Section 5 mapping. |
| Fig. 6 (γ, refiner threshold) | `scripts/run_fig6_gamma.py` | diabetic_30c; sample sizes 10³–10⁶; Z-test (`CONF`) fixed at NB (β = 10⁻¹², near-exact verification of every candidate); γ ∈ {0.99, 0.9, 0.8}; missing maximal non-AFDs (the refiner's recall gap) are measured against the dual-NB ground-truth maximal non-AFD set (`scripts/compare_non_afd.py`), excluding Z-test interference. |
| Fig. 7 (α) | `scripts/run_fig7_alpha.py` | diabetic_30c; α ∈ {0.001, 0.003, 0.005, 0.01, 0.03, 0.05, 0.1}; Hyper-AFD and Pyro. |
| Fig. 8 (runtime breakdown) | `scripts/run_fig8_runtime_breakdown.py` | from `<name>_stati_*.txt`; components: Hypergraph Sampler, Rejection Auditor, Non-AFD Refiner, Logical Inductor (`hitting_sets`). |
| Fig. 9 (scalability) | `scripts/run_fig9_scalability.py` | Columns: ncvoter_statewide 20–65; tpcds_3 20–95 + 97 (the 100-column point is capped at 97). Rows: 10–100% at fixed 50 columns (ncvoter_statewide) and 80 columns (tpcds_3). 2000 s timeout, 32 GB limit. |
| Fig. 10 (memory) | `scripts/run_fig10_memory.ps1` (Hyper-AFD) and `scripts/run_fig10_memory.sh` (Pyro/Linux) | diabetic_30c, ditag_feature, tpcds_1, store_sales. Hyper-AFD peak memory: maximum `WorkingSet64` sampled every 200 ms by PowerShell; Pyro: `/usr/bin/time -v` maximum resident set size under WSL2 (different OS APIs, as in the paper). |
| Table 4 (meaningful AFDs) | `scripts/run_table4_meaningful.py` + `scripts/filter_meaningful.py` | tpcds_1–tpcds_3, advwork. Cut-offs: confidence ≥ 0.9 (err/sup ≤ 0.1, otherwise `_by_related_err`), support-based filter `_by_sup_func` (`cur_sup <= min(rhs_agr^0.4, 1) - 1/|R|`, see `fdfilter::filter3`), drop near-constant RHS `ca_country`, `d_holiday`, `d_following_holiday`; support sorts entries descending for manual inspection. The reported filter counts are tpcds_1 1962→82, tpcds_2 894→23, tpcds_3 9066→65, advwork 19049→403. |
| Plots | `scripts/plots/` | Plotting scripts. |

The experiment tables above reference the published datasets and the
`scripts/run_*.py` drivers.
