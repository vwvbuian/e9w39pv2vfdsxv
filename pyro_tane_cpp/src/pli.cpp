#include "pyro/pli.hpp"
#include "pyro/profiling_context.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace pyro {

namespace {
struct IntVectorHash {
    size_t operator()(const std::vector<int>& v) const {
        size_t h = 1469598103934665603ULL;
        for (int x : v) {
            h ^= static_cast<size_t>(x) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        }
        return h;
    }
};
} // namespace

std::shared_ptr<PositionListIndex> PositionListIndex::createFor(const std::vector<int>& data,
                                                                bool isNullEqualNull) {
    std::unordered_map<int, std::vector<int>> groups;
    groups.reserve(data.size());
    for (int position = 0; position < static_cast<int>(data.size()); ++position) {
        groups[data[position]].push_back(position);
    }

    std::optional<std::vector<int>> nullCluster;
    if (isNullEqualNull) {
        auto it = groups.find(nullValueId);
        if (it != groups.end()) nullCluster = it->second;
    } else {
        groups.erase(nullValueId);
    }

    double keyGap = 0;
    long long nep = 0;
    int size = 0;
    for (auto it = groups.begin(); it != groups.end();) {
        if (it->second.size() <= 1) {
            it = groups.erase(it);
            continue;
        }
        double s = static_cast<double>(it->second.size());
        keyGap += s * std::log(s);
        nep += static_cast<long long>(it->second.size()) * (it->second.size() - 1) / 2;
        size += static_cast<int>(it->second.size());
        ++it;
    }

    double entropy = 0;
    if (!data.empty()) entropy = std::log(static_cast<double>(data.size())) - keyGap / data.size();

    std::vector<std::vector<int>> clusters;
    clusters.reserve(groups.size());
    for (auto& kv : groups) clusters.push_back(std::move(kv.second));
    std::sort(clusters.begin(), clusters.end(),
              [](const std::vector<int>& a, const std::vector<int>& b) { return a.front() < b.front(); });

    return std::shared_ptr<PositionListIndex>(new PositionListIndex(
            std::move(clusters), std::move(nullCluster), size, entropy, nep,
            static_cast<int>(data.size()), static_cast<int>(data.size())));
}

std::shared_ptr<PositionListIndex> PositionListIndex::intersect(const PositionListIndex& that) const {
    if (size_ > that.size_) return that.probe(getProbingTable());
    return probe(that.getProbingTable());
}

std::shared_ptr<PositionListIndex> PositionListIndex::probe(const std::vector<int>& probingTable) const {
    std::vector<std::vector<int>> newIndex;
    int newSize = 0;
    double newKeyGap = 0;
    long long newNep = 0;

    std::unordered_map<int, std::vector<int>> partialIndex;
    std::optional<std::vector<int>> nullCluster;

    for (const std::vector<int>& positions : index_) {
        bool isThisNullCluster = nullCluster_.has_value() && (&positions == &*nullCluster_);
        for (int position : positions) {
            int id = probingTable[position];
            if (id == singletonValueId) continue;
            partialIndex[id].push_back(position);
        }
        for (auto& kv : partialIndex) {
            if (kv.second.size() <= 1) continue;
            double s = static_cast<double>(kv.second.size());
            newKeyGap += s * std::log(s);
            newNep += static_cast<long long>(kv.second.size()) * (kv.second.size() - 1) / 2;
            newSize += static_cast<int>(kv.second.size());
            newIndex.push_back(kv.second);
        }
        if (isThisNullCluster) {
            auto it = partialIndex.find(nullValueId);
            if (it != partialIndex.end()) nullCluster = it->second;
        }
        partialIndex.clear();
    }

    double newEntropy = 0;
    if (relationSize_ > 0) newEntropy = std::log(static_cast<double>(relationSize_)) - newKeyGap / relationSize_;
    std::sort(newIndex.begin(), newIndex.end(),
              [](const std::vector<int>& a, const std::vector<int>& b) { return a.front() < b.front(); });

    return std::shared_ptr<PositionListIndex>(new PositionListIndex(
            std::move(newIndex), std::move(nullCluster), newSize, newEntropy, newNep,
            relationSize_, originalRelationSize_));
}

