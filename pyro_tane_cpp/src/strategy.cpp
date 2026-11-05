#include "pyro/strategy.hpp"
#include "pyro/profiling_context.hpp"
#include "pyro/search_space.hpp"

#include <cmath>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace pyro {

namespace {
int compareInt(int a, int b) { return a < b ? -1 : (a > b ? 1 : 0); }
int compareDouble(double a, double b) { return a < b ? -1 : (a > b ? 1 : 0); }

int lexCompare(const BitSet& x, const BitSet& y) {
    int i = x.nextSetBit(0), j = y.nextSetBit(0);
    while (i != -1 || j != -1) {
        if (i == -1) return -1;
        if (j == -1) return 1;
        if (i < j) return -1;
        if (i > j) return 1;
        i = x.nextSetBit(i + 1);
        j = y.nextSetBit(j + 1);
    }
    return 0;
}

double roundError(double error) { return std::ceil(error * 32768.0) / 32768.0; }
} // namespace

// ---------------------------------------------------------------------------
// DependencyCandidate
// ---------------------------------------------------------------------------
std::string DependencyCandidate::toString() const {
    std::ostringstream out;
    out << "candidate " << vertical.toString() << " (err=" << error.toString()
        << ", exact=" << (isExact() ? "true" : "false") << ")";
    return out.str();
}

bool DependencyCandidateComparator::operator()(const DependencyCandidate& a, const DependencyCandidate& b) const {
    int c;
    switch (mode) {
        case ARITY:
            c = compareInt(a.vertical.getArity(), b.vertical.getArity());
            if (c != 0) return c < 0;
            c = compareDouble(a.error.getMean(), b.error.getMean());
            if (c != 0) return c < 0;
            return lexCompare(a.vertical.columnIndices(), b.vertical.columnIndices()) < 0;
        case MEAN_ERROR:
            c = compareDouble(a.error.getMean(), b.error.getMean());
            if (c != 0) return c < 0;
            c = compareInt(a.vertical.getArity(), b.vertical.getArity());
            if (c != 0) return c < 0;
            return lexCompare(a.vertical.columnIndices(), b.vertical.columnIndices()) < 0;
        case MIN_ERROR:
            c = compareDouble(a.error.getMin(), b.error.getMin());
            if (c != 0) return c < 0;
            c = compareInt(a.vertical.getArity(), b.vertical.getArity());
            if (c != 0) return c < 0;
            return lexCompare(a.vertical.columnIndices(), b.vertical.columnIndices()) < 0;
        case FULL_ARITY_ERROR:
            c = compareDouble(a.error.getMean(), b.error.getMean());
            if (c != 0) return c < 0;
            c = compareInt(a.vertical.getArity(), b.vertical.getArity());
            if (c != 0) return c < 0;
            return lexCompare(a.vertical.columnIndices(), b.vertical.columnIndices()) < 0;
        case FULL_ERROR_ARITY:
        default:
            c = compareDouble(a.error.getMean(), b.error.getMean());
            if (c != 0) return c < 0;
            c = compareInt(b.vertical.getArity(), a.vertical.getArity()); // arity DESC
            if (c != 0) return c < 0;
            return lexCompare(a.vertical.columnIndices(), b.vertical.columnIndices()) < 0;
    }
}

// ---------------------------------------------------------------------------
// DependencyStrategy
// ---------------------------------------------------------------------------
bool DependencyStrategy::shouldResample(const Vertical& vertical, double boostFactor) {
    if (context->configuration.sampleSize <= 0 || vertical.getArity() < 1) return false;

    auto currentSample = context->getAgreeSetSample(vertical);
    if (!currentSample) return true;
    if (currentSample->isExact()) return false;

    auto pli = context->pliCache.get(vertical);
    double nep = pli ? static_cast<double>(pli->getNepAsLong())
                     : currentSample->estimateAgreements(vertical) *
                               static_cast<double>(context->getRelationData().getNumTuplePairs());

    if (nep <= context->configuration.sampleSize * boostFactor) return true;

    double newSamplingRatio =
            context->configuration.sampleSize * boostFactor / nep;
    return newSamplingRatio >= 2 * currentSample->getSamplingRatio();
}

