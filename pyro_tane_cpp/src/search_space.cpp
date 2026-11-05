#include "pyro/search_space.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace pyro {

SearchSpace::SearchSpace(int id, DependencyStrategy& strategy, const RelationSchema& schema,
                         DependencyCandidateComparator comparator)
        : id(id),
          sampleBoost(1.0),
          recursionDepth(0),
          strategy_(strategy),
          comparator_(comparator),
          globalVisitees_(std::make_shared<VerticalMap<VerticalInfo>>(&schema)),
          scope_(nullptr),
          schema_(&schema),
          launchPads(comparator_),
          launchPadIndex(&schema) {}

SearchSpace::SearchSpace(int id, DependencyStrategy& strategy, std::shared_ptr<VerticalMap<Vertical>> scope,
                         std::shared_ptr<VerticalMap<VerticalInfo>> globalVisitees, const RelationSchema& schema,
                         DependencyCandidateComparator comparator, int recursionDepth, double sampleBoost)
        : id(id),
          sampleBoost(sampleBoost),
          recursionDepth(recursionDepth),
          strategy_(strategy),
          comparator_(comparator),
          globalVisitees_(std::move(globalVisitees)),
          scope_(std::move(scope)),
          schema_(&schema),
          launchPads(comparator_),
          launchPadIndex(&schema) {}

void SearchSpace::addLaunchPad(const DependencyCandidate& launchPad) {
    launchPads.insert(launchPad);
    launchPadIndex.put(launchPad.vertical, launchPad);
}

// ---------------------------------------------------------------------------
// discover
// ---------------------------------------------------------------------------
void SearchSpace::discoverImpl(VerticalMap<VerticalInfo>* externalLocalVisitees) {
    VerticalMap<VerticalInfo>* localVisitees = externalLocalVisitees;
    std::unique_ptr<VerticalMap<VerticalInfo>> ownedLocal;
    while (!interruptFlag_) {
        auto launchPad = pollLaunchPad(localVisitees);
        if (!localVisitees) {
            ownedLocal = std::make_unique<VerticalMap<VerticalInfo>>(schema_);
            localVisitees = ownedLocal.get();
        }
        if (!launchPad.has_value()) break;
        bool isDependencyFound = ascend(*launchPad, *localVisitees);
        returnLaunchPad(*launchPad, !isDependencyFound);
    }
}

// ---------------------------------------------------------------------------
// pollLaunchPad / escapeLaunchPad / returnLaunchPad
// ---------------------------------------------------------------------------
std::optional<DependencyCandidate> SearchSpace::pollLaunchPad(VerticalMap<VerticalInfo>* localVisitees) {
    while (true) {
        if (launchPads.empty()) {
            if (deferredLaunchPads.empty()) return std::nullopt;
            for (const auto& d : deferredLaunchPads) launchPads.insert(d);
            deferredLaunchPads.clear();
        }
        auto it = launchPads.begin();
        DependencyCandidate launchPad = *it;
        launchPads.erase(it);
        launchPadIndex.remove(launchPad.vertical);

        // Subset-pruning.
        if (isImpliedByMinDep(launchPad.vertical, *globalVisitees_) ||
            (localVisitees && isImpliedByMinDep(launchPad.vertical, *localVisitees))) {
            launchPadIndex.remove(launchPad.vertical);
            continue;
        }

        // Superset-pruning.
        auto supersetEntries = globalVisitees_->getSupersetEntries(launchPad.vertical);
        if (localVisitees) {
            for (auto& e : localVisitees->getSupersetEntries(launchPad.vertical)) {
                if (e.second.isPruningSubsets()) supersetEntries.push_back(e);
            }
        }
        if (supersetEntries.empty()) return launchPad;

        std::vector<Vertical> pruningSupersets;
        pruningSupersets.reserve(supersetEntries.size());
        for (auto& e : supersetEntries) pruningSupersets.push_back(e.first);
        escapeLaunchPad(launchPad.vertical, pruningSupersets, localVisitees);
    }
}

