-- tpcds_3 (paper name) = ss_join_i_hd_cd_t_d (old name), 97 columns.
-- Matches the original DuckDB notebook (`scripts/original_dataset_build.ipynb`,
-- cell 10): the intermediate 128-column relation joins store_sales with
-- customer (INNER JOIN), then LEFT JOINs customer_address, customer_demographics,
-- household_demographics, item, store, time_dim and date_dim. The final
-- 97-column relation drops the customer and customer_address columns.
-- Full relation: 2,750,652 rows. The experiment file keeps the first 1,000,000
-- rows (deterministic prefix, no random seed).
-- Join keys:
--   store_sales.ss_customer_sk  = customer.c_customer_sk          (INNER)
--   customer.c_current_addr_sk  = customer_address.ca_address_sk  (LEFT)
--   customer.c_current_cdemo_sk = customer_demographics.cd_demo_sk (LEFT)
--   store_sales.ss_hdemo_sk     = household_demographics.hd_demo_sk (LEFT)
--   store_sales.ss_item_sk      = item.i_item_sk                  (LEFT)
--   store_sales.ss_store_sk     = store.s_store_sk                (LEFT)
--   store_sales.ss_sold_time_sk = time_dim.t_time_sk              (LEFT)
--   store_sales.ss_sold_date_sk = date_dim.d_date_sk              (LEFT)
SELECT ss.*, i.*, hd.*, cd.*, t.*, d.*
FROM store_sales ss
JOIN customer c                    ON ss.ss_customer_sk  = c.c_customer_sk
LEFT JOIN customer_address ca      ON c.c_current_addr_sk = ca.ca_address_sk
LEFT JOIN customer_demographics cd ON c.c_current_cdemo_sk = cd.cd_demo_sk
LEFT JOIN household_demographics hd ON ss.ss_hdemo_sk    = hd.hd_demo_sk
LEFT JOIN item i                   ON ss.ss_item_sk      = i.i_item_sk
LEFT JOIN store s                  ON ss.ss_store_sk     = s.s_store_sk
LEFT JOIN time_dim t               ON ss.ss_sold_time_sk = t.t_time_sk
LEFT JOIN date_dim d               ON ss.ss_sold_date_sk = d.d_date_sk
LIMIT 1000000;
