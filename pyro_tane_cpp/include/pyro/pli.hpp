#pragma once

#include "pyro/model.hpp"
#include "pyro/vertical_map.hpp"

#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace pyro {

class ProfilingContext;

// ---------------------------------------------------------------------------
// PositionListIndex (also: stripped partition, PLI).
//
// Port of de.hpi.isg.pyro.util.PositionListIndex.
// ---------------------------------------------------------------------------
class PositionListIndex {
public:
    static constexpr int singletonValueId = 0;
    static constexpr int nullValueId = -1;

    /** Build a PLI for a raw value vector. */
    static std::shared_ptr<PositionListIndex> createFor(const std::vector<int>& data, bool isNullEqualNull);

    /** PLI intersection: probe the smaller PLI against the larger PLI's probing table. */
    std::shared_ptr<PositionListIndex> intersect(const PositionListIndex& that) const;

    /** Probe this PLI against the given probing table. */
    std::shared_ptr<PositionListIndex> probe(const std::vector<int>& probingTable) const;

    /** Probe this PLI against an arbitrary set of columns (used for n-ary intersections). */
    std::shared_ptr<PositionListIndex> probeAll(const Vertical& probingColumns,
                                                const ColumnLayoutRelationData& relationData) const;

    /**
     * Build a probing table on demand. Like the Java {@code getProbingTable()} this does
     * <b>not</b> cache the result, so that the memory footprint matches the Java implementation.
     * (The column probing tables are cached in {@code ColumnData} instead.)
     */
    std::vector<int> getProbingTable() const;

    int getClusterSize(int probingTableId) const;

    const std::vector<std::vector<int>>& getIndex() const { return index_; }
    const std::vector<int>* getNullCluster() const { return nullCluster_ ? &*nullCluster_ : nullptr; }

    double getEntropy() const { return entropy_; }
    double getMaximumNip() const {
        return static_cast<double>(relationSize_) * (relationSize_ - 1) / 2.0;
    }
    double getNip() const { return getMaximumNip() - static_cast<double>(nep_); }
    double getNep() const { return static_cast<double>(nep_); }
    long long getNepAsLong() const { return nep_; }

    int size() const { return size_; }
    int getNumNonSingletonClusters() const { return static_cast<int>(index_.size()); }
    int getNumSingletonClusters() const { return relationSize_ - size_; }
    int getRelationSize() const { return relationSize_; }

    /** Approximate resident memory of this PLI in bytes (clusters + object overhead). */
    long long memoryBytes() const {
        long long bytes = static_cast<long long>(sizeof(*this));
        for (const std::vector<int>& cluster : index_) {
            bytes += static_cast<long long>(cluster.capacity()) * sizeof(int) + sizeof(cluster);
        }
        if (nullCluster_) {
            bytes += static_cast<long long>(nullCluster_->capacity()) * sizeof(int) + sizeof(*nullCluster_);
        }
        return bytes;
    }

private:
    PositionListIndex(std::vector<std::vector<int>> index,
                      std::optional<std::vector<int>> nullCluster,
                      int size,
                      double entropy,
                      long long nep,
                      int relationSize,
                      int originalRelationSize)
            : index_(std::move(index)),
              nullCluster_(std::move(nullCluster)),
              size_(size),
              entropy_(entropy),
              nep_(nep),
              relationSize_(relationSize),
              originalRelationSize_(originalRelationSize) {}

    std::vector<std::vector<int>> index_;
    std::optional<std::vector<int>> nullCluster_;
    int size_;
    double entropy_;
    long long nep_;
    int relationSize_;
    int originalRelationSize_;
};

// ---------------------------------------------------------------------------
// PLICache
// ---------------------------------------------------------------------------
class PLICache {
public:
    explicit PLICache(const ColumnLayoutRelationData& relationData);

    std::shared_ptr<PositionListIndex> get(const Vertical& vertical) const;
    std::shared_ptr<PositionListIndex> getOrCreateFor(const Vertical& vertical, ProfilingContext& context);

    int size() const { return index_.size(); }
    VerticalMap<std::shared_ptr<PositionListIndex>>& getIndex() { return index_; }

    /** Approximate live memory of all cached PLIs (including per-entry trie overhead). */
    long long estimateBytes() const;

    /** Evict arity>1 entries (lowest arity first) until only {@code factor} of the live bytes remain. */
    void shrink(double factor);

private:
    const ColumnLayoutRelationData& relationData_;
    VerticalMap<std::shared_ptr<PositionListIndex>> index_;
    static constexpr long long kPerEntryOverhead = 800;
};

} // namespace pyro