void SearchSpace::escapeLaunchPad(const Vertical& launchPad, const std::vector<Vertical>& pruningSupersets,
                                  VerticalMap<VerticalInfo>* localVisitees) {
    std::vector<Vertical> invertedPruningSupersets;
    invertedPruningSupersets.reserve(pruningSupersets.size());
    for (const Vertical& ps : pruningSupersets) {
        invertedPruningSupersets.push_back(ps.invert().without(strategy_.getIrrelevantColumns()));
    }

    std::function<bool(const Vertical&)> pruning = [&](const Vertical& hittingSetCandidate) {
        if (scope_ && !scope_->getAnySupersetEntry(hittingSetCandidate).has_value()) return true;
        Vertical launchPadCandidate = launchPad.unionWith(hittingSetCandidate);
        if ((localVisitees && isImpliedByMinDep(launchPadCandidate, *localVisitees)) ||
            isImpliedByMinDep(launchPadCandidate, *globalVisitees_)) {
            return true;
        }
        if (launchPadIndex.getAnySubsetEntry(launchPadCandidate).has_value()) return true;
        return false;
    };

    std::vector<Vertical> hittingSet =
            schema_->calculateHittingSet(invertedPruningSupersets, &pruning, context_->profilingData);

    for (const Vertical& escaping : hittingSet) {
        Vertical escapedVertical = launchPad.unionWith(escaping);
        DependencyCandidate escapedLaunchPad = strategy_.createDependencyCandidate(escapedVertical);
        launchPads.insert(escapedLaunchPad);
        launchPadIndex.put(escapedLaunchPad.vertical, escapedLaunchPad);
    }
}

void SearchSpace::returnLaunchPad(const DependencyCandidate& launchPad, bool isDefer) {
    if (isDefer && context_->configuration.isDeferFailedLaunchPads) {
        deferredLaunchPads.push_back(launchPad);
    } else {
        launchPads.insert(launchPad);
    }
    launchPadIndex.put(launchPad.vertical, launchPad);
}

// ---------------------------------------------------------------------------
// ascend
// ---------------------------------------------------------------------------
bool SearchSpace::ascend(const DependencyCandidate& launchPad, VerticalMap<VerticalInfo>& localVisitees) {
    if (strategy_.shouldResample(launchPad.vertical, sampleBoost)) {
        context_->createFocusedSample(launchPad.vertical, sampleBoost);
    }

    DependencyCandidate traversalCandidate = launchPad;
    double error = std::numeric_limits<double>::quiet_NaN();

    while (true) {
        if (traversalCandidate.isExact()) {
            error = traversalCandidate.error.get();
            bool canBeDependency = error <= strategy_.maxDependencyError;
            localVisitees.put(traversalCandidate.vertical, VerticalInfo(canBeDependency, false, error));
            if (canBeDependency) break;
        } else {
            if (traversalCandidate.error.getMin() > strategy_.maxDependencyError) {
                error = std::numeric_limits<double>::quiet_NaN();
            } else {
                error = context_->configuration.isEstimateOnly
                                ? traversalCandidate.error.getMean()
                                : strategy_.calculateError(traversalCandidate.vertical);
                double errorDiff = error - traversalCandidate.error.getMean();
                context_->profilingData.errorRmse += errorDiff * errorDiff;
                context_->profilingData.errorRmseCounter++;
                context_->profilingData.ascendErrorCalculations++;
                localVisitees.put(traversalCandidate.vertical,
                                  VerticalInfo(error <= strategy_.maxDependencyError, false, error));
                if (error <= strategy_.maxDependencyError) break;
                if (strategy_.shouldResample(traversalCandidate.vertical, sampleBoost)) {
                    context_->createFocusedSample(traversalCandidate.vertical, sampleBoost);
                }
            }
        }

        // Check whether we can ascend in the first place.
        if (traversalCandidate.vertical.getArity() >=
            context_->getRelationData().getNumColumns() - strategy_.getNumIrrelevantColumns()) {
            break;
        }

        std::optional<DependencyCandidate> nextCandidate;
        for (const Column& extensionColumn : context_->getSchema().getColumns()) {
            if (traversalCandidate.vertical.columnIndices().test(extensionColumn.getIndex()) ||
                strategy_.isIrrelevantColumn(extensionColumn)) {
                continue;
            }
            Vertical extendedVertical = traversalCandidate.vertical.unionWith(extensionColumn.asVertical());
            if (scope_ && scope_->getSupersetEntries(extendedVertical).empty()) continue;
            if (isImpliedByMinDep(extendedVertical, *globalVisitees_)) continue;

            DependencyCandidate extendedCandidate = strategy_.createDependencyCandidate(extendedVertical);
            if (!nextCandidate || extendedCandidate.error.getMean() < nextCandidate->error.getMean()) {
                nextCandidate = extendedCandidate;
            }
        }

        if (nextCandidate) {
            traversalCandidate = *nextCandidate;
        } else {
            break;
        }
    }

    if (std::isnan(error)) {
        error = strategy_.calculateError(traversalCandidate.vertical);
        double errorDiff = error - traversalCandidate.error.getMean();
        context_->profilingData.errorRmse += errorDiff * errorDiff;
        context_->profilingData.errorRmseCounter++;
    }

    context_->profilingData.ascensionHeight +=
            traversalCandidate.vertical.getArity() - launchPad.vertical.getArity();
    context_->profilingData.numAscends++;

    if (error <= strategy_.maxDependencyError) {
        trickleDown(traversalCandidate.vertical, error, localVisitees);
        if (recursionDepth == 0) {
            globalVisitees_->put(traversalCandidate.vertical, VerticalInfo::forMinimalDependency());
        }
        return true;
    } else {
        if (recursionDepth == 0) {
            globalVisitees_->put(traversalCandidate.vertical, VerticalInfo::forMaximalNonDependency());
        } else {
            localVisitees.put(traversalCandidate.vertical, VerticalInfo::forNonDependency());
        }
        return false;
    }
}

