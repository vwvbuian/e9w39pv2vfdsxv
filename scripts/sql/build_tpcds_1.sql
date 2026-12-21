-- tpcds_1 (paper name) = inv_join_w_i_d (old experiment name), 68 columns.
-- TPC-DS SF1 tables: inventory, warehouse, item, date_dim.
-- Join keys:
--   inventory.inv_warehouse_sk = warehouse.w_warehouse_sk
--   inventory.inv_item_sk      = item.i_item_sk
--   inventory.inv_date_sk      = date_dim.d_date_sk
-- The materialised result has 2,750,652 rows (at SF1); the experiment keeps
-- the first 1,000,000 rows.  Row selection is a deterministic prefix
-- (head -n 1000001 includes the header), so no random seed is involved.
SELECT inv.*, w.*, i.*, d.*
FROM inventory inv
LEFT JOIN warehouse w ON inv.inv_warehouse_sk = w.w_warehouse_sk
LEFT JOIN item i       ON inv.inv_item_sk      = i.i_item_sk
LEFT JOIN date_dim d   ON inv.inv_date_sk      = d.d_date_sk
LIMIT 1000000;
