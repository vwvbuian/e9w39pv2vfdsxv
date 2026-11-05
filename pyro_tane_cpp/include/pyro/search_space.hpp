#pragma once

#include "pyro/model.hpp"
#include "pyro/profiling_context.hpp"
#include "pyro/strategy.hpp"
#include "pyro/vertical_map.hpp"

#include <list>
#include <memory>
#include <optional>
#include <queue>
#include <set>
#include <unordered_set>
#include <vector>

namespace pyro {

/**
 * Pyro's search space and traversal logic.
 *
 * Port of de.hpi.isg.pyro.core.SearchSpace, single-threaded.
 */
class SearchSpace {
public:
    int id;
    bool isInitialized = false;
    double sampleBoost;
    int recursionDepth;
    bool isAscendRandomly = false;

    // ----- top-level constructor -----
    SearchSpace(int id, DependencyStrategy& strategy, const RelationSchema& schema,
                DependencyCandidateComparator comparator);

    // ----- nested constructor -----
    SearchSpace(int id, DependencyStrategy& strategy, std::shared_ptr<VerticalMap<Vertical>> scope,
                std::shared_ptr<VerticalMap<VerticalInfo>> globalVisitees, const RelationSchema& schema,
                DependencyCandidateComparator comparator, int recursionDepth, double sampleBoost);

    void setContext(ProfilingContext* context) {
        context_ = context;
        strategy_.context = context;
    }
    ProfilingContext* getContext() const { return context_; }

    void ensureInitialized() { strategy_.ensureInitialized(*this); }
    void discover() { discoverImpl(nullptr); }

    void addLaunchPad(const DependencyCandidate& launchPad);
    bool hasLaunchpads() const { return !launchPads.empty(); }

    std::string toString() const {
        return "SearchSpace[" + std::to_string(id) + ", " + strategy_.toString() + "]";
    }

private:
    void discoverImpl(VerticalMap<VerticalInfo>* externalLocalVisitees);
    std::optional<DependencyCandidate> pollLaunchPad(VerticalMap<VerticalInfo>* localVisitees);
    void escapeLaunchPad(const Vertical& launchPad, const std::vector<Vertical>& pruningSupersets,
                         VerticalMap<VerticalInfo>* localVisitees);
    void returnLaunchPad(const DependencyCandidate& launchPad, bool isDefer);
    bool ascend(const DependencyCandidate& launchPad, VerticalMap<VerticalInfo>& localVisitees);
    void trickleDown(const Vertical& mainPeak, double mainPeakError, VerticalMap<VerticalInfo>& localVisitees);
    std::optional<Vertical> trickleDownFrom(const DependencyCandidate& minDepCandidate,
                                            VerticalMap<VerticalInfo>& allegedMinDeps,
                                            std::unordered_set<Vertical, VerticalHash, VerticalEqual>& allegedNonDeps,
                                            VerticalMap<VerticalInfo>& localVisitees, double boostFactor);

    bool isImpliedByMinDep(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees);
    static bool isKnownNonDependency(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees);
    static std::vector<Vertical> getSubsetDeps(const Vertical& vertical, VerticalMap<VerticalInfo>& visitees);
    void requireMinimalDependency(const Vertical& minDependency);

    DependencyStrategy& strategy_;
    DependencyCandidateComparator comparator_;
    std::shared_ptr<VerticalMap<VerticalInfo>> globalVisitees_;
    std::shared_ptr<VerticalMap<Vertical>> scope_; // null at top level
    const RelationSchema* schema_;

    std::set<DependencyCandidate, DependencyCandidateComparator> launchPads;
    VerticalMap<DependencyCandidate> launchPadIndex;
    std::list<DependencyCandidate> deferredLaunchPads;

    ProfilingContext* context_ = nullptr;
    bool interruptFlag_ = false;
};

} // namespace pyro