// ---------------------------------------------------------------------------
// trickle down
// ---------------------------------------------------------------------------
void SearchSpace::trickleDown(const Vertical& mainPeak, double mainPeakError,
                              VerticalMap<VerticalInfo>& localVisitees) {
    std::unordered_set<Vertical, VerticalHash, VerticalEqual> maximalNonDeps;
    VerticalMap<VerticalInfo> allegedMinDeps(schema_);

    DependencyCandidateComparator arityCmp;
    arityCmp.mode = DependencyCandidateComparator::ARITY;
    std::priority_queue<DependencyCandidate, std::vector<DependencyCandidate>,
                        DependencyCandidateGreater>
            peaks(DependencyCandidateGreater{arityCmp});
    peaks.push(DependencyCandidate(mainPeak, ConfidenceInterval(mainPeakError), true));

    std::unordered_set<Vertical, VerticalHash, VerticalEqual> allegedNonDeps;

    while (!peaks.empty()) {
        DependencyCandidate peak = peaks.top();

        std::vector<Vertical> subsetDeps = getSubsetDeps(peak.vertical, allegedMinDeps);
        if (!subsetDeps.empty()) {
            peaks.pop();
            std::vector<Vertical> escapedPeakVerticals =
                    schema_->calculateHittingSet(subsetDeps, nullptr, context_->profilingData);
            for (Vertical& escaped : escapedPeakVerticals) {
                escaped = peak.vertical.without(escaped);
            }
            for (const Vertical& escapedPeakVertical : escapedPeakVerticals) {
                if (escapedPeakVertical.getArity() > 0 && !allegedNonDeps.count(escapedPeakVertical)) {
                    DependencyCandidate escapedPeak = strategy_.createDependencyCandidate(escapedPeakVertical);
                    if (escapedPeak.error.getMean() > strategy_.minNonDependencyError) {
                        allegedNonDeps.insert(escapedPeak.vertical);
                        continue;
                    }
                    if (isKnownNonDependency(escapedPeakVertical, localVisitees) ||
                        isKnownNonDependency(escapedPeakVertical, *globalVisitees_)) {
                        continue;
                    }
                    peaks.push(escapedPeak);
                }
            }
            continue;
        }

        std::optional<Vertical> allegedMinDep =
                trickleDownFrom(peak, allegedMinDeps, allegedNonDeps, localVisitees, sampleBoost);
        if (!allegedMinDep.has_value()) {
            peaks.pop();
        } else {
            context_->profilingData.trickleDepth += mainPeak.getArity() - allegedMinDep->getArity();
        }
    }

    // Register already-known-to-be-minimal dependencies.
    long long numUncertainMinDeps = 0;
    for (const auto& entry : allegedMinDeps.entrySet()) {
        const Vertical& allegedMinDep = entry.first;
        const VerticalInfo& info = entry.second;
        if (info.isExtremal && !globalVisitees_->containsKey(allegedMinDep)) {
            globalVisitees_->put(allegedMinDep, info);
            strategy_.registerDependency(allegedMinDep, info.error);
        }
        if (!info.isExtremal) numUncertainMinDeps++;
    }
    (void) numUncertainMinDeps;

    // Determine the corresponding maximal non-dependencies.
    std::vector<Vertical> allegedMaxNonDeps;
    {
        std::vector<Vertical> minDepKeys;
        for (const auto& entry : allegedMinDeps.entrySet()) minDepKeys.push_back(entry.first);
        std::vector<Vertical> hittingSet =
                schema_->calculateHittingSet(minDepKeys, nullptr, context_->profilingData);
        for (const Vertical& leaveOut : hittingSet) {
            allegedMaxNonDeps.push_back(leaveOut.invert(mainPeak));
        }
    }

    // Validate the alleged maximal non-dependencies.
    for (const Vertical& allegedMaxNonDep : allegedMaxNonDeps) {
        if (allegedMaxNonDep.getArity() == 0) continue;
        if (maximalNonDeps.count(allegedMaxNonDep) ||
            isKnownNonDependency(allegedMaxNonDep, localVisitees) ||
            isKnownNonDependency(allegedMaxNonDep, *globalVisitees_)) {
            continue;
        }
        double error = context_->configuration.isEstimateOnly
                               ? strategy_.createDependencyCandidate(allegedMaxNonDep).error.getMean()
                               : strategy_.calculateError(allegedMaxNonDep);
        context_->profilingData.verifyErrorCalculations++;
        bool isNonDep = error > strategy_.minNonDependencyError;
        if (isNonDep) {
            maximalNonDeps.insert(allegedMaxNonDep);
            localVisitees.put(allegedMaxNonDep, VerticalInfo::forNonDependency());
        } else {
            peaks.push(DependencyCandidate(allegedMaxNonDep, ConfidenceInterval(error), true));
        }
    }

    if (peaks.empty()) {
        for (const auto& entry : allegedMinDeps.entrySet()) {
            const Vertical& allegedMinDep = entry.first;
            const VerticalInfo& info = entry.second;
            if (!info.isExtremal && !globalVisitees_->containsKey(allegedMinDep)) {
                globalVisitees_->put(allegedMinDep, VerticalInfo(info.isDependency, true, info.error));
                strategy_.registerDependency(allegedMinDep, info.error);
            }
        }
    } else {
        context_->profilingData.mispredictions++;

        auto newScope = std::make_shared<VerticalMap<Vertical>>(schema_);
        std::priority_queue<DependencyCandidate, std::vector<DependencyCandidate>,
                            DependencyCandidateGreater>
                peakCopy = peaks;
        while (!peakCopy.empty()) {
            const DependencyCandidate& peak = peakCopy.top();
            newScope->put(peak.vertical, peak.vertical);
            peakCopy.pop();
        }

        SearchSpace nestedSearchSpace(-1, strategy_, newScope, globalVisitees_, *schema_, comparator_,
                                      recursionDepth + 1, sampleBoost * context_->configuration.sampleBooster);
        nestedSearchSpace.setContext(context_);

        std::unordered_set<int> scopeColumnIndices;
        for (const Vertical& vertical : newScope->keySet()) {
            for (int idx = vertical.columnIndices().nextSetBit(0); idx != -1;
                 idx = vertical.columnIndices().nextSetBit(idx + 1)) {
                scopeColumnIndices.insert(idx);
            }
        }
        std::vector<int> sortedIndices(scopeColumnIndices.begin(), scopeColumnIndices.end());
        std::sort(sortedIndices.begin(), sortedIndices.end());
        for (int idx : sortedIndices) {
            nestedSearchSpace.addLaunchPad(strategy_.createDependencyCandidate(context_->getSchema().getColumn(idx).asVertical()));
        }

        nestedSearchSpace.discoverImpl(&localVisitees);

        // Verify whether the alleged minimal dependencies (outside the scope) are minimal all along.
        for (const auto& entry : allegedMinDeps.entrySet()) {
            const Vertical& allegedMinDep = entry.first;
            const VerticalInfo& info = entry.second;
            if (!isImpliedByMinDep(allegedMinDep, *globalVisitees_)) {
                globalVisitees_->put(allegedMinDep, VerticalInfo(info.isDependency, true, info.error));
                strategy_.registerDependency(allegedMinDep, info.error);
            }
        }
    }

    context_->profilingData.numTrickleDowns++;
}

