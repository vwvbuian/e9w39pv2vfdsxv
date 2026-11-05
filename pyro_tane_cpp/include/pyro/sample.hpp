#pragma once

#include "pyro/model.hpp"
#include "pyro/pli.hpp"

#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <vector>

namespace pyro {

// ---------------------------------------------------------------------------
// ConfidenceInterval
// ---------------------------------------------------------------------------
class ConfidenceInterval {
public:
    ConfidenceInterval() : min_(0), mean_(0), max_(0) {}
    explicit ConfidenceInterval(double value) : min_(value), mean_(value), max_(value) {}
    ConfidenceInterval(double min, double mean, double max) : min_(min), mean_(mean), max_(max) {
        if (!(min <= mean) || !(mean <= max)) {
            throw std::invalid_argument("Illegal interval bounds");
        }
    }

    double getMin() const { return min_; }
    double getMax() const { return max_; }
    /** NB: like the Java original, this returns the midpoint of the bounds. */
    double getMean() const { return (min_ + max_) / 2.0; }
    double get() const { return mean_; }

    ConfidenceInterval multiply(double scalar) const {
        return ConfidenceInterval(min_ * scalar, mean_ * scalar, max_ * scalar);
    }
    bool isPoint() const { return min_ == max_; }

    std::string toString() const {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "(%.3f, %.3f)", min_, max_);
        return buf;
    }

private:
    double min_, mean_, max_;
};

// ---------------------------------------------------------------------------
// AgreeSetSample
// ---------------------------------------------------------------------------
class AgreeSetSample {
public:
    virtual ~AgreeSetSample() = default;

    virtual long long getNumAgreeSupersets(const Vertical& agreement) const = 0;
    virtual long long getNumAgreeSupersets(const Vertical& agreement, const Vertical& disagreement) const = 0;

    virtual std::pair<long long, long long> getNumAgreeSupersetsExt(const Vertical& agreement,
                                                                    const Vertical& disagreement) const {
        return {getNumAgreeSupersets(agreement), getNumAgreeSupersets(agreement, disagreement)};
    }

    double estimateAgreements(const Vertical& agreement) const;
    ConfidenceInterval estimateAgreements(const Vertical& agreement, double confidence) const;
    double estimateMixed(const Vertical& agreement, const Vertical& disagreement) const;
    ConfidenceInterval estimateMixed(const Vertical& agreement, const Vertical& disagreement, double confidence) const;
    double estimateConditionalDisagreements(const Vertical& agreement, const Vertical& disagreement) const;
    ConfidenceInterval estimateConditionalDisagreements(const Vertical& agreement, const Vertical& disagreement,
                                                        double confidence) const;

    bool isExact() const { return populationSize_ == sampleSize_; }
    double getSamplingRatio() const {
        return populationSize_ == 0 ? 0.0 : static_cast<double>(sampleSize_) / populationSize_;
    }
    double getFocusSelectivity() const {
        long long pairs = relationData_->getNumTuplePairs();
        return pairs == 0 ? 0.0 : static_cast<double>(populationSize_) / pairs;
    }
    const Vertical& getFocus() const { return focus_; }
    long long getPopulationSize() const { return populationSize_; }
    long long getSampleSize() const { return sampleSize_; }

protected:
    AgreeSetSample(const ColumnLayoutRelationData& relationData, Vertical focus, long long sampleSize,
                   long long populationSize)
            : relationData_(&relationData), focus_(std::move(focus)), sampleSize_(sampleSize),
              populationSize_(populationSize) {}

    const ColumnLayoutRelationData* relationData_;
    Vertical focus_;
    long long sampleSize_;
    long long populationSize_;

private:
    double observationsToRelationRatio(double numObservations) const {
        if (sampleSize_ == 0) return 0;
        return ratioToRelationRatio(numObservations / static_cast<double>(sampleSize_));
    }
    double ratioToRelationRatio(double ratio) const {
        long long pairs = relationData_->getNumTuplePairs();
        return pairs == 0 ? 0.0 : ratio * static_cast<double>(populationSize_) / static_cast<double>(pairs);
    }
};

// ---------------------------------------------------------------------------
// ListAgreeSetSample: stores distinct agree sets with their frequencies.
// ---------------------------------------------------------------------------
class ListAgreeSetSample : public AgreeSetSample {
public:
    static std::shared_ptr<ListAgreeSetSample> createFocusedFor(const ColumnLayoutRelationData& relation,
                                                                const Vertical& restrictionVertical,
                                                                const std::shared_ptr<PositionListIndex>& restrictionPli,
                                                                long long sampleSize,
                                                                std::mt19937& random);

    long long getNumAgreeSupersets(const Vertical& agreement) const override;
    long long getNumAgreeSupersets(const Vertical& agreement, const Vertical& disagreement) const override;
    std::pair<long long, long long> getNumAgreeSupersetsExt(const Vertical& agreement,
                                                            const Vertical& disagreement) const override;

private:
    struct Entry {
        BitSet agreeSet;
        long long count;
    };

    ListAgreeSetSample(const ColumnLayoutRelationData& relation, Vertical focus, long long sampleSize,
                       long long populationSize, std::vector<Entry> entries)
            : AgreeSetSample(relation, std::move(focus), sampleSize, populationSize), entries_(std::move(entries)) {}

    std::vector<Entry> entries_;
};

/** Inverse standard normal CDF (Acklam's algorithm). */
double normalInverseCdf(double p);

} // namespace pyro
