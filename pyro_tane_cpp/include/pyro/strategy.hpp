#pragma once

#include "pyro/model.hpp"
#include "pyro/pli.hpp"
#include "pyro/sample.hpp"
#include "pyro/vertical_map.hpp"

#include <memory>
#include <unordered_map>
#include <string>

namespace pyro {

class ProfilingContext;
class SearchSpace;

// ---------------------------------------------------------------------------
// DependencyCandidate
// ---------------------------------------------------------------------------
class DependencyCandidate {
public:
    Vertical vertical;
    ConfidenceInterval error;
    bool exactFlag;

    DependencyCandidate(Vertical vertical, ConfidenceInterval error, bool isExact)
            : vertical(std::move(vertical)), error(std::move(error)), exactFlag(isExact) {}

    bool isExact() const { return exactFlag && error.isPoint(); }
    std::string toString() const;
};

/** Orders dependency candidates according to one of Pyro's comparators. */
struct DependencyCandidateComparator {
    enum Mode {
        FULL_ERROR_ARITY,  // error mean asc, arity desc, lex   (compareTo)
        FULL_ARITY_ERROR,  // error mean asc, arity asc, lex
        ARITY,             // arity asc, error mean asc
        MEAN_ERROR,        // error mean asc, arity asc, lex
        MIN_ERROR          // error min asc, arity asc, lex
    };
    Mode mode = FULL_ERROR_ARITY;
    bool operator()(const DependencyCandidate& a, const DependencyCandidate& b) const;
};

/** Adapter that turns an ascending comparator into a std::priority_queue "greater". */
struct DependencyCandidateGreater {
    DependencyCandidateComparator cmp;
    bool operator()(const DependencyCandidate& a, const DependencyCandidate& b) const { return cmp(b, a); }
};

// ---------------------------------------------------------------------------
// VerticalInfo
// ---------------------------------------------------------------------------
struct VerticalInfo {
    bool isDependency = false;
    bool isExtremal = false;
    double error = std::numeric_limits<double>::quiet_NaN();

    VerticalInfo() = default;
    VerticalInfo(bool isDependency, bool isExtremal) : isDependency(isDependency), isExtremal(isExtremal) {}
    VerticalInfo(bool isDependency, bool isExtremal, double error)
            : isDependency(isDependency), isExtremal(isExtremal), error(error) {}

    static VerticalInfo forDependency() { return VerticalInfo(true, false); }
    static VerticalInfo forMinimalDependency() { return VerticalInfo(true, true); }
    static VerticalInfo forNonDependency() { return VerticalInfo(false, false); }
    static VerticalInfo forMaximalNonDependency() { return VerticalInfo(false, true); }

    bool isPruningSupersets() const { return isDependency || isExtremal; }
    bool isPruningSubsets() const { return !isDependency || isExtremal; }

    std::string toString() const {
        if (isDependency) return isExtremal ? "minimal dependency" : "dependency";
        return isExtremal ? "maximal non-dependency" : "non-dependency";
    }
};

// ---------------------------------------------------------------------------
// DependencyStrategy
// ---------------------------------------------------------------------------
class DependencyStrategy {
public:
    double maxDependencyError;
    double minNonDependencyError;
    ProfilingContext* context = nullptr;

    virtual ~DependencyStrategy() = default;

    virtual void ensureInitialized(SearchSpace& searchSpace) = 0;
    virtual DependencyCandidate createDependencyCandidate(const Vertical& candidate) = 0;
    virtual double calculateError(const Vertical& candidate) = 0;
    virtual std::string format(const Vertical& vertical) = 0;
    virtual std::string toString() const = 0;
    virtual void registerDependency(const Vertical& vertical, double error) = 0;

    bool shouldResample(const Vertical& vertical, double boostFactor);

    virtual bool isIrrelevantColumn(int columnIndex) const = 0;
    bool isIrrelevantColumn(const Column& column) const { return isIrrelevantColumn(column.getIndex()); }
    virtual int getNumIrrelevantColumns() const = 0;
    virtual Vertical getIrrelevantColumns() const = 0;

protected:
    DependencyStrategy(double maxError, double deviation)
            : maxDependencyError(maxError + deviation), minNonDependencyError(maxError - deviation) {}
};

// ---------------------------------------------------------------------------
// FdG1Strategy
// ---------------------------------------------------------------------------
class FdG1Strategy : public DependencyStrategy {
public:
    FdG1Strategy(const Column* rhs, double maxError, double deviation)
            : DependencyStrategy(maxError, deviation), rhs_(rhs) {}

    void ensureInitialized(SearchSpace& searchSpace) override;
    DependencyCandidate createDependencyCandidate(const Vertical& candidate) override;
    double calculateError(const Vertical& lhs) override;
    std::string format(const Vertical& vertical) override;
    void registerDependency(const Vertical& vertical, double error) override;
    bool isIrrelevantColumn(int columnIndex) const override { return rhs_->getIndex() == columnIndex; }
    int getNumIrrelevantColumns() const override { return 1; }
    Vertical getIrrelevantColumns() const override { return rhs_->asVertical(); }
    const Column* rhs() const { return rhs_; }
    std::string toString() const;

private:
    double calculateG1FromPli(const PositionListIndex& lhsPli);
    double calculateG1(double numViolatingTuplePairs) const;
    ConfidenceInterval calculateG1(const ConfidenceInterval& numViolations) const;

    const Column* rhs_;
    std::unordered_map<int, int> valueCounts_;  // reused across clusters, like Java
};

// ---------------------------------------------------------------------------
// KeyG1Strategy
// ---------------------------------------------------------------------------
class KeyG1Strategy : public DependencyStrategy {
public:
    KeyG1Strategy(double maxError, double deviation) : DependencyStrategy(maxError, deviation) {}

    void ensureInitialized(SearchSpace& searchSpace) override;
    DependencyCandidate createDependencyCandidate(const Vertical& candidate) override;
    double calculateError(const Vertical& keyCandidate) override;
    std::string format(const Vertical& vertical) override;
    void registerDependency(const Vertical& vertical, double error) override;
    bool isIrrelevantColumn(int) const override { return false; }
    int getNumIrrelevantColumns() const override { return 0; }
    Vertical getIrrelevantColumns() const override;
    std::string toString() const;

private:
    double calculateKeyError(const PositionListIndex& pli) const;
    double calculateKeyError(double numEqualityPairs) const;
    ConfidenceInterval calculateKeyError(const ConfidenceInterval& estimatedEqualityPairs) const;
};

} // namespace pyro
