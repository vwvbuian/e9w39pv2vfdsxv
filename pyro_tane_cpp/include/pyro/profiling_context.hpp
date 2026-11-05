#pragma once

#include "pyro/config.hpp"
#include "pyro/model.hpp"
#include "pyro/pli.hpp"
#include "pyro/profiling_data.hpp"
#include "pyro/sample.hpp"
#include "pyro/vertical_map.hpp"

#include <functional>
#include <memory>
#include <random>

namespace pyro {

/**
 * Holds the data structures shared by all search spaces during a profiling run.
 *
 * Port of de.hpi.isg.pyro.core.ProfilingContext, reduced to a single-threaded context.
 */
class ProfilingContext {
public:
    Config configuration;
    PLICache pliCache;
    VerticalMap<std::shared_ptr<AgreeSetSample>> agreeSetSamples;
    const ColumnLayoutRelationData& relationData;
    std::mt19937 random;
    ProfilingData profilingData;

    std::function<void(const PartialFD&)> fdConsumer;
    std::function<void(const PartialKey&)> uccConsumer;

    ProfilingContext(const Config& config,
                     const ColumnLayoutRelationData& relationData,
                     std::function<void(const PartialFD&)> fdConsumer,
                     std::function<void(const PartialKey&)> uccConsumer);

    bool hasAgreeSetSamples() const { return configuration.sampleSize > 0; }

    std::shared_ptr<AgreeSetSample> getAgreeSetSample(const Vertical& focus);
    std::shared_ptr<AgreeSetSample> createFocusedSample(const Vertical& focus, double boostFactor);

    const ColumnLayoutRelationData& getRelationData() const { return relationData; }
    const RelationSchema& getSchema() const { return relationData.getSchema(); }

    /** FD scoring is not ported; always returns NaN (as with fdScoreMeasure="none"). */
    double rateFdScore(const Vertical& lhs, const Column& rhs) {
        (void) lhs;
        (void) rhs;
        return std::numeric_limits<double>::quiet_NaN();
    }

    void registerFd(const Vertical& lhs, const Column* rhs, double error, double score);
    void registerUcc(const Vertical& vertical, double error, double score);

    std::mt19937& randomEngine() { return random; }

    /**
     * Shrink the PLI cache and the agree-set sample cache when the resident set exceeds 85%
     * of {@code Config::memoryBudgetMb} (mirroring the Java {@code MemoryWatchdog}).
     */
    void checkMemory();

private:
    long long memoryCheckCounter = 0;
};

} // namespace pyro
