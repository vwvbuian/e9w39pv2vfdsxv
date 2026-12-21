#include "pyro/model.hpp"
#include "pyro/pli.hpp"
#include "pyro/vertical_map.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <unordered_map>

namespace pyro {

// ---------------------------------------------------------------------------
// Vertical
// ---------------------------------------------------------------------------
Vertical Vertical::unionWith(const Vertical& that) const {
    BitSet b = bits_;
    b.orWith(that.bits_);
    return schema_->getVertical(b);
}
Vertical Vertical::project(const Vertical& that) const {
    BitSet b = bits_;
    b.andWith(that.bits_);
    return schema_->getVertical(b);
}
Vertical Vertical::without(const Vertical& that) const {
    BitSet b = bits_;
    b.andNotWith(that.bits_);
    return schema_->getVertical(b);
}
Vertical Vertical::intersect(const Vertical& that) const {
    BitSet b = bits_;
    b.andWith(that.bits_);
    return schema_->getVertical(b);
}
Vertical Vertical::invert() const {
    BitSet b(schema_->getNumColumns());
    b.setAll(bits_);
    b.flip(0, schema_->getNumColumns());
    return schema_->getVertical(b);
}
Vertical Vertical::invert(const Vertical& scope) const {
    BitSet b(schema_->getNumColumns());
    b.setAll(bits_);
    b.xorWith(scope.bits_);
    return schema_->getVertical(b);
}
std::vector<Vertical> Vertical::getParents() const {
    std::vector<Vertical> parents;
    if (getArity() < 2) return parents;
    parents.reserve(getArity());
    for (int i = bits_.nextSetBit(0); i != -1; i = bits_.nextSetBit(i + 1)) {
        BitSet b = bits_;
        b.clear(i);
        parents.push_back(schema_->getVertical(b));
    }
    return parents;
}
std::vector<const Column*> Vertical::getColumns() const {
    std::vector<const Column*> cols;
    cols.reserve(getArity());
    for (int i = bits_.nextSetBit(0); i != -1; i = bits_.nextSetBit(i + 1)) cols.push_back(&schema_->getColumn(i));
    return cols;
}
std::string Vertical::toString() const {
    std::string s = "[";
    bool first = true;
    for (int i = bits_.nextSetBit(0); i != -1; i = bits_.nextSetBit(i + 1)) {
        if (!first) s += ", ";
        first = false;
        s += schema_->getColumn(i).getName();
    }
    return s + "]";
}

// ---------------------------------------------------------------------------
// RelationSchema::calculateHittingSet (Algorithm 6)
// ---------------------------------------------------------------------------
std::vector<Vertical> RelationSchema::calculateHittingSet(
        const std::vector<Vertical>& verticals,
        const std::function<bool(const Vertical&)>* pruning,
        ProfilingData& profiling) const {

    std::vector<Vertical> sortedVerticals = verticals;
    std::sort(sortedVerticals.begin(), sortedVerticals.end(),
              [](const Vertical& a, const Vertical& b) { return a.getArity() < b.getArity(); });

    VerticalMap<Vertical> consolidated(this);
    VerticalMap<Vertical> hittingSet(this);
    hittingSet.put(emptyVertical_, emptyVertical_);

    for (const Vertical& vertical : sortedVerticals) {
        if (consolidated.getAnySubsetEntry(vertical).has_value()) continue;
        consolidated.put(vertical, vertical);

        std::vector<Vertical> invalidMembers = hittingSet.getSubsetKeys(vertical.invert());
        std::sort(invalidMembers.begin(), invalidMembers.end(),
                  [](const Vertical& a, const Vertical& b) { return a.getArity() < b.getArity(); });

        for (const Vertical& m : invalidMembers) hittingSet.remove(m);

        for (const Vertical& invalidMember : invalidMembers) {
            for (int idx = vertical.columnIndices().nextSetBit(0); idx != -1;
                 idx = vertical.columnIndices().nextSetBit(idx + 1)) {
                Vertical correctedMember = invalidMember.unionWith(getColumn(idx).asVertical());
                if (!hittingSet.getAnySubsetEntry(correctedMember).has_value()) {
                    if (pruning != nullptr && (*pruning)(correctedMember)) continue;
                    hittingSet.put(correctedMember, correctedMember);
                }
            }
        }

        if (hittingSet.isEmpty()) break;
    }

    ++profiling.numHittingSets;
    return hittingSet.keySet();
}

// ---------------------------------------------------------------------------
// Discovered dependencies: formatting
// ---------------------------------------------------------------------------
std::string PartialFD::toString() const {
    std::ostringstream out;
    print(out);
    return out.str();
}
void PartialFD::print(std::ostream& out) const {
    std::ostringstream errorStr;
    errorStr << std::fixed << std::setprecision(3) << error;
    out << lhs.toString() << " -> [" << rhs->getName() << "] # error: " << errorStr.str();
    if (!std::isnan(score)) out << ", score: " << score;
}
std::string PartialKey::toString() const {
    std::ostringstream out;
    print(out);
    return out.str();
}
void PartialKey::print(std::ostream& out) const {
    std::ostringstream errorStr;
    errorStr << std::fixed << std::setprecision(2) << error;
    out << vertical.toString() << " # error: " << errorStr.str();
    if (!std::isnan(score)) out << ", score: " << score;
}

// ---------------------------------------------------------------------------
// CSV loading
// ---------------------------------------------------------------------------
namespace {

bool isIntegerString(const std::string& s) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '-') i = 1;
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

std::string basenameNoExtension(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = base.find_last_of('.');
    return dot == std::string::npos ? base : base.substr(0, dot);
}

char detectDelimiter(const std::string& content) {
    size_t end = content.find('\n');
    std::string header = end == std::string::npos ? content : content.substr(0, end);
    int commas = 0, semis = 0, tabs = 0;
    bool inQuotes = false;
    for (char c : header) {
        if (c == '"') inQuotes = !inQuotes;
        else if (!inQuotes) {
            if (c == ',') ++commas;
            else if (c == ';') ++semis;
            else if (c == '\t') ++tabs;
        }
    }
    if (tabs > commas && tabs > semis) return '\t';
    if (semis > commas) return ';';
    return ',';
}

// Parse one CSV record starting at offset; returns the fields and advances offset past the record.
std::vector<std::optional<std::string>> parseRecord(const std::string& content, size_t& offset, char delim) {
    std::vector<std::optional<std::string>> fields;
    std::string field;
    bool quoted = false;
    bool any = false;
    bool sawQuote = false;
    size_t i = offset;
    for (; i < content.size(); ++i) {
        char c = content[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < content.size() && content[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
        } else {
            if (c == '"') {
                quoted = true;
                sawQuote = true;
                any = true;
            } else if (c == delim) {
                fields.push_back((!any && field.empty() && !sawQuote) ? std::nullopt
                                                                     : std::optional<std::string>(field));
                field.clear();
                any = false;
                sawQuote = false;
            } else if (c == '\n') {
                ++i;
                break;
            } else if (c == '\r') {
                // swallow, wait for \n
            } else {
                field += c;
                any = true;
            }
        }
    }
    // Last field of the record.
    if (any || sawQuote || !field.empty() || fields.empty()) {
        fields.push_back((!any && field.empty() && !sawQuote) ? std::nullopt
                                                              : std::optional<std::string>(field));
    }
    offset = i;
    return fields;
}

} // namespace

ColumnLayoutRelationData ColumnLayoutRelationData::loadCsv(const std::string& path,
                                                           bool isNullEqualNull,
                                                           int maxCols,
                                                           long long maxRows,
                                                           char forcedDelimiter,
                                                           int headerMode) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + path);
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string content = buffer.str();

    // Strip UTF-8 BOM if present.
    if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
        static_cast<unsigned char>(content[1]) == 0xBB && static_cast<unsigned char>(content[2]) == 0xBF) {
        content.erase(0, 3);
    }

    char delim = forcedDelimiter != '\0' ? forcedDelimiter : detectDelimiter(content);

    size_t offset = 0;
    std::vector<std::optional<std::string>> header = parseRecord(content, offset, delim);

    // Decide whether the first line is a header row.
    bool hasHeader;
    if (headerMode < 0) {
        // Auto-detect: if any field is non-numeric, treat the first line as a header;
        // otherwise (as for encoded, header-less CSVs) it is a data row.
        hasHeader = false;
        for (const std::optional<std::string>& field : header) {
            if (field.has_value() && !field->empty() && !isIntegerString(*field)) {
                hasHeader = true;
                break;
            }
        }
    } else {
        hasHeader = (headerMode > 0);
    }
    if (!hasHeader) {
        offset = 0; // re-read the first line as data
        header.assign(header.size(), std::nullopt); // generate column_i names below
    }

    int numColumns = static_cast<int>(header.size());
    if (maxCols > 0) numColumns = std::min(numColumns, maxCols);

    std::vector<std::vector<int>> columnVectors(numColumns);

    std::unordered_map<std::string, int> valueDictionary;
    int nextValueId = 1;

    long long rowNum = 0;
    std::mt19937 rng(23);
    std::uniform_int_distribution<long long> uniform;

    while (offset < content.size()) {
        // Skip empty trailing records.
        if (content[offset] == '\n') { ++offset; continue; }
        if (content[offset] == '\r') { ++offset; continue; }
        std::vector<std::optional<std::string>> row = parseRecord(content, offset, delim);
        if (row.empty()) break;
        if (maxRows <= 0 || rowNum < maxRows) {
            for (int idx = 0; idx < numColumns && idx < static_cast<int>(row.size()); ++idx) {
                if (!row[idx]) {
                    columnVectors[idx].push_back(nullValueId);
                } else {
                    auto it = valueDictionary.find(*row[idx]);
                    int valueId;
                    if (it == valueDictionary.end()) {
                        valueId = nextValueId++;
                        valueDictionary.emplace(*row[idx], valueId);
                    } else {
                        valueId = it->second;
                    }
                    columnVectors[idx].push_back(valueId);
                }
            }
        } else {
            // Reservoir sampling for maxRows.
            std::uniform_int_distribution<long long> dist(0, rowNum);
            long long position = dist(rng);
            if (position < maxRows) {
                for (int idx = 0; idx < numColumns && idx < static_cast<int>(row.size()); ++idx) {
                    if (!row[idx]) {
                        columnVectors[idx][position] = nullValueId;
                    } else {
                        auto it = valueDictionary.find(*row[idx]);
                        int valueId;
                        if (it == valueDictionary.end()) {
                            valueId = nextValueId++;
                            valueDictionary.emplace(*row[idx], valueId);
                        } else {
                            valueId = it->second;
                        }
                        columnVectors[idx][position] = valueId;
                    }
                }
            }
        }
        ++rowNum;
    }

    auto schema = std::make_unique<RelationSchema>(basenameNoExtension(path), isNullEqualNull);
    for (int idx = 0; idx < numColumns; ++idx) {
        schema->appendColumn(header[idx] ? *header[idx] : ("column" + std::to_string(idx + 1)));
    }

    std::vector<ColumnData> columnData;
    columnData.reserve(numColumns);
    for (int idx = 0; idx < numColumns; ++idx) {
        std::shared_ptr<PositionListIndex> pli =
                PositionListIndex::createFor(columnVectors[idx], isNullEqualNull);
        std::vector<int> probingTable = pli->getProbingTable();
        columnData.emplace_back(&schema->getColumn(idx), std::move(probingTable), pli);
    }

    return ColumnLayoutRelationData(std::move(schema), std::move(columnData));
}

} // namespace pyro
