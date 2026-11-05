#include "pyro/config.hpp"
#include "pyro/model.hpp"
#include "pyro/profiling_context.hpp"
#include "pyro/search_space.hpp"
#include "pyro/strategy.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace pyro;

namespace {

void printUsage(const char* prog) {
    std::cout <<
            "Usage: " << prog << " --input <file.csv> [options]\n"
            "\n"
            "Discovers approximate functional dependencies (AFDs) and approximate unique\n"
            "column combinations (AUCCs) with the Pyro algorithm.\n"
            "\n"
            "Input/output:\n"
            "  -i, --input <file>            CSV/TSV file to profile (required)\n"
            "      --delimiter <char>        Field delimiter (auto-detected otherwise)\n"
            "      --max-cols <n>            Profile at most n columns (default: all)\n"
            "      --max-rows <n>            Profile at most n rows (default: all)\n"
            "      --null-equal-null         Treat two NULLs as equal (default)\n"
            "      --no-null-equal-null      Treat two NULLs as distinct\n"
            "      --has-header              First line is a header row (default, matches Java)\n"
            "      --no-header               First line is data (no header)\n"
            "\n"
            "Dependency types and error thresholds:\n"
            "      --no-fds                  Do not discover FDs\n"
            "      --no-keys                 Do not discover UCCs\n"
            "      --max-fd-error <e>        Maximum FD error (default: 0.01)\n"
            "      --max-ucc-error <e>       Maximum UCC error (default: 0.01)\n"
            "      --error-dev <d>           Error deviation around the thresholds (default: 0)\n"
            "      --estimate-only           Skip exact error calculations\n"
            "\n"
            "Sampling and search:\n"
            "      --sample-size <n>         Initial agree-set sample size (default: 1000)\n"
            "      --sample-booster <f>      Sample boost in nested search spaces (default: 10)\n"
            "      --seed <n>                Random seed\n"
            "      --estimate-confidence <c> Confidence level for error estimates\n"
            "      --launchpad-order <o>     'error' (default) or 'arity'\n"
            "      --no-defer-launchpads     Do not defer unsuccessful launchpads\n"
            "      --nary-intersection-size <n>  PLIs per n-ary intersection (default: 4)\n"
            "      --caching-probability <p> Probability to cache a calculated PLI (default: 0.5)\n"
            "      --memory-budget-mb <mb>  Shrink caches at 85%% of this cache-byte budget (default: 0 = disabled)\n"
            "      --check-estimates         Verify error estimates (debug)\n"
            "      --report                  Print a performance report\n"
            "  -h, --help                    Show this help\n";
}

bool parseDouble(const std::string& s, double& out) {
    try { size_t pos; out = std::stod(s, &pos); return pos == s.size(); } catch (...) { return false; }
}
bool parseInt(const std::string& s, long long& out) {
    try { size_t pos; out = std::stoll(s, &pos); return pos == s.size(); } catch (...) { return false; }
}

} // namespace