std::optional<Vertical> SearchSpace::trickleDownFrom(
        const DependencyCandidate& minDepCandidateIn, VerticalMap<VerticalInfo>& allegedMinDeps,
        std::unordered_set<Vertical, VerticalHash, VerticalEqual>& allegedNonDeps,
        VerticalMap<VerticalInfo>& localVisitees, double boostFactor) {

    DependencyCandidate minDepCandidate = minDepCandidateIn;
    bool areAllParentsKnownNonDeps = true;

    if (minDepCandidate.vertical.getArity() > 1) {
        DependencyCandidateComparator minErrorCmp;
        minErrorCmp.mode = DependencyCandidateComparator::MIN_ERROR;
        std::priority_queue<DependencyCandidate, std::vector<DependencyCandidate>,
                            DependencyCandidateGreater>
                parentCandidates(DependencyCandidateGreater{minErrorCmp});

        for (const Vertical& parentVertical : minDepCandidate.vertical.getParents()) {
            if (isKnownNonDependency(parentVertical, localVisitees) ||
                isKnownNonDependency(parentVertical, *globalVisitees_)) {
                continue;
            }
            if (allegedNonDeps.count(parentVertical)) {
                areAllParentsKnownNonDeps = false;
                continue;
            }
            parentCandidates.push(strategy_.createDependencyCandidate(parentVertical));
        }

        while (!parentCandidates.empty()) {
            DependencyCandidate parentCandidate = parentCandidates.top();
            parentCandidates.pop();
            if (parentCandidate.error.getMin() > strategy_.minNonDependencyError) {
                while (true) {
                    if (parentCandidate.isExact()) {
                        localVisitees.put(parentCandidate.vertical, VerticalInfo::forNonDependency());
                    } else {
                        allegedNonDeps.insert(parentCandidate.vertical);
                        areAllParentsKnownNonDeps = false;
                    }
                    if (parentCandidates.empty()) break;
                    parentCandidate = parentCandidates.top();
                    parentCandidates.pop();
                }
                break;
            }

            std::optional<Vertical> allegedMinDep = trickleDownFrom(parentCandidate, allegedMinDeps,
                                                                    allegedNonDeps, localVisitees, boostFactor);
            if (allegedMinDep.has_value()) return allegedMinDep;

            if (!minDepCandidate.isExact()) {
                double error = strategy_.calculateError(minDepCandidate.vertical);
                context_->profilingData.trickleErrorCalculations++;
                minDepCandidate = DependencyCandidate(minDepCandidate.vertical,
                                                      ConfidenceInterval(error), true);
                if (error > strategy_.minNonDependencyError) break;
            }
        }
    }

    double candidateError = minDepCandidate.isExact()
                                    ? minDepCandidate.error.get()
                                    : strategy_.calculateError(minDepCandidate.vertical);
    double errorDiff = candidateError - minDepCandidate.error.getMean();
    context_->profilingData.errorRmse += errorDiff * errorDiff;
    context_->profilingData.errorRmseCounter++;
    if (!minDepCandidate.isExact()) context_->profilingData.trickleErrorCalculations++;

    if (candidateError <= strategy_.maxDependencyError) {
        allegedMinDeps.removeSupersetEntries(minDepCandidate.vertical);
        allegedMinDeps.put(minDepCandidate.vertical,
                           VerticalInfo(true, areAllParentsKnownNonDeps, candidateError));
        if (areAllParentsKnownNonDeps && context_->configuration.isCheckEstimates) {
            requireMinimalDependency(minDepCandidate.vertical);
        }
        return minDepCandidate.vertical;
    } else {
        localVisitees.put(minDepCandidate.vertical, VerticalInfo::forNonDependency());
        if (strategy_.shouldResample(minDepCandidate.vertical, boostFactor)) {
            context_->createFocusedSample(minDepCandidate.vertical, boostFactor);
        }
        return std::nullopt;
    }
}

