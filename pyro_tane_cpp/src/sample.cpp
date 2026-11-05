#include "pyro/sample.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace pyro {

namespace {
constexpr double stdDevSmoothing = 1.0;

double calculateNonNegativeFraction(double a, double b) {
    if (a == 0) return 0.0;
    return std::max(std::numeric_limits<double>::min(), a / b);
}
} // namespace

double normalInverseCdf(double p) {
    // Acklam's algorithm.
    static const double a[] = {-3.969683028665376e+01, 2.209460984245205e+02, -2.759285104469687e+02,
                               1.383577518672690e+02, -3.066479806614716e+01, 2.506628277459239e+00};
    static const double b[] = {-5.447609879822406e+01, 1.615858368580409e+02, -1.556989798598866e+02,
                               6.680131188771972e+01, -1.328068155288572e+01};
    static const double c[] = {-7.784894002430293e-03, -3.223964580411365e-01, -2.400758277161838e+00,
                               -2.549732539343734e+00, 4.374664141464968e+00, 2.938163982698783e+00};
    static const double d[] = {7.784695709041462e-03, 3.224671290700398e-01, 2.445134137142996e+00,
                               3.754408661907416e+00};
    const double pLow = 0.02425, pHigh = 1 - pLow;
    if (p <= 0) return -std::numeric_limits<double>::infinity();
    if (p >= 1) return std::numeric_limits<double>::infinity();
    if (p < pLow) {
        double q = std::sqrt(-2 * std::log(p));
        return (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
               ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1);
    } else if (p <= pHigh) {
        double q = p - 0.5, r = q * q;
        return (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
               (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1);
    } else {
        double q = std::sqrt(-2 * std::log(1 - p));
        return -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
               ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1);
    }
}

// ---------------------------------------------------------------------------
// AgreeSetSample estimates
// ---------------------------------------------------------------------------
double AgreeSetSample::estimateAgreements(const Vertical& agreement) const {
    if (populationSize_ == 0) return 0;
    return observationsToRelationRatio(static_cast<double>(getNumAgreeSupersets(agreement)));
}

ConfidenceInterval AgreeSetSample::estimateAgreements(const Vertical& agreement, double confidence) const {
    if (populationSize_ == 0) return ConfidenceInterval(0, 0, 0);
    long long numHits = getNumAgreeSupersets(agreement);
    double sampleRatio = numHits / static_cast<double>(sampleSize_);
    double relationRatio = ratioToRelationRatio(sampleRatio);
    if (isExact() || std::isnan(confidence)) return ConfidenceInterval(relationRatio);

    double z = normalInverseCdf((confidence + 1) / 2);
    double smoothed = (numHits + stdDevSmoothing / 2) / (sampleSize_ + stdDevSmoothing);
    double stddev = std::sqrt(smoothed * (1 - smoothed) / sampleSize_);
    double minRatio = std::max(sampleRatio - z * stddev,
                               calculateNonNegativeFraction(numHits, relationData_->getNumTuplePairs()));
    double maxRatio = sampleRatio + z * stddev;
    return ConfidenceInterval(ratioToRelationRatio(minRatio), relationRatio, ratioToRelationRatio(maxRatio));
}

double AgreeSetSample::estimateMixed(const Vertical& agreement, const Vertical& disagreement) const {
    if (populationSize_ == 0) return 0;
    return observationsToRelationRatio(static_cast<double>(getNumAgreeSupersets(agreement, disagreement)));
}

ConfidenceInterval AgreeSetSample::estimateMixed(const Vertical& agreement, const Vertical& disagreement,
                                                 double confidence) const {
    if (populationSize_ == 0) return ConfidenceInterval(0, 0, 0);
    long long numHits = getNumAgreeSupersets(agreement, disagreement);
    double sampleRatio = numHits / static_cast<double>(sampleSize_);
    double relationRatio = ratioToRelationRatio(sampleRatio);
    if (isExact() || std::isnan(confidence)) return ConfidenceInterval(relationRatio);

    double z = normalInverseCdf((confidence + 1) / 2);
    double smoothed = (numHits + stdDevSmoothing / 2) / (sampleSize_ + stdDevSmoothing);
    double stddev = std::sqrt(smoothed * (1 - smoothed) / sampleSize_);
    double minRatio = std::max(sampleRatio - z * stddev,
                               calculateNonNegativeFraction(numHits, relationData_->getNumTuplePairs()));
    double maxRatio = sampleRatio + z * stddev;
    return ConfidenceInterval(ratioToRelationRatio(minRatio), relationRatio, ratioToRelationRatio(maxRatio));
}

double AgreeSetSample::estimateConditionalDisagreements(const Vertical& agreement,
                                                        const Vertical& disagreement) const {
    if (populationSize_ == 0) return 0;
    auto counts = getNumAgreeSupersetsExt(agreement, disagreement);
    long long subsampleSize = counts.first;
    long long numMatches = counts.second;
    return subsampleSize == 0 ? 0.0 : numMatches / static_cast<double>(subsampleSize);
}

ConfidenceInterval AgreeSetSample::estimateConditionalDisagreements(const Vertical& agreement,
                                                                    const Vertical& disagreement,
                                                                    double confidence) const {
    if (populationSize_ == 0) return ConfidenceInterval(0, 0, 0);
    auto counts = getNumAgreeSupersetsExt(agreement, disagreement);
    long long subsampleSize = counts.first;
    long long numMatches = counts.second;
    double sampleRatio = subsampleSize == 0 ? 0.0 : numMatches / static_cast<double>(subsampleSize);
    if (isExact() || std::isnan(confidence) || subsampleSize == 0) return ConfidenceInterval(sampleRatio);

    double smoothed = (numMatches + stdDevSmoothing / 2) / (subsampleSize + stdDevSmoothing);
    double stddev = std::sqrt(smoothed * (1 - smoothed) / subsampleSize);
    double z = normalInverseCdf((confidence + 1) / 2);
    return ConfidenceInterval(std::min(sampleRatio - z * stddev,
                                       calculateNonNegativeFraction(numMatches, populationSize_)),
                              sampleRatio, sampleRatio + z * stddev);
}

