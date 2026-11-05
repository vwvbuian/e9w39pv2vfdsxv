// ---------------------------------------------------------------------------
// TANE: discovery of functional dependencies and keys (Huhtala et al., 1999).
//
// This is a C++17 implementation of the levelwise TANE algorithm from
//
//   Y. Huhtala, J. Karkkainen, P. Porkka, H. Toivonen.
//   "TANE: An Efficient Algorithm for Discovering Functional and Approximate
//   Dependencies." The Computer Journal 42(2), 1999.
//
// It supports approximate dependencies and can measure their error with the
// paper's g3 measure (the minimum fraction of tuples that has to be removed)
// as well as with Pyro's g1' measure.  The program is intentionally built on
// the Pyro C++ infrastructure (CSV loader, PositionListIndex, Vertical,
// output formatting), so its output is directly comparable to `pyro`.
//
// The g3 error measures are:
//   e(X -> A) = 1 - sum_{c in pi_X} max{|c'| : c' in pi_{X u {A}}, c' subset c} / |r|
//   e(X)      = 1 - |pi_X| / |r|                              (key/UCC error)
//
// These match the paper: pi_X is the (stripped) partition of the tuples by X.
// ---------------------------------------------------------------------------
#include "pyro/model.hpp"
#include "pyro/pli.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace pyro;

namespace {

using AttrSet = std::vector<int>;  // sorted column indices

double roundError(double error) { return error; }

enum class ErrorMeasure { G3, G1Prime };

AttrSet minusOne(const AttrSet& set, int attribute) {
    AttrSet result;
    result.reserve(set.size());
    for (int value : set) {
        if (value != attribute) result.push_back(value);
    }
    return result;
}

AttrSet unionSets(const AttrSet& a, const AttrSet& b) {
    AttrSet result;
    result.reserve(a.size() + b.size());
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) result.push_back(a[i++]);
        else if (a[i] > b[j]) result.push_back(b[j++]);
        else { result.push_back(a[i]); ++i; ++j; }
    }
    while (i < a.size()) result.push_back(a[i++]);
    while (j < b.size()) result.push_back(b[j++]);
    return result;
}

bool contains(const AttrSet& set, int attribute) {
    return std::binary_search(set.begin(), set.end(), attribute);
}

struct Vertex {
    AttrSet attributes;
    std::vector<char> rhsCandidates;  // C+(X)
    std::shared_ptr<PositionListIndex> pli;
    // Parent PLIs, kept only until the lazy intersection in computePli() runs,
    // so that only two lattice levels of PLIs are resident at a time (cf. Java TANE).
    std::shared_ptr<PositionListIndex> parentPli1;
    std::shared_ptr<PositionListIndex> parentPli2;
    double error = 0.0;
    double rawError = 0.0;
};

class Tane {
public:
    Tane(const ColumnLayoutRelationData& relation,
         double maxFdError, double maxUccError,
         bool findFds, bool findKeys,
         ErrorMeasure fdMeasure, ErrorMeasure uccMeasure,
         int maxArity,
         std::function<void(const PartialFD&)> fdConsumer,
         std::function<void(const PartialKey&)> uccConsumer)
            : relation_(relation),
              schema_(relation.getSchema()),
              numColumns_(relation.getNumColumns()),
              numRows_(relation.getNumRows()),
              numTuplePairs_(relation.getNumTuplePairs()),
              maxFdError_(maxFdError),
              maxUccError_(maxUccError),
              exactMode_(maxFdError == 0.0 && maxUccError == 0.0),
              findFds_(findFds),
              findKeys_(findKeys),
              fdMeasure_(fdMeasure),
              uccMeasure_(uccMeasure),
              maxArity_(maxArity),
              fdConsumer_(std::move(fdConsumer)),
              uccConsumer_(std::move(uccConsumer)) {}