// ---------------------------------------------------------------------------
// pruning helpers
// ---------------------------------------------------------------------------
bool SearchSpace::isImpliedByMinDep(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees) {
    return visitees
            .getAnySubsetEntry(vertical, [](const Vertical&, const VerticalInfo& info) {
                return info.isDependency && info.isExtremal;
            })
            .has_value();
}

bool SearchSpace::isKnownNonDependency(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees) {
    return visitees
            .getAnySupersetEntry(vertical, [](const Vertical&, const VerticalInfo& info) {
                return !info.isDependency;
            })
            .has_value();
}

std::vector<Vertical> SearchSpace::getSubsetDeps(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees) {
    std::vector<Vertical> out;
    for (const auto& entry : visitees.getSubsetEntries(vertical)) {
        if (entry.second.isDependency) out.push_back(entry.first);
    }
    return out;
}

void SearchSpace::requireMinimalDependency(const Vertical& minDependency) {
    double error = strategy_.calculateError(minDependency);
    if (error > strategy_.maxDependencyError) {
        throw std::runtime_error(strategy_.format(minDependency) +
                                 " should be a minimal dependency but has a larger error.");
    }
    if (minDependency.getArity() > 1) {
        for (const Vertical& parent : minDependency.getParents()) {
            double parentError = strategy_.calculateError(parent);
            if (parentError <= strategy_.minNonDependencyError) {
                throw std::runtime_error(strategy_.format(minDependency) +
                                         " should be minimal but its parent has a small error.");
            }
        }
    }
}

} // namespace pyro
