-- tpcds_2 (paper name) = cc_join_ss / cc_join_ss_full_dim (old names), 63 columns.
-- Matches `scripts/original_dataset_build.ipynb` (DuckDB):
--   store_sales_clip (first 1,000,000 rows)
--   JOIN customer
--   LEFT JOIN customer_address
--   LEFT JOIN customer_demographics
-- Join keys:
--   store_sales.ss_customer_sk  = customer.c_customer_sk
--   customer.c_current_addr_sk  = customer_address.ca_address_sk
--   customer.c_current_cdemo_sk = customer_demographics.cd_demo_sk
-- The full unclipped join (cc_join_ss_full_dim.csv) has 2,750,652 rows; the
-- experiment uses the first 1,000,000 rows (deterministic prefix, no random seed).
WITH ss AS (
    SELECT * FROM store_sales LIMIT 1000000
)
SELECT ss.*, c.*, ca.*, cd.*
FROM ss
JOIN customer c                ON ss.ss_customer_sk = c.c_customer_sk
LEFT JOIN customer_address ca  ON c.c_current_addr_sk = ca.ca_address_sk
LEFT JOIN customer_demographics cd ON c.c_current_cdemo_sk = cd.cd_demo_sk;