// ---------------------------------------------------------------------------
// ListAgreeSetSample
// ---------------------------------------------------------------------------
std::shared_ptr<ListAgreeSetSample> ListAgreeSetSample::createFocusedFor(
        const ColumnLayoutRelationData& relation, const Vertical& restrictionVertical,
        const std::shared_ptr<PositionListIndex>& restrictionPli, long long sampleSize, std::mt19937& random) {

    int numColumns = relation.getNumColumns();

    BitSet freeColumnIndices(numColumns);
    freeColumnIndices.setAll(restrictionVertical.columnIndices());
    freeColumnIndices.flip(0, numColumns);
    std::vector<const ColumnData*> relevantColumnData;
    for (int idx = freeColumnIndices.nextSetBit(0); idx != -1; idx = freeColumnIndices.nextSetBit(idx + 1)) {
        relevantColumnData.push_back(&relation.getColumnData(idx));
    }

    BitSet agreeSetPrototype(numColumns);
    agreeSetPrototype.setAll(restrictionVertical.columnIndices());

    std::unordered_map<BitSet, long long, BitSetHash, BitSetEqual> counters;

    long long restrictionNep = restrictionPli->getNepAsLong();
    long long actualSampleSize = std::min(sampleSize, restrictionNep);

    auto makeAgreeSet = [&](int tupleIndex1, int tupleIndex2) {
        BitSet agreeSet = agreeSetPrototype;
        for (const ColumnData* columnData : relevantColumnData) {
            int value1 = columnData->getProbingTableValue(tupleIndex1);
            if (value1 != PositionListIndex::singletonValueId &&
                value1 == columnData->getProbingTableValue(tupleIndex2)) {
                agreeSet.set(columnData->getColumn().getIndex());
            }
        }
        counters[agreeSet]++;
    };

    if (actualSampleSize >= restrictionNep) {
        // Exhaustive enumeration.
        for (const std::vector<int>& cluster : restrictionPli->getIndex()) {
            for (int i = 0; i < static_cast<int>(cluster.size()); ++i) {
                for (int j = i + 1; j < static_cast<int>(cluster.size()); ++j) {
                    makeAgreeSet(cluster[i], cluster[j]);
                }
            }
        }
    } else {
        const std::vector<std::vector<int>>& clusters = restrictionPli->getIndex();
        int numClusters = static_cast<int>(clusters.size());
        std::vector<long long> cumulative;
        if (numClusters > 1) {
            cumulative.resize(numClusters - 1);
            long long acc = 0;
            for (int i = 0; i < numClusters - 1; ++i) {
                long long s = clusters[i].size();
                acc += s * (s - 1) / 2;
                cumulative[i] = acc;
            }
        }
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        for (long long i = 0; i < actualSampleSize; ++i) {
            long long value = static_cast<long long>(dist(random) * restrictionNep);
            auto it = std::lower_bound(cumulative.begin(), cumulative.end(), value);
            int clusterIndex = static_cast<int>(it - cumulative.begin());
            if (clusterIndex > numClusters - 1) clusterIndex = numClusters - 1;
            if (clusterIndex < 0) clusterIndex = 0;
            const std::vector<int>& cluster = clusters[clusterIndex];

            int i1 = std::uniform_int_distribution<int>(0, static_cast<int>(cluster.size()) - 1)(random);
            int i2;
            do {
                i2 = std::uniform_int_distribution<int>(0, static_cast<int>(cluster.size()) - 1)(random);
            } while (i1 == i2);
            makeAgreeSet(cluster[i1], cluster[i2]);
        }
    }

    std::vector<Entry> entries;
    entries.reserve(counters.size());
    for (auto& kv : counters) entries.push_back(Entry{kv.first, kv.second});

    return std::shared_ptr<ListAgreeSetSample>(new ListAgreeSetSample(
            relation, restrictionVertical, actualSampleSize, restrictionNep, std::move(entries)));
}

long long ListAgreeSetSample::getNumAgreeSupersets(const Vertical& agreement) const {
    const BitSet& minAgree = agreement.columnIndices();
    long long count = 0;
    for (const Entry& entry : entries_) {
        if (minAgree.isSubsetOf(entry.agreeSet)) count += entry.count;
    }
    return count;
}

long long ListAgreeSetSample::getNumAgreeSupersets(const Vertical& agreement, const Vertical& disagreement) const {
    const BitSet& minAgree = agreement.columnIndices();
    const BitSet& minDisagree = disagreement.columnIndices();
    long long count = 0;
    for (const Entry& entry : entries_) {
        if (!minAgree.isSubsetOf(entry.agreeSet)) continue;
        if (entry.agreeSet.intersects(minDisagree)) continue;
        count += entry.count;
    }
    return count;
}

std::pair<long long, long long> ListAgreeSetSample::getNumAgreeSupersetsExt(const Vertical& agreement,
                                                                            const Vertical& disagreement) const {
    const BitSet& minAgree = agreement.columnIndices();
    const BitSet& minDisagree = disagreement.columnIndices();
    long long countAgreements = 0, count = 0;
    for (const Entry& entry : entries_) {
        if (!minAgree.isSubsetOf(entry.agreeSet)) continue;
        countAgreements += entry.count;
        if (entry.agreeSet.intersects(minDisagree)) continue;
        count += entry.count;
    }
    return {countAgreements, count};
}

} // namespace pyro
