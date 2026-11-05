#pragma once

#include <cstdint>

namespace pyro {

/**
 * Plain performance counters, replacing the Java
 * {@code ProfilingContext.ProfilingData} (minus the per-search-space map).
 */
struct ProfilingData {
    // Phase timings (milliseconds).
    double initializationMillis = 0;
    double operationMillis = 0;
    double launchpadMillis = 0;
    double ascendMillis = 0;
    double trickleDownMillis = 0;
    double recursionMillis = 0;

    long long numAscends = 0;
    long long numTrickleDowns = 0;

    // Operation timings (nanoseconds).
    long long hittingSetNanos = 0;
    long long hittingSetPruningNanos = 0;
    long long errorCalculationNanos = 0;
    long long samplingNanos = 0;
    long long errorEstimationNanos = 0;

    long long numHittingSets = 0;
    long long numErrorCalculations = 0;
    long long numSamplings = 0;
    long long numErrorEstimations = 0;

    long long numDependencies = 0;
    long long dependencyArity = 0;
    long long ascensionHeight = 0;
    long long trickleDepth = 0;
    long long mispredictions = 0;
    double errorRmse = 0;
    long long errorRmseCounter = 0;
    long long ascendErrorCalculations = 0;
    long long trickleErrorCalculations = 0;
    long long verifyErrorCalculations = 0;
};

} // namespace pyro