    void run() {
        // Level 0: the empty attribute set.  e(empty) = 1 - 1/|r|.
        levels_.emplace_back();
        Vertex empty;
        empty.attributes = {};
        empty.rhsCandidates.assign(numColumns_, 1);
        empty.rawError = numRows_ > 0 ? 1.0 - 1.0 / static_cast<double>(numRows_) : 0.0;
        empty.error = roundError(empty.rawError);
        levels_[0].emplace(AttrSet{}, std::move(empty));

        // Level 1: singletons.
        std::map<AttrSet, Vertex> level1;
        for (int attribute = 0; attribute < numColumns_; ++attribute) {
            Vertex vertex;
            vertex.attributes = {attribute};
            vertex.rhsCandidates.assign(numColumns_, 1);
            vertex.pli = relation_.getColumnData(attribute).getPositionListIndex();
            computeKeyError(vertex);
            level1.emplace(AttrSet{attribute}, std::move(vertex));
        }
        levels_.push_back(std::move(level1));

        for (size_t arity = 1; arity < levels_.size(); ++arity) {
            if (levels_[arity].empty()) break;
            if (maxArity_ > 0 && static_cast<int>(arity) > maxArity_) break;

            // Lazily intersect the two parent PLIs of each vertex (Java TANE computes
            // PLIs on demand, so only two lattice levels of PLIs are resident at a time).
            if (arity >= 2) computePli(arity);

            computeDependencies(arity);
            prune(arity);

            if (maxArity_ > 0 && static_cast<int>(arity) >= maxArity_) break;
            generateNextLevel(arity);

            levels_[arity - 1].clear();
        }
    }

    long long numFdTests = 0;
    long long numFdErrors = 0;
    long long numKeyErrors = 0;
    long long numLevels = 0;

private:
    // ------------------------------------------------------------------
    // Error measures
    // ------------------------------------------------------------------

    void computeKeyError(Vertex& vertex) {
        ++numKeyErrors;
        const PositionListIndex& pli = *vertex.pli;
        double raw;
        if (uccMeasure_ == ErrorMeasure::G3) {
            // e(X) = (||pi_X|| - |pi_X|) / |r|  with stripped partitions.
            raw = static_cast<double>(pli.size() - pli.getNumNonSingletonClusters()) /
                  static_cast<double>(std::max<long long>(1, numRows_));
        } else {
            raw = numTuplePairs_ == 0 ? 0.0
                                      : static_cast<double>(pli.getNepAsLong()) /
                                                static_cast<double>(numTuplePairs_);
        }
        vertex.rawError = raw;
        vertex.error = roundError(raw);
    }

    /** e(empty -> A): the paper's g3 zero-ary error, or Pyro's g1' variant. */
    double zeroAryFdError(const PositionListIndex& rhsPli) const {
        if (fdMeasure_ == ErrorMeasure::G3) {
            int maxCluster = 1;
            for (const std::vector<int>& cluster : rhsPli.getIndex()) {
                maxCluster = std::max(maxCluster, static_cast<int>(cluster.size()));
            }
            if (numRows_ == 0) return 0.0;
            return roundError(static_cast<double>(numRows_ - maxCluster) /
                              static_cast<double>(numRows_));
        }
        if (numTuplePairs_ == 0) return 0.0;
        return roundError(1.0 - rhsPli.getNep() / static_cast<double>(numTuplePairs_));
    }

    /**
     * e(lhs -> A) where rhs is the joint partition of lhs u {A}.
     *
     * g3: 1 - sum over lhs clusters of the largest contained rhs cluster, divided by |r|.
     * g1': (NEP(lhs) - NEP(joint)) / #tuple-pairs.
     */
    double fdError(const PositionListIndex& lhsPli, const PositionListIndex& jointPli) const {
        if (fdMeasure_ == ErrorMeasure::G1Prime) {
            if (numTuplePairs_ == 0) return 0.0;
            return roundError(static_cast<double>(lhsPli.getNepAsLong() - jointPli.getNepAsLong()) /
                              static_cast<double>(numTuplePairs_));
        }

        // g3.  The probing table of the LHS maps every tuple to its LHS cluster id.
        std::vector<int> probingTable = lhsPli.getProbingTable();
        int maxClusterId = lhsPli.getNumNonSingletonClusters();
        std::vector<int> maxSubCluster(maxClusterId + 1, 1);
        for (const std::vector<int>& cluster : jointPli.getIndex()) {
            int parentId = probingTable[cluster.front()];
            int size = static_cast<int>(cluster.size());
            if (parentId >= 0 && parentId <= maxClusterId && size > maxSubCluster[parentId]) {
                maxSubCluster[parentId] = size;
            }
        }
        double removableTuples = 0.0;
        for (const std::vector<int>& cluster : lhsPli.getIndex()) {
            int parentId = probingTable[cluster.front()];
            int largest = 1;
            if (parentId >= 0 && parentId <= maxClusterId) largest = maxSubCluster[parentId];
            removableTuples += static_cast<double>(cluster.size() - largest);
        }
        if (numRows_ == 0) return 0.0;
        return roundError(removableTuples / static_cast<double>(numRows_));
    }