int main(int argc, char** argv) {
    Config config;
    std::string input;
    bool report = false;
    int headerMode = 1; // default: has-header (first line is header, matches Java SimpleCsvInput); 0 = --no-header

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << name << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        long long ival;
        double dval;
        if (arg == "-h" || arg == "--help") { printUsage(argv[0]); return 0; }
        else if (arg == "-i" || arg == "--input") input = need("--input");
        else if (arg == "--delimiter") { std::string d = need("--delimiter"); config.delimiter = d.empty() ? '\0' : d[0]; }
        else if (arg == "--max-cols") { if (parseInt(need("--max-cols"), ival)) config.maxCols = static_cast<int>(ival); }
        else if (arg == "--max-rows") { if (parseInt(need("--max-rows"), ival)) config.maxRows = ival; }
        else if (arg == "--null-equal-null") config.isNullEqualNull = true;
        else if (arg == "--no-null-equal-null") config.isNullEqualNull = false;
        else if (arg == "--has-header") headerMode = 1;
        else if (arg == "--no-header") headerMode = 0;
        else if (arg == "--no-fds") config.isFindFds = false;
        else if (arg == "--no-keys") config.isFindKeys = false;
        else if (arg == "--max-fd-error") { if (parseDouble(need("--max-fd-error"), dval)) config.maxFdError = dval; }
        else if (arg == "--max-ucc-error") { if (parseDouble(need("--max-ucc-error"), dval)) config.maxUccError = dval; }
        else if (arg == "--error-dev") { if (parseDouble(need("--error-dev"), dval)) config.errorDev = dval; }
        else if (arg == "--estimate-only") config.isEstimateOnly = true;
        else if (arg == "--sample-size") { if (parseInt(need("--sample-size"), ival)) config.sampleSize = static_cast<int>(ival); }
        else if (arg == "--sample-booster") { if (parseDouble(need("--sample-booster"), dval)) config.sampleBooster = dval; }
        else if (arg == "--seed") { if (parseInt(need("--seed"), ival)) config.seed = static_cast<unsigned int>(ival); }
        else if (arg == "--estimate-confidence") { if (parseDouble(need("--estimate-confidence"), dval)) config.estimateConfidence = dval; }
        else if (arg == "--launchpad-order") config.launchpadOrder = need("--launchpad-order");
        else if (arg == "--no-defer-launchpads") config.isDeferFailedLaunchPads = false;
        else if (arg == "--nary-intersection-size") { if (parseInt(need("--nary-intersection-size"), ival)) config.naryIntersectionSize = static_cast<int>(ival); }
        else if (arg == "--caching-probability") { if (parseDouble(need("--caching-probability"), dval)) config.cachingProbability = dval; }
        else if (arg == "--memory-budget-mb") { if (parseInt(need("--memory-budget-mb"), ival)) config.memoryBudgetMb = ival; }
        else if (arg == "--check-estimates") config.isCheckEstimates = true;
        else if (arg == "--report") report = true;
        else {
            std::cerr << "Unknown argument: " << arg << "\n";
            printUsage(argv[0]);
            return 2;
        }
    }

    if (input.empty()) {
        std::cerr << "Error: --input is required.\n";
        printUsage(argv[0]);
        return 2;
    }
    if (!config.isFindFds && !config.isFindKeys) {
        std::cerr << "Error: told to find neither FDs nor UCCs.\n";
        return 2;
    }

    try {
        std::cerr << "Loading relation from " << input << " ...\n";
        ColumnLayoutRelationData relation = ColumnLayoutRelationData::loadCsv(
                input, config.isNullEqualNull, config.maxCols, config.maxRows, config.delimiter, headerMode);
        std::cerr << "Loaded " << relation.getNumRows() << " rows x " << relation.getNumColumns()
                  << " columns.\n";

        long long numFds = 0, numUccs = 0;
        auto fdConsumer = [&](const PartialFD& fd) {
            std::cout << "AFD: " << fd.toString() << "\n";
            ++numFds;
        };
        auto uccConsumer = [&](const PartialKey& key) {
            std::cout << "AUCC: " << key.toString() << "\n";
            ++numUccs;
        };

        ProfilingContext context(config, relation, fdConsumer, uccConsumer);

        DependencyCandidateComparator comparator;
        comparator.mode = config.launchpadOrder == "arity" ? DependencyCandidateComparator::FULL_ARITY_ERROR
                                                           : DependencyCandidateComparator::FULL_ERROR_ARITY;

        std::vector<std::unique_ptr<DependencyStrategy>> strategies;
        // Keys first, then one FD search space per RHS column (cf. Pyro.java).
        if (config.isFindKeys) {
            strategies.push_back(std::make_unique<KeyG1Strategy>(config.maxUccError, config.errorDev));
        }
        if (config.isFindFds) {
            for (const Column& column : relation.getSchema().getColumns()) {
                strategies.push_back(std::make_unique<FdG1Strategy>(&column, config.maxFdError, config.errorDev));
            }
        }

        std::vector<std::unique_ptr<SearchSpace>> searchSpaces;
        int nextId = 0;
        for (auto& strategy : strategies) {
            auto searchSpace = std::make_unique<SearchSpace>(
                    nextId++, *strategy, relation.getSchema(), comparator);
            searchSpace->setContext(&context);
            searchSpace->ensureInitialized();
            searchSpaces.push_back(std::move(searchSpace));
        }

        for (auto& searchSpace : searchSpaces) {
            searchSpace->discover();
        }

        std::cerr << "Discovered " << numFds << " AFD(s) and " << numUccs << " AUCC(s).\n";

        if (report) {
            const ProfilingData& pd = context.profilingData;
            std::cerr << "=======================================================================\n";
            std::cerr << "Report\n";
            std::cerr << "  Error calculations:   " << pd.numErrorCalculations << "\n";
            std::cerr << "  Error estimations:    " << pd.numErrorEstimations << "\n";
            std::cerr << "  Samplings:            " << pd.numSamplings << "\n";
            std::cerr << "  Hitting set calls:    " << pd.numHittingSets << "\n";
            std::cerr << "  Ascensions:           " << pd.numAscends << "\n";
            std::cerr << "  Trickle downs:        " << pd.numTrickleDowns << "\n";
            std::cerr << "  Mispredictions:       " << pd.mispredictions << "\n";
            std::cerr << "  PLI cache size:       " << context.pliCache.size() << "\n";
            std::cerr << "=======================================================================\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
