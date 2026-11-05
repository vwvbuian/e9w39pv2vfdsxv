#pragma once

#include <limits>
#include <optional>
#include <string>

namespace pyro {

/**
 * Configuration of the Pyro algorithm.
 *
 * Merges the fields of the Java {@code AbstractPFDConfiguration} and {@code Configuration}
 * classes that are relevant to dependency discovery.  Metanome/Metacrate-specific fields
 * have been dropped.
 */
struct Config {
    // ------------------------------------------------------------------
    // General pruning rules
    // ------------------------------------------------------------------
    int maxArity = -1;

    // ------------------------------------------------------------------
    // FD settings
    // ------------------------------------------------------------------
    bool isFindFds = true;
    double maxFdError = 0.01;
    std::string fdErrorMeasure = "g1prime";

    // ------------------------------------------------------------------
    // Key / UCC settings
    // ------------------------------------------------------------------
    bool isFindKeys = true;
    double maxUccError = 0.01;
    std::string uccErrorMeasure = "g1prime";

    // ------------------------------------------------------------------
    // Miscellaneous
    // ------------------------------------------------------------------
    bool isNullEqualNull = true;
    int maxCols = -1;
    long long maxRows = -1;
    char delimiter = '\0';

    // ------------------------------------------------------------------
    // Pyro-specific: error settings
    // ------------------------------------------------------------------
    double errorDev = 0.0;
    bool isEstimateOnly = false;

    // ------------------------------------------------------------------
    // Pyro-specific: traversal settings
    // ------------------------------------------------------------------
    int parallelism = 0;
    int maxThreadsPerSearchSpace = -1;
    bool isDeferFailedLaunchPads = true;
    std::string launchpadOrder = "error";

    // ------------------------------------------------------------------
    // Pyro-specific: sampling settings
    // ------------------------------------------------------------------
    int sampleSize = 1000;
    double sampleBooster = 10.0;
    std::optional<unsigned int> seed;
    double estimateConfidence = std::numeric_limits<double>::quiet_NaN();
    int randomAscendThreads = 2;

    // ------------------------------------------------------------------
    // Pyro-specific: cache settings
    // ------------------------------------------------------------------
    double cachingProbability = 0.5;
    int naryIntersectionSize = 4;

    /**
     * Memory budget in MB. When the resident set exceeds 85% of this budget, the PLI cache
     * and the agree-set sample cache are shrunk to 50% (mirroring the Java MemoryWatchdog).
     * Set to 0 (the default) to disable the watchdog and run without a memory cap.
     */
    long long memoryBudgetMb = 0;

    // ------------------------------------------------------------------
    // Pyro-specific: miscellaneous
    // ------------------------------------------------------------------
    bool isCheckEstimates = false;
    bool isInitialPause = false;
    std::string fdScoreMeasure = "none";
};

} // namespace pyro