    // ------------------------------------------------------------------
    // Lattice operations
    // ------------------------------------------------------------------

    /** Lazily intersect the two parent PLIs of each vertex and release the parent references. */
    void computePli(size_t arity) {
        auto& level = levels_[arity];
        for (auto& entry : level) {
            Vertex& vertex = entry.second;
            if (!vertex.pli) {
                vertex.pli = vertex.parentPli1->intersect(*vertex.parentPli2);
                computeKeyError(vertex);
                // Release the parent references so that the previous level's PLIs can be
                // freed when that level is cleared.
                vertex.parentPli1.reset();
                vertex.parentPli2.reset();
            }
        }
    }

    /** COMPUTE-DEPENDENCIES(L_arity). */
    void computeDependencies(size_t arity) {
        auto& level = levels_[arity];
        auto& previous = levels_[arity - 1];

        // C+(X) has already been computed during generateNextLevel(); here we only
        // test X \ {A} -> A for all valid RHS candidates A in X (lines 4-8).
        for (auto& entry : level) {
            const AttrSet& attributes = entry.first;
            Vertex& vertex = entry.second;
            bool anyExact = false;
            for (int attribute : attributes) {
                if (!vertex.rhsCandidates[attribute]) continue;

                double error;
                ++numFdTests;
                if (arity == 1) {
                    const PositionListIndex& rhsPli =
                            *relation_.getColumnData(attribute).getPositionListIndex();
                    error = zeroAryFdError(rhsPli);
                } else {
                    AttrSet lhs = minusOne(attributes, attribute);
                    auto it = previous.find(lhs);
                    if (it == previous.end()) continue;
                    error = fdError(*it->second.pli, *vertex.pli);
                }
                ++numFdErrors;

                if (error <= maxFdError_) {
                    if (findFds_) {
                        AttrSet lhs = minusOne(attributes, attribute);
                        fdConsumer_(PartialFD(schema_.getVertical(lhs),
                                              &schema_.getColumn(attribute),
                                              error,
                                              std::numeric_limits<double>::quiet_NaN()));
                    }
                    vertex.rhsCandidates[attribute] = 0;
                    if (error == 0.0) anyExact = true;
                }
            }
            // Line 8': if an FD holds exactly, all B in R \ X can be removed.
            if (anyExact) {
                for (int index = 0; index < numColumns_; ++index) {
                    if (!contains(attributes, index)) vertex.rhsCandidates[index] = 0;
                }
            }
        }
    }

    /** PRUNE(L_arity).  Reports keys/UCCs and key-derived FDs, then deletes vertices. */
    void prune(size_t arity) {
        auto& level = levels_[arity];
        auto& previous = levels_[arity - 1];

        std::vector<AttrSet> toDelete;
        toDelete.reserve(level.size());

        for (auto& entry : level) {
            const AttrSet& attributes = entry.first;
            Vertex& vertex = entry.second;

            // Report a minimal approximate key (UCC) if applicable.
            if (findKeys_ && vertex.error <= maxUccError_) {
                bool minimal = true;
                for (int attribute : attributes) {
                    AttrSet subset = minusOne(attributes, attribute);
                    auto it = previous.find(subset);
                    if (it != previous.end() && it->second.error <= maxUccError_) {
                        minimal = false;
                        break;
                    }
                }
                if (minimal) {
                    uccConsumer_(PartialKey(schema_.getVertical(attributes),
                                            vertex.error,
                                            std::numeric_limits<double>::quiet_NaN()));
                }
            }

            // First pruning rule: C+(X) = empty.
            bool empty = true;
            for (int index = 0; index < numColumns_; ++index) {
                if (vertex.rhsCandidates[index]) { empty = false; break; }
            }
            if (empty) {
                toDelete.push_back(attributes);
                continue;
            }

            // Second pruning rule: X is an exact (super)key.  We only apply
            // key pruning in exact mode: in approximate mode a superkey that is
            // not a key can still serve as the joint of a minimal approximate FD
            // whose LHS does not contain the key (cf. TaneX).
            if (exactMode_ && vertex.error == 0.0) {
                if (findFds_) {
                    // A key determines every attribute exactly.  X -> A is a minimal
                    // FD iff no immediate subset of X determines A, which we check
                    // directly (FD error is monotone in the LHS).
                    for (int candidate = 0; candidate < numColumns_; ++candidate) {
                        if (contains(attributes, candidate)) continue;

                        const PositionListIndex& rhsPli =
                                *relation_.getColumnData(candidate).getPositionListIndex();
                        bool minimal = true;
                        for (int attribute : attributes) {
                            AttrSet subset = minusOne(attributes, attribute);
                            auto it = previous.find(subset);
                            if (it == previous.end()) { minimal = false; break; }
                            std::shared_ptr<PositionListIndex> joint =
                                    it->second.pli->intersect(rhsPli);
                            if (fdError(*it->second.pli, *joint) <= maxFdError_) {
                                minimal = false;
                                break;
                            }
                        }
                        if (minimal) {
                            fdConsumer_(PartialFD(schema_.getVertical(attributes),
                                                  &schema_.getColumn(candidate),
                                                  0.0,
                                                  std::numeric_limits<double>::quiet_NaN()));
                        }
                    }
                }
                toDelete.push_back(attributes);
            }
        }

        for (const AttrSet& attributes : toDelete) level.erase(attributes);
    }

