-- advwork (Table 4), 73 columns, 776,287 rows.
-- AdventureWorksDW tables: FactInventory, DimProduct, DimDate,
-- DimProductSubcategory, DimProductCategory.
-- Join keys:
--   FactInventory.ProductKey            = DimProduct.ProductKey
--   FactInventory.DateKey               = DimDate.DateKey
--   DimProduct.ProductSubcategoryKey    = DimProductSubcategory.ProductSubcategoryKey
--   DimProductSubcategory.ProductCategoryKey = DimProductCategory.ProductCategoryKey
-- The _1 suffix in the exported CSV (ProductKey_1, DateKey_1, ...) is added
-- automatically by DuckDB when joined tables have duplicate column names;
-- the original dimension columns are also named ProductKey, DateKey, etc.
-- The two subcategory/category joins are LEFT JOINs: products without a
-- subcategory (e.g. ProductKey 1) appear with empty dimension fields in the
-- exported CSV. The full relation (no row sampling) is used in the experiments.
SELECT f.*, p.*, d.*, ps.*, pc.*
FROM FactInventory f
JOIN DimProduct p              ON f.ProductKey = p.ProductKey
JOIN DimDate d                 ON f.DateKey    = d.DateKey
LEFT JOIN DimProductSubcategory ps ON p.ProductSubcategoryKey = ps.ProductSubcategoryKey
LEFT JOIN DimProductCategory pc    ON ps.ProductCategoryKey   = pc.ProductCategoryKey;