std::shared_ptr<PositionListIndex> PositionListIndex::probeAll(const Vertical& probingColumns,
                                                               const ColumnLayoutRelationData& relationData) const {
    std::vector<std::vector<int>> newIndex;
    int newSize = 0;
    double newKeyGap = 0;
    long long newNep = 0;

    std::unordered_map<std::vector<int>, std::vector<int>, IntVectorHash> partialIndex;
    std::optional<std::vector<int>> nullCluster;

    std::vector<int> probingIndices = probingColumns.columnIndices().toIntVector();

    for (const std::vector<int>& cluster : index_) {
        for (int position : cluster) {
            std::vector<int> probe;
            probe.reserve(probingIndices.size());
            bool ok = true;
            for (int idx : probingIndices) {
                int value = relationData.getColumnData(idx).getProbingTableValue(position);
                if (value == singletonValueId) { ok = false; break; }
                probe.push_back(value);
            }
            if (!ok) continue;
            partialIndex[probe].push_back(position);
        }
        for (auto& kv : partialIndex) {
            if (kv.second.size() <= 1) continue;
            double s = static_cast<double>(kv.second.size());
            newKeyGap += s * std::log(s);
            newNep += static_cast<long long>(kv.second.size()) * (kv.second.size() - 1) / 2;
            newSize += static_cast<int>(kv.second.size());
            newIndex.push_back(kv.second);
        }
        partialIndex.clear();
    }

    double newEntropy = 0;
    if (relationSize_ > 0) newEntropy = std::log(static_cast<double>(relationSize_)) - newKeyGap / relationSize_;
    std::sort(newIndex.begin(), newIndex.end(),
              [](const std::vector<int>& a, const std::vector<int>& b) { return a.front() < b.front(); });

    return std::shared_ptr<PositionListIndex>(new PositionListIndex(
            std::move(newIndex), std::move(nullCluster), newSize, newEntropy, newNep,
            relationSize_, originalRelationSize_));
}

std::vector<int> PositionListIndex::getProbingTable() const {
    std::vector<int> probingTable(originalRelationSize_, singletonValueId);
    int nextClusterId = singletonValueId + 1;
    for (const std::vector<int>& cluster : index_) {
        int valueId = nextClusterId++;
        for (int position : cluster) probingTable[position] = valueId;
    }
    return probingTable;
}

int PositionListIndex::getClusterSize(int probingTableId) const {
    if (probingTableId == singletonValueId) return 1;
    if (probingTableId == nullValueId) return nullCluster_ ? static_cast<int>(nullCluster_->size()) : 0;
    return static_cast<int>(index_[probingTableId - 1].size());
}

// ---------------------------------------------------------------------------
// PLICache
// ---------------------------------------------------------------------------
namespace {
struct PositionListIndexRank {
    Vertical vertical;
    std::shared_ptr<PositionListIndex> pli;
    int addedArity;
};
} // namespace

PLICache::PLICache(const ColumnLayoutRelationData& relationData)
        : relationData_(relationData), index_(&relationData.getSchema()) {
    for (const Column& column : relationData.getSchema().getColumns()) {
        index_.put(column.asVertical(), relationData.getColumnData(column.getIndex()).getPositionListIndex());
    }
}

std::shared_ptr<PositionListIndex> PLICache::get(const Vertical& vertical) const {
    const auto* v = index_.get(vertical);
    return v ? *v : nullptr;
}

