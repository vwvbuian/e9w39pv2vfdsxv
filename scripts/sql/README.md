# Dataset construction

The datasets in `Data/` were produced from the original public tables as
follows (all TPC-DS tables were generated with the official TPC-DS dbgen tool,
scale factor 1; see the `TPC-DS-Tool` archive in the authors' environment).

* `store_sales`: TPC-DS `store_sales` fact table at SF1 (2,880,404 rows). The
  experiment file is the first 1,000,000 rows (`head -n 1000001` including the
  header line).
* `tpcds_1`: `inventory` ⋈ `warehouse` ⋈ `item` ⋈ `date_dim` (68 columns).
* `tpcds_2`: `store_sales` ⋈ `customer` ⋈ `customer_address` ⋈
  `customer_demographics` (63 columns).
* `tpcds_3`: `store_sales` ⋈ `item` ⋈ `household_demographics` ⋈
  `customer_demographics` ⋈ `time_dim` ⋈ `date_dim` (97 columns).
* `advwork`: AdventureWorksDW `FactInventory` ⋈ `DimProduct` ⋈ `DimDate` ⋈
  `DimProductSubcategory` ⋈ `DimProductCategory` (73 columns, 776,287 rows,
  the full relation).
* `ncvoter_statewide`: North Carolina statewide voter registration export,
  normalized with `~` as delimiter (67 columns); the first 1,000,000 rows are
  used for Fig. 9.

Row clipping for the TPC-DS joins is a deterministic prefix of the joined
result (first 1,000,000 rows); no random sampling and no random seed were used.
The exact DBMS/export tool used to materialise the original CSV files was not
recorded; the SQL files here reproduce the same joins and column order.