// ---------------------------------------------------------------------------
// FdG1Strategy
// ---------------------------------------------------------------------------
void FdG1Strategy::ensureInitialized(SearchSpace& searchSpace) {
    if (searchSpace.isInitialized) return;
    const long long startNanos = 0;
    (void) startNanos;
    double zeroFdError = calculateError(context->getSchema().emptyVertical());
    searchSpace.addLaunchPad(DependencyCandidate(
            context->getSchema().emptyVertical(), ConfidenceInterval(zeroFdError), true));
    searchSpace.isInitialized = true;
}

double FdG1Strategy::calculateError(const Vertical& lhs) {
    context->profilingData.numErrorCalculations++;
    if (lhs.getArity() == 0) {
        auto rhsPli = context->pliCache.get(rhs_->asVertical());
        return calculateG1(rhsPli->getNip());
    }
    auto lhsPli = context->pliCache.getOrCreateFor(lhs, *context);
    auto jointPli = context->pliCache.get(lhs.unionWith(rhs_->asVertical()));
    if (jointPli) {
        return calculateG1(static_cast<double>(lhsPli->getNepAsLong() - jointPli->getNepAsLong()));
    }
    return calculateG1FromPli(*lhsPli);
}

double FdG1Strategy::calculateG1FromPli(const PositionListIndex& lhsPli) {
    long long numViolations = 0;
    const int* probingTable = context->relationData.getColumnData(rhs_->getIndex()).getProbingTable();
    // Same shape as the Java original: one reusable map, cleared per cluster.
    for (const std::vector<int>& cluster : lhsPli.getIndex()) {
        valueCounts_.clear();
        for (int position : cluster) {
            int valueId = probingTable[position];
            if (valueId != PositionListIndex::singletonValueId) valueCounts_[valueId]++;
        }
        long long numViolationsInCluster = static_cast<long long>(cluster.size()) * (cluster.size() - 1) / 2;
        for (auto& kv : valueCounts_) {
            numViolationsInCluster -= static_cast<long long>(kv.second) * (kv.second - 1) / 2;
        }
        numViolations += numViolationsInCluster;
    }
    return calculateG1(static_cast<double>(numViolations));
}

double FdG1Strategy::calculateG1(double numViolatingTuplePairs) const {
    long long numTuplePairs = context->getRelationData().getNumTuplePairs();
    if (numTuplePairs == 0) return 0;
    return roundError(numViolatingTuplePairs / static_cast<double>(numTuplePairs));
}

ConfidenceInterval FdG1Strategy::calculateG1(const ConfidenceInterval& numViolations) const {
    return ConfidenceInterval(calculateG1(numViolations.getMin()),
                              calculateG1(numViolations.getMean()),
                              calculateG1(numViolations.getMax()));
}

DependencyCandidate FdG1Strategy::createDependencyCandidate(const Vertical& vertical) {
    if (!context->hasAgreeSetSamples()) {
        return DependencyCandidate(vertical, ConfidenceInterval(0, 0.5, 1), false);
    }
    auto agreeSetSample = context->getAgreeSetSample(vertical);
    if (!agreeSetSample) {
        return DependencyCandidate(vertical, ConfidenceInterval(0, 0.5, 1), false);
    }
    context->profilingData.numErrorEstimations++;
    ConfidenceInterval numViolatingTuplePairs =
            agreeSetSample->estimateMixed(vertical, rhs_->asVertical(), context->configuration.estimateConfidence)
                    .multiply(static_cast<double>(context->getRelationData().getNumTuplePairs()));
    return DependencyCandidate(vertical, calculateG1(numViolatingTuplePairs), false);
}

std::string FdG1Strategy::format(const Vertical& vertical) {
    return vertical.toString() + "->" + rhs_->getName();
}

