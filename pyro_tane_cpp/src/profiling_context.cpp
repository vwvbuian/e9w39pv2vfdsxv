#include "pyro/profiling_context.hpp"

#include <chrono>

namespace pyro {

ProfilingContext::ProfilingContext(const Config& config,
                                   const ColumnLayoutRelationData& relationData,
                                   std::function<void(const PartialFD&)> fdConsumer,
                                   std::function<void(const PartialKey&)> uccConsumer)
        : configuration(config),
          pliCache(relationData),
          agreeSetSamples(&relationData.getSchema()),
          relationData(relationData),
          fdConsumer(std::move(fdConsumer)),
          uccConsumer(std::move(uccConsumer)) {
    if (configuration.seed.has_value()) {
        random.seed(*configuration.seed);
    } else {
        random.seed(std::random_device{}());
    }

    if (configuration.sampleSize > 0) {
        for (const Column& column : relationData.getSchema().getColumns()) {
            createFocusedSample(column.asVertical(), 1.0);
        }
    }
}

std::shared_ptr<AgreeSetSample> ProfilingContext::getAgreeSetSample(const Vertical& focus) {
    if (!hasAgreeSetSamples()) return nullptr;
    auto entries = agreeSetSamples.getSubsetEntries(focus);
    std::shared_ptr<AgreeSetSample> best;
    for (auto& entry : entries) {
        if (!best || entry.second->getSamplingRatio() > best->getSamplingRatio()) {
            best = entry.second;
        }
    }
    return best;
}

std::shared_ptr<AgreeSetSample> ProfilingContext::createFocusedSample(const Vertical& focus, double boostFactor) {
    auto pli = pliCache.getOrCreateFor(focus, *this);
    long long sampleSize = static_cast<long long>(configuration.sampleSize * boostFactor);
    auto sample = ListAgreeSetSample::createFocusedFor(relationData, focus, pli, sampleSize, random);
    agreeSetSamples.put(focus, sample);
    profilingData.numSamplings++;
    return sample;
}

void ProfilingContext::registerFd(const Vertical& lhs, const Column* rhs, double error, double score) {
    if (fdConsumer) {
        PartialFD fd(lhs, rhs, error, score);
        fdConsumer(fd);
    }
}

void ProfilingContext::registerUcc(const Vertical& vertical, double error, double score) {
    if (uccConsumer) {
        PartialKey key(vertical, error, score);
        uccConsumer(key);
    }
}

void ProfilingContext::checkMemory() {
    long long budget = configuration.memoryBudgetMb * 1024LL * 1024LL;
    if (budget <= 0) return;

    // Throttle: only inspect the live cache size every 1024 calls.
    if ((++memoryCheckCounter & 1023) != 0) return;

    // Trigger on the live cache bytes (not RSS): unlike the Java watchdog, whose heap usage drops
    // after GC, the C++ allocator may retain freed memory so RSS does not decrease. Measuring the
    // live bytes directly gives the same "shrink once per regrowth cycle" behavior as Java.
    if (pliCache.estimateBytes() > static_cast<long long>(0.85 * budget)) {
        pliCache.shrink(0.5);
        agreeSetSamples.shrink(0.5);
    }
}

} // namespace pyro