std::shared_ptr<PositionListIndex> PLICache::getOrCreateFor(const Vertical& vertical, ProfilingContext& context) {
    context.checkMemory();

    std::shared_ptr<PositionListIndex> pli = get(vertical);
    if (pli) return pli;

    // Look for cached PLIs from which the requested PLI can be constructed.
    std::vector<std::pair<Vertical, std::shared_ptr<PositionListIndex>>> subsetEntries =
            index_.getSubsetEntries(vertical);

    PositionListIndexRank smallestPliRank;
    bool hasSmallest = false;
    std::vector<PositionListIndexRank> ranks;
    ranks.reserve(subsetEntries.size());
    for (auto& entry : subsetEntries) {
        PositionListIndexRank rank{entry.first, entry.second, entry.first.getArity()};
        if (!hasSmallest || smallestPliRank.pli->size() > rank.pli->size() ||
            (smallestPliRank.pli->size() == rank.pli->size() && smallestPliRank.addedArity < rank.addedArity)) {
            smallestPliRank = rank;
            hasSmallest = true;
        }
        ranks.push_back(rank);
    }

    std::vector<PositionListIndexRank> operands;
    BitSet cover(relationData_.getNumColumns()), coverTester(relationData_.getNumColumns());
    if (hasSmallest) {
        operands.push_back(smallestPliRank);
        cover.setAll(smallestPliRank.vertical.columnIndices());

        while (cover.count() < vertical.getArity() && !ranks.empty()) {
            bool hasBest = false;
            PositionListIndexRank bestRank;
            for (auto it = ranks.begin(); it != ranks.end();) {
                PositionListIndexRank& rank = *it;
                coverTester = BitSet(relationData_.getNumColumns());
                coverTester.setAll(rank.vertical.columnIndices());
                coverTester.andNotWith(cover);
                rank.addedArity = coverTester.count();
                if (rank.addedArity < 2) {
                    it = ranks.erase(it);
                    continue;
                }
                if (!hasBest || bestRank.addedArity < rank.addedArity ||
                    (bestRank.addedArity == rank.addedArity && bestRank.pli->size() > rank.pli->size())) {
                    bestRank = rank;
                    hasBest = true;
                }
                ++it;
            }
            if (hasBest) {
                operands.push_back(bestRank);
                cover.setAll(bestRank.vertical.columnIndices());
            }
        }
    }

    // Supply PLIs from columns still missing in the cover.
    for (const Column* column : vertical.getColumns()) {
        if (!cover.test(column->getIndex())) {
            const ColumnData& cd = relationData_.getColumnData(column->getIndex());
            operands.push_back(PositionListIndexRank{column->asVertical(), cd.getPositionListIndex(), 1});
        }
    }

    std::sort(operands.begin(), operands.end(),
              [](const PositionListIndexRank& a, const PositionListIndexRank& b) {
                  return a.pli->size() < b.pli->size();
              });

    std::mt19937& random = context.randomEngine();
    double cachingProbability = context.configuration.cachingProbability;

    if (static_cast<int>(operands.size()) >= context.configuration.naryIntersectionSize) {
        const PositionListIndexRank& baseRank = operands[0];
        pli = baseRank.pli->probeAll(vertical.without(baseRank.vertical), relationData_);
        if (std::uniform_real_distribution<double>(0, 1)(random) < cachingProbability) index_.put(vertical, pli);
    } else {
        Vertical currentVertical;
        for (const PositionListIndexRank& operand : operands) {
            if (!pli) {
                currentVertical = operand.vertical;
                pli = operand.pli;
            } else {
                currentVertical = currentVertical.unionWith(operand.vertical);
                pli = pli->intersect(*operand.pli);
                if (std::uniform_real_distribution<double>(0, 1)(random) < cachingProbability) {
                    index_.put(currentVertical, pli);
                }
            }
        }
    }
    return pli;
}

long long PLICache::estimateBytes() const {
    long long bytes = 0;
    for (const auto& entry : index_.entrySet()) {
        bytes += entry.second->memoryBytes() + kPerEntryOverhead;
    }
    return bytes;
}

void PLICache::shrink(double factor) {
    long long total = estimateBytes();
    long long target = static_cast<long long>(total * factor);
    if (total <= target) return;

    // Collect removable (arity > 1) entries, lowest arity first (cf. Java VerticalMap.shrink).
    std::vector<std::pair<Vertical, long long>> removable;
    for (const auto& entry : index_.entrySet()) {
        if (entry.first.getArity() > 1) {
            removable.emplace_back(entry.first, entry.second->memoryBytes() + kPerEntryOverhead);
        }
    }
    std::sort(removable.begin(), removable.end(),
              [](const std::pair<Vertical, long long>& a, const std::pair<Vertical, long long>& b) {
                  return a.first.getArity() < b.first.getArity();
              });

    for (const auto& entry : removable) {
        if (total <= target) break;
        index_.remove(entry.first);
        total -= entry.second;
    }
}

} // namespace pyro
