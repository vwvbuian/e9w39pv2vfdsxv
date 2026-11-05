#pragma once

#include "pyro/bitset.hpp"
#include "pyro/profiling_data.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace pyro {

class RelationSchema;
class PositionListIndex;

// ---------------------------------------------------------------------------
// Vertical: a set of columns of a common RelationSchema.
//
// In the Java code, Vertical is an interface implemented both by Column and
// ColumnCombination.  Here a Vertical is a plain value type carrying a bitmask
// plus a pointer to its schema.  For single-column verticals the schema will
// simply hand out a Vertical that has that one bit set.
// ---------------------------------------------------------------------------
class Vertical {
public:
    Vertical() = default;
    Vertical(BitSet bits, const RelationSchema* schema) : bits_(std::move(bits)), schema_(schema) {}

    const BitSet& columnIndices() const { return bits_; }
    int getArity() const { return bits_.count(); }
    bool isEmpty() const { return bits_.empty(); }
    const RelationSchema* schema() const { return schema_; }

    bool contains(const Vertical& that) const { return that.bits_.isSubsetOf(bits_); }
    bool intersects(const Vertical& that) const { return bits_.intersects(that.bits_); }

    Vertical unionWith(const Vertical& that) const;
    Vertical project(const Vertical& that) const;
    Vertical without(const Vertical& that) const;
    Vertical intersect(const Vertical& that) const;
    Vertical invert() const;
    Vertical invert(const Vertical& scope) const;

    std::vector<Vertical> getParents() const;
    std::vector<const class Column*> getColumns() const;

    bool operator==(const Vertical& o) const { return bits_ == o.bits_; }
    bool operator!=(const Vertical& o) const { return !(*this == o); }

    size_t hash() const { return bits_.hash(); }

    std::string toString() const;

private:
    BitSet bits_;
    const RelationSchema* schema_ = nullptr;
};

struct VerticalHash {
    size_t operator()(const Vertical& v) const { return v.hash(); }
};
struct VerticalEqual {
    bool operator()(const Vertical& a, const Vertical& b) const { return a == b; }
};

// ---------------------------------------------------------------------------
// Column
// ---------------------------------------------------------------------------
class Column {
public:
    Column(const RelationSchema* schema, std::string name, int index)
            : schema_(schema), name_(std::move(name)), index_(index) {
        BitSet bits(index + 1);
        bits.set(index);
        vertical_ = Vertical(std::move(bits), schema);
    }

    int getIndex() const { return index_; }
    const std::string& getName() const { return name_; }
    const RelationSchema* schema() const { return schema_; }
    const Vertical& asVertical() const { return vertical_; }

    bool operator==(const Column& o) const { return index_ == o.index_ && schema_ == o.schema_; }
    size_t hash() const { return std::hash<int>()(index_); }

    std::string toString() const { return "[" + name_ + "]"; }

private:
    const RelationSchema* schema_ = nullptr;
    std::string name_;
    int index_ = 0;
    Vertical vertical_;
};

// ---------------------------------------------------------------------------
// RelationSchema
// ---------------------------------------------------------------------------
class RelationSchema {
public:
    RelationSchema(std::string name, bool isNullEqualNull)
            : name_(std::move(name)), isNullEqualNull_(isNullEqualNull) {
        emptyVertical_ = Vertical(BitSet(0), this);
    }

    const std::string& getName() const { return name_; }
    bool isNullEqualNull() const { return isNullEqualNull_; }

    void appendColumn(const std::string& name) { columns_.emplace_back(this, name, static_cast<int>(columns_.size())); }

    const std::vector<Column>& getColumns() const { return columns_; }
    const Column& getColumn(int index) const { return columns_[index]; }
    const Column* getColumn(const std::string& name) const {
        for (const auto& c : columns_) if (c.getName() == name) return &c;
        return nullptr;
    }
    int getNumColumns() const { return static_cast<int>(columns_.size()); }

    const Vertical& emptyVertical() const { return emptyVertical_; }

    Vertical getVertical(const BitSet& bits) const {
        if (bits.empty()) return emptyVertical_;
        // Normalize the width so that invert()/xor operations cover the full schema.
        BitSet full(getNumColumns());
        full.setAll(bits);
        return Vertical(std::move(full), this);
    }
    Vertical getVertical(const std::vector<int>& indices) const {
        if (indices.empty()) return emptyVertical_;
        BitSet bits(getNumColumns());
        for (int i : indices) bits.set(i);
        return getVertical(bits);
    }