void FdG1Strategy::registerDependency(const Vertical& vertical, double error) {
    context->profilingData.numDependencies++;
    context->profilingData.dependencyArity += vertical.getArity();
    context->registerFd(vertical, rhs_, error, context->rateFdScore(vertical, *rhs_));
}

std::string FdG1Strategy::toString() const {
    std::ostringstream out;
    out << "FD[RHS=" << rhs_->getName() << ", g1<=(" << minNonDependencyError << ".." << maxDependencyError << ")]";
    return out.str();
}

// ---------------------------------------------------------------------------
// KeyG1Strategy
// ---------------------------------------------------------------------------
void KeyG1Strategy::ensureInitialized(SearchSpace& searchSpace) {
    if (searchSpace.isInitialized) return;
    for (const Column& column : context->getSchema().getColumns()) {
        if (isIrrelevantColumn(column.getIndex())) continue;
        searchSpace.addLaunchPad(createDependencyCandidate(column.asVertical()));
    }
    searchSpace.isInitialized = true;
}

double KeyG1Strategy::calculateError(const Vertical& keyCandidate) {
    context->profilingData.numErrorCalculations++;
    auto pli = context->pliCache.getOrCreateFor(keyCandidate, *context);
    return calculateKeyError(*pli);
}

double KeyG1Strategy::calculateKeyError(const PositionListIndex& pli) const {
    return calculateKeyError(pli.getNep());
}

double KeyG1Strategy::calculateKeyError(double numEqualityPairs) const {
    long long numTuplePairs = context->getRelationData().getNumTuplePairs();
    if (numTuplePairs == 0) return 0;
    return roundError(numEqualityPairs / static_cast<double>(numTuplePairs));
}

ConfidenceInterval KeyG1Strategy::calculateKeyError(const ConfidenceInterval& estimatedEqualityPairs) const {
    return ConfidenceInterval(calculateKeyError(estimatedEqualityPairs.getMin()),
                              calculateKeyError(estimatedEqualityPairs.getMean()),
                              calculateKeyError(estimatedEqualityPairs.getMax()));
}

DependencyCandidate KeyG1Strategy::createDependencyCandidate(const Vertical& vertical) {
    if (vertical.getArity() == 1) {
        context->profilingData.numErrorCalculations++;
        auto pli = context->pliCache.getOrCreateFor(vertical, *context);
        double keyError = calculateKeyError(static_cast<double>(pli->getNepAsLong()));
        return DependencyCandidate(vertical, ConfidenceInterval(keyError), true);
    }
    if (!context->hasAgreeSetSamples()) {
        return DependencyCandidate(vertical, ConfidenceInterval(0, 0.5, 1), false);
    }
    auto agreeSetSample = context->getAgreeSetSample(vertical);
    if (!agreeSetSample) {
        return DependencyCandidate(vertical, ConfidenceInterval(0, 0.5, 1), false);
    }
    context->profilingData.numErrorEstimations++;
    ConfidenceInterval estimatedEqualityPairs =
            agreeSetSample->estimateAgreements(vertical, context->configuration.estimateConfidence)
                    .multiply(static_cast<double>(context->getRelationData().getNumTuplePairs()));
    return DependencyCandidate(vertical, calculateKeyError(estimatedEqualityPairs), false);
}

std::string KeyG1Strategy::format(const Vertical& vertical) { return "key(" + vertical.toString() + ")"; }

void KeyG1Strategy::registerDependency(const Vertical& vertical, double error) {
    context->profilingData.numDependencies++;
    context->profilingData.dependencyArity += vertical.getArity();
    context->registerUcc(vertical, error, std::numeric_limits<double>::quiet_NaN());
}

Vertical KeyG1Strategy::getIrrelevantColumns() const { return context->getSchema().emptyVertical(); }

std::string KeyG1Strategy::toString() const {
    std::ostringstream out;
    out << "Key[g1<=(" << minNonDependencyError << ".." << maxDependencyError << ")]";
    return out.str();
}

} // namespace pyro