    /** GENERATE-NEXT-LEVEL(L_arity) using prefix blocks. */
    void generateNextLevel(size_t arity) {
        auto& level = levels_[arity];
        std::map<AttrSet, Vertex> next;

        auto it = level.begin();
        while (it != level.end()) {
            AttrSet prefix(it->first.begin(), it->first.end() - 1);
            std::vector<const std::pair<const AttrSet, Vertex>*> block;
            auto jt = it;
            while (jt != level.end()) {
                AttrSet currentPrefix(jt->first.begin(), jt->first.end() - 1);
                if (currentPrefix != prefix) break;
                block.push_back(&*jt);
                ++jt;
            }

            for (size_t i = 0; i < block.size(); ++i) {
                for (size_t j = i + 1; j < block.size(); ++j) {
                    AttrSet candidate = unionSets(block[i]->first, block[j]->first);
                    if (candidate.size() != arity + 1) continue;
                    if (next.find(candidate) != next.end()) continue;

                    // Apriori check: all subsets must be present. While doing so, compute
                    // C+(X) as the intersection of the subsets' C+ (cf. Java generateNextLevel).
                    std::vector<char> candidates(numColumns_, 1);
                    bool allSubsetsPresent = true;
                    for (int attribute : candidate) {
                        auto subIt = level.find(minusOne(candidate, attribute));
                        if (subIt == level.end()) {
                            allSubsetsPresent = false;
                            break;
                        }
                        const std::vector<char>& subCandidates = subIt->second.rhsCandidates;
                        for (int index = 0; index < numColumns_; ++index) {
                            candidates[index] = candidates[index] && subCandidates[index];
                        }
                    }
                    if (!allSubsetsPresent) continue;

                    // Prune vertices whose C+(X) is empty (they can never yield an FD and thus
                    // never need a PLI).
                    bool anyCandidate = false;
                    for (int index = 0; index < numColumns_; ++index) {
                        if (candidates[index]) { anyCandidate = true; break; }
                    }
                    if (!anyCandidate) continue;

                    Vertex vertex;
                    vertex.attributes = candidate;
                    vertex.rhsCandidates = std::move(candidates);
                    // Store the parent PLIs for the lazy intersection in computePli().
                    vertex.parentPli1 = block[i]->second.pli;
                    vertex.parentPli2 = block[j]->second.pli;
                    next.emplace(std::move(candidate), std::move(vertex));
                }
            }

            it = jt;
        }

        if (!next.empty()) {
            numLevels = static_cast<long long>(arity) + 1;
            levels_.push_back(std::move(next));
        }
    }

    const ColumnLayoutRelationData& relation_;
    const RelationSchema& schema_;
    int numColumns_;
    long long numRows_;
    long long numTuplePairs_;
    double maxFdError_;
    double maxUccError_;
    bool exactMode_;
    bool findFds_;
    bool findKeys_;
    ErrorMeasure fdMeasure_;
    ErrorMeasure uccMeasure_;
    int maxArity_;
    std::function<void(const PartialFD&)> fdConsumer_;
    std::function<void(const PartialKey&)> uccConsumer_;

    std::vector<std::map<AttrSet, Vertex>> levels_;
};

ErrorMeasure parseErrorMeasure(const std::string& value, bool& ok) {
    ok = true;
    if (value == "g3") return ErrorMeasure::G3;
    if (value == "g1prime" || value == "g1" || value == "g1'") return ErrorMeasure::G1Prime;
    ok = false;
    return ErrorMeasure::G3;
}