    /**
     * Minimum hitting set of the given verticals (Algorithm 6 in the paper).
     *
     * @param verticals  the set family
     * @param pruning    optional predicate; return true to reject a partial hitting set
     * @param profiling  performance counters
     */
    std::vector<Vertical> calculateHittingSet(
            const std::vector<Vertical>& verticals,
            const std::function<bool(const Vertical&)>* pruning,
            ProfilingData& profiling) const;

    std::string toString() const { return name_; }

private:
    std::string name_;
    std::vector<Column> columns_;
    bool isNullEqualNull_ = true;
    Vertical emptyVertical_;
};

// ---------------------------------------------------------------------------
// ColumnData
// ---------------------------------------------------------------------------
class ColumnData {
public:
    ColumnData(const Column* column, std::vector<int> probingTable, std::shared_ptr<PositionListIndex> pli)
            : column_(column), probingTable_(std::move(probingTable)), pli_(std::move(pli)) {}

    const Column& getColumn() const { return *column_; }
    const int* getProbingTable() const { return probingTable_.data(); }
    const std::vector<int>& probingTable() const { return probingTable_; }
    int getProbingTableValue(int tupleIndex) const { return probingTable_[tupleIndex]; }
    const std::shared_ptr<PositionListIndex>& getPositionListIndex() const { return pli_; }

private:
    const Column* column_;
    std::vector<int> probingTable_;
    std::shared_ptr<PositionListIndex> pli_;
};

// ---------------------------------------------------------------------------
// RelationData / ColumnLayoutRelationData
// ---------------------------------------------------------------------------
class ColumnLayoutRelationData {
public:
    static constexpr int singletonValueId = 0;
    static constexpr int nullValueId = -1;

    ColumnLayoutRelationData(std::unique_ptr<RelationSchema> schema, std::vector<ColumnData> columnData)
            : schema_(std::move(schema)), columnData_(std::move(columnData)) {}

    RelationSchema& schema() { return *schema_; }
    const RelationSchema& schema() const { return *schema_; }
    const RelationSchema& getSchema() const { return *schema_; }

    int getNumRows() const { return columnData_.empty() ? 0 : static_cast<int>(columnData_[0].probingTable().size()); }
    int getNumColumns() const { return schema_->getNumColumns(); }
    long long getNumTuplePairs() const {
        long long n = getNumRows();
        return n * (n - 1) / 2;
    }

    const ColumnData& getColumnData(int columnIndex) const { return columnData_[columnIndex]; }
    const std::vector<ColumnData>& getColumnData() const { return columnData_; }

    std::vector<int> getTuple(int tupleIndex) const {
        std::vector<int> tuple(schema_->getNumColumns());
        for (int i = 0; i < schema_->getNumColumns(); ++i) tuple[i] = columnData_[i].getProbingTableValue(tupleIndex);
        return tuple;
    }

    /**
     * Load a CSV/TSV relation from disk.
     *
     * @param headerMode -1 = auto-detect (default), 0 = no header (first line is data),
     *                   1 = first line is a header row.
     */
    static ColumnLayoutRelationData loadCsv(const std::string& path,
                                            bool isNullEqualNull,
                                            int maxCols,
                                            long long maxRows,
                                            char forcedDelimiter = '\0',
                                            int headerMode = -1);

private:
    std::unique_ptr<RelationSchema> schema_;
    std::vector<ColumnData> columnData_;
};

// ---------------------------------------------------------------------------
// Discovered dependencies
// ---------------------------------------------------------------------------
class PartialFD {
public:
    Vertical lhs;
    const Column* rhs;
    double error;
    double score;

    PartialFD(Vertical lhs, const Column* rhs, double error, double score)
            : lhs(std::move(lhs)), rhs(rhs), error(error), score(score) {}

    std::string toString() const;
    void print(std::ostream& out) const;
};

class PartialKey {
public:
    Vertical vertical;
    double error;
    double score;

    PartialKey(Vertical vertical, double error, double score)
            : vertical(std::move(vertical)), error(error), score(score) {}

    std::string toString() const;
    void print(std::ostream& out) const;
};

} // namespace pyro