bool parseDouble(const std::string& s, double& out) {
    try { size_t pos; out = std::stod(s, &pos); return pos == s.size(); } catch (...) { return false; }
}
bool parseInt(const std::string& s, long long& out) {
    try { size_t pos; out = std::stoll(s, &pos); return pos == s.size(); } catch (...) { return false; }
}

void printUsage(const char* prog) {
    std::cout <<
            "Usage: " << prog << " --input <file.csv> [options]\n"
            "\n"
            "Discovers approximate functional dependencies (AFDs) and approximate unique\n"
            "column combinations (AUCCs) with the TANE algorithm.\n"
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
            "      --fd-error-measure <m>    Error measure: g3 (default) or g1prime\n"
            "      --ucc-error-measure <m>   Error measure: g3 (default) or g1prime\n"
            "      --max-arity <n>           Stop after n-ary lattices (default: unlimited)\n"
            "      --report                  Print a performance report\n"
            "  -h, --help                    Show this help\n";
}

} // namespace

int main(int argc, char** argv) {
    std::string input;
    char delimiter = '\0';
    bool isNullEqualNull = true;
    int maxCols = -1;
    long long maxRows = -1;
    int headerMode = 1; // default: has-header (first line is header, matches Java SimpleCsvInput); 0 = --no-header
    bool findFds = true;
    bool findKeys = true;
    double maxFdError = 0.01;
    double maxUccError = 0.01;
    std::string fdMeasureName = "g3";
    std::string uccMeasureName = "g3";
    int maxArity = -1;
    bool report = false;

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
        else if (arg == "--delimiter") { std::string d = need("--delimiter"); delimiter = d.empty() ? '\0' : d[0]; }
        else if (arg == "--max-cols") { if (parseInt(need("--max-cols"), ival)) maxCols = static_cast<int>(ival); }
        else if (arg == "--max-rows") { if (parseInt(need("--max-rows"), ival)) maxRows = ival; }
        else if (arg == "--null-equal-null") isNullEqualNull = true;
        else if (arg == "--no-null-equal-null") isNullEqualNull = false;
        else if (arg == "--has-header") headerMode = 1;
        else if (arg == "--no-header") headerMode = 0;
        else if (arg == "--no-fds") findFds = false;
        else if (arg == "--no-keys") findKeys = false;
        else if (arg == "--max-fd-error") { if (parseDouble(need("--max-fd-error"), dval)) maxFdError = dval; }
        else if (arg == "--max-ucc-error") { if (parseDouble(need("--max-ucc-error"), dval)) maxUccError = dval; }
        else if (arg == "--fd-error-measure") fdMeasureName = need("--fd-error-measure");
        else if (arg == "--ucc-error-measure") uccMeasureName = need("--ucc-error-measure");
        else if (arg == "--max-arity") { if (parseInt(need("--max-arity"), ival)) maxArity = static_cast<int>(ival); }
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
    if (!findFds && !findKeys) {
        std::cerr << "Error: told to find neither FDs nor UCCs.\n";
        return 2;
    }

    bool ok = false;
    ErrorMeasure fdMeasure = parseErrorMeasure(fdMeasureName, ok);
    if (!ok) { std::cerr << "Unknown FD error measure: " << fdMeasureName << "\n"; return 2; }
    ErrorMeasure uccMeasure = parseErrorMeasure(uccMeasureName, ok);
    if (!ok) { std::cerr << "Unknown UCC error measure: " << uccMeasureName << "\n"; return 2; }

    try {
        std::cerr << "Loading relation from " << input << " ...\n";
        ColumnLayoutRelationData relation = ColumnLayoutRelationData::loadCsv(
                input, isNullEqualNull, maxCols, maxRows, delimiter, headerMode);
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

        Tane algorithm(relation, maxFdError, maxUccError, findFds, findKeys,
                       fdMeasure, uccMeasure, maxArity, fdConsumer, uccConsumer);
        algorithm.run();

        std::cerr << "Discovered " << numFds << " AFD(s) and " << numUccs << " AUCC(s).\n";

        if (report) {
            std::cerr << "=======================================================================\n";
            std::cerr << "Report\n";
            std::cerr << "  FD tests:             " << algorithm.numFdTests << "\n";
            std::cerr << "  FD error calculations:" << algorithm.numFdErrors << "\n";
            std::cerr << "  Key error calculations:" << algorithm.numKeyErrors << "\n";
            std::cerr << "  Lattice levels:       " << algorithm.numLevels << "\n";
            std::cerr << "=======================================================================\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
