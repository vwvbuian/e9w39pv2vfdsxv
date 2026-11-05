#pragma once

#include "pyro/model.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pyro {

// ---------------------------------------------------------------------------
// SetTrie: stores values under BitSet keys, supports subset / superset queries.
//
// Port of the private {@code SetTrie} class inside the Java VerticalMap.
// ---------------------------------------------------------------------------
template <class Value>
class SetTrie {
public:
    explicit SetTrie(int dimension) : offset_(0), dimension_(dimension) {}
    SetTrie(int offset, int dimension) : offset_(offset), dimension_(dimension) {}

    bool associate(const BitSet& key, int nextBit, const Value& value, Value* oldValue = nullptr) {
        nextBit = key.nextSetBit(nextBit);
        if (nextBit == -1) {
            bool had = value_.has_value();
            if (had && oldValue) *oldValue = *value_;
            value_ = value;
            return had;
        }
        return getOrCreateSubTrie(nextBit)->associate(key, nextBit + 1, value, oldValue);
    }

    const Value* get(const BitSet& key, int nextBit) const {
        nextBit = key.nextSetBit(nextBit);
        if (nextBit == -1) return value_ ? &*value_ : nullptr;
        const SetTrie* st = subtrie(nextBit);
        if (!st) return nullptr;
        return st->get(key, nextBit + 1);
    }

    bool remove(const BitSet& key, int nextBit, Value* removed = nullptr) {
        nextBit = key.nextSetBit(nextBit);
        if (nextBit == -1) {
            if (!value_) return false;
            if (removed) *removed = *value_;
            value_.reset();
            return true;
        }
        SetTrie* st = subtrieMutable(nextBit);
        if (!st) return false;
        bool r = st->remove(key, nextBit + 1, removed);
        if (r && st->isEmpty()) subtries_[nextBit - offset_].reset();
        return r;
    }

    bool isEmpty() const {
        if (value_) return false;
        for (const auto& st : subtries_) if (st) return false;
        return true;
    }

    template <class Collector>
    bool collectSubsetKeys(const BitSet& key, int nextBit, BitSet& subsetKey, Collector&& collector) const {
        if (value_) {
            if (!collector(subsetKey, *value_)) return false;
        }
        nextBit = key.nextSetBit(nextBit);
        while (nextBit != -1) {
            const SetTrie* st = subtrie(nextBit);
            if (st) {
                subsetKey.set(nextBit);
                if (!st->collectSubsetKeys(key, nextBit + 1, subsetKey, collector)) return false;
                subsetKey.clear(nextBit);
            }
            nextBit = key.nextSetBit(nextBit + 1);
        }
        return true;
    }

    template <class Collector>
    bool collectSupersetKeys(const BitSet& key, int nextBit, BitSet& supersetKey, Collector&& collector) const {
        nextBit = (nextBit == -1) ? -1 : key.nextSetBit(nextBit);
        if (nextBit == -1) {
            if (value_) {
                if (!collector(supersetKey, *value_)) return false;
            }
            for (int i = offset_; i < dimension_; ++i) {
                const SetTrie* st = subtrie(i);
                if (st) {
                    supersetKey.set(i);
                    if (!st->collectSupersetKeys(key, nextBit, supersetKey, collector)) return false;
                    supersetKey.clear(i);
                }
            }
        } else {
            for (int i = offset_; i < nextBit; ++i) {
                const SetTrie* st = subtrie(i);
                if (st) {
                    supersetKey.set(i);
                    if (!st->collectSupersetKeys(key, nextBit, supersetKey, collector)) return false;
                    supersetKey.clear(i);
                }
            }
            const SetTrie* st = subtrie(nextBit);
            if (st) {
                supersetKey.set(nextBit);
                if (!st->collectSupersetKeys(key, nextBit + 1, supersetKey, collector)) return false;
                supersetKey.clear(nextBit);
            }
        }
        return true;
    }

    template <class Collector>
    void collectRestrictedSupersetKeys(const BitSet& key, const BitSet& blacklist, int nextBit,
                                       BitSet& supersetKey, Collector&& collector) const {
        nextBit = (nextBit == -1) ? -1 : key.nextSetBit(nextBit);
        if (nextBit == -1) {
            if (value_) collector(supersetKey, *value_);
            for (int i = offset_; i < dimension_; ++i) {
                if (blacklist.test(i)) continue;
                const SetTrie* st = subtrie(i);
                if (st) {
                    supersetKey.set(i);
                    st->collectRestrictedSupersetKeys(key, blacklist, nextBit, supersetKey, collector);
                    supersetKey.clear(i);
                }
            }
        } else {
            for (int i = offset_; i < nextBit; ++i) {
                if (blacklist.test(i)) continue;
                const SetTrie* st = subtrie(i);
                if (st) {
                    supersetKey.set(i);
                    st->collectRestrictedSupersetKeys(key, blacklist, nextBit, supersetKey, collector);
                    supersetKey.clear(i);
                }
            }
            const SetTrie* st = subtrie(nextBit);
            if (st) {
                supersetKey.set(nextBit);
                st->collectRestrictedSupersetKeys(key, blacklist, nextBit + 1, supersetKey, collector);
                supersetKey.clear(nextBit);
            }
        }
    }

    template <class Collector>
    void traverseEntries(BitSet& subsetKey, Collector&& collector) const {
        if (value_) collector(subsetKey, *value_);
        for (int i = offset_; i < dimension_; ++i) {
            const SetTrie* st = subtrie(i);
            if (st) {
                subsetKey.set(i);
                st->traverseEntries(subsetKey, collector);
                subsetKey.clear(i);
            }
        }
    }

private:
    SetTrie* getOrCreateSubTrie(int index) {
        if (subtries_.empty()) subtries_.resize(dimension_ - offset_);
        SetTrie* st = subtrieMutable(index);
        if (!st) {
            subtries_[index - offset_] = std::make_unique<SetTrie>(index + 1, dimension_);
            st = subtries_[index - offset_].get();
        }
        return st;
    }

    const SetTrie* subtrie(int index) const {
        if (subtries_.empty()) return nullptr;
        if (index < offset_ || index >= dimension_) throw std::out_of_range("Illegal subtrie index");
        return subtries_[index - offset_].get();
    }
    SetTrie* subtrieMutable(int index) {
        if (subtries_.empty()) return nullptr;
        if (index < offset_ || index >= dimension_) throw std::out_of_range("Illegal subtrie index");
        return subtries_[index - offset_].get();
    }

    int offset_;
    int dimension_;
    std::vector<std::unique_ptr<SetTrie>> subtries_;
    std::optional<Value> value_;
};

// ---------------------------------------------------------------------------
// VerticalMap: maps Verticals to values and answers subset / superset queries.
// ---------------------------------------------------------------------------
template <class Value>
class VerticalMap {
public:
    using Entry = std::pair<Vertical, Value>;

    explicit VerticalMap(const RelationSchema* schema) : schema_(schema), trie_(schema->getNumColumns()) {}

    int size() const { return size_; }
    bool isEmpty() const { return size_ == 0; }
    bool containsKey(const Vertical& key) const { return trie_.get(key.columnIndices(), 0) != nullptr; }

    const Value* get(const Vertical& key) const {
        if (key.schema() != schema_) { /* fall through, keys are compared by bits anyway */ }
        return trie_.get(key.columnIndices(), 0);
    }

    /** @return true if the key was newly inserted (no prior value). */
    bool put(const Vertical& key, const Value& value) {
        bool had = trie_.associate(key.columnIndices(), 0, value);
        if (!had) ++size_;
        return !had;
    }

    bool remove(const Vertical& key) {
        if (trie_.remove(key.columnIndices(), 0)) {
            --size_;
            return true;
        }
        return false;
    }

    std::vector<Vertical> getSubsetKeys(const Vertical& vertical) const {
        std::vector<Vertical> out;
        BitSet subsetKey(schema_->getNumColumns());
        trie_.collectSubsetKeys(vertical.columnIndices(), 0, subsetKey,
                                [&](const BitSet& k, const Value&) {
                                    out.push_back(schema_->getVertical(k));
                                    return true;
                                });
        return out;
    }

    std::vector<Entry> getSubsetEntries(const Vertical& vertical) const {
        std::vector<Entry> out;
        BitSet subsetKey(schema_->getNumColumns());
        trie_.collectSubsetKeys(vertical.columnIndices(), 0, subsetKey,
                                [&](const BitSet& k, const Value& v) {
                                    out.emplace_back(schema_->getVertical(k), v);
                                    return true;
                                });
        return out;
    }

    std::optional<Entry> getAnySubsetEntry(const Vertical& vertical) const {
        std::optional<Entry> out;
        BitSet subsetKey(schema_->getNumColumns());
        trie_.collectSubsetKeys(vertical.columnIndices(), 0, subsetKey,
                                [&](const BitSet& k, const Value& v) {
                                    out = Entry(schema_->getVertical(k), v);
                                    return false;
                                });
        return out;
    }

    template <class Predicate>
    std::optional<Entry> getAnySubsetEntry(const Vertical& vertical, Predicate&& pred) const {
        std::optional<Entry> out;
        BitSet subsetKey(schema_->getNumColumns());
        trie_.collectSubsetKeys(vertical.columnIndices(), 0, subsetKey,
                                [&](const BitSet& k, const Value& v) {
                                    Vertical kv = schema_->getVertical(k);
                                    if (pred(kv, v)) {
                                        out = Entry(kv, v);
                                        return false;
                                    }
                                    return true;
                                });
        return out;
    }

    std::vector<Entry> getSupersetEntries(const Vertical& vertical) const {
        std::vector<Entry> out;
        BitSet supersetKey(schema_->getNumColumns());
        trie_.collectSupersetKeys(vertical.columnIndices(), 0, supersetKey,
                                  [&](const BitSet& k, const Value& v) {
                                      out.emplace_back(schema_->getVertical(k), v);
                                      return true;
                                  });
        return out;
    }

    std::optional<Entry> getAnySupersetEntry(const Vertical& vertical) const {
        std::optional<Entry> out;
        BitSet supersetKey(schema_->getNumColumns());
        trie_.collectSupersetKeys(vertical.columnIndices(), 0, supersetKey,
                                  [&](const BitSet& k, const Value& v) {
                                      out = Entry(schema_->getVertical(k), v);
                                      return false;
                                  });
        return out;
    }

    template <class Predicate>
    std::optional<Entry> getAnySupersetEntry(const Vertical& vertical, Predicate&& pred) const {
        std::optional<Entry> out;
        BitSet supersetKey(schema_->getNumColumns());
        trie_.collectSupersetKeys(vertical.columnIndices(), 0, supersetKey,
                                  [&](const BitSet& k, const Value& v) {
                                      Vertical kv = schema_->getVertical(k);
                                      if (pred(kv, v)) {
                                          out = Entry(kv, v);
                                          return false;
                                      }
                                      return true;
                                  });
        return out;
    }

    std::vector<Entry> getRestrictedSupersetEntries(const Vertical& vertical, const Vertical& exclusion) const {
        if (vertical.columnIndices().intersects(exclusion.columnIndices()))
            throw std::invalid_argument("vertical and exclusion must be disjoint");
        std::vector<Entry> out;
        BitSet supersetKey(schema_->getNumColumns());
        trie_.collectRestrictedSupersetKeys(vertical.columnIndices(), exclusion.columnIndices(), 0, supersetKey,
                                            [&](const BitSet& k, const Value& v) {
                                                out.emplace_back(schema_->getVertical(k), v);
                                            });
        return out;
    }

    bool removeSupersetEntries(const Vertical& key) {
        auto entries = getSupersetEntries(key);
        for (const auto& e : entries) remove(e.first);
        return !entries.empty();
    }

    bool removeSubsetEntries(const Vertical& key) {
        auto entries = getSubsetEntries(key);
        for (const auto& e : entries) remove(e.first);
        return !entries.empty();
    }

    std::vector<Vertical> keySet() const {
        std::vector<Vertical> out;
        BitSet k(schema_->getNumColumns());
        trie_.traverseEntries(k, [&](const BitSet& bits, const Value&) { out.push_back(schema_->getVertical(bits)); });
        return out;
    }

    std::vector<Value> values() const {
        std::vector<Value> out;
        BitSet k(schema_->getNumColumns());
        trie_.traverseEntries(k, [&](const BitSet&, const Value& v) { out.push_back(v); });
        return out;
    }

    std::vector<Entry> entrySet() const {
        std::vector<Entry> out;
        BitSet k(schema_->getNumColumns());
        trie_.traverseEntries(k, [&](const BitSet& bits, const Value& v) {
            out.emplace_back(schema_->getVertical(bits), v);
        });
        return out;
    }

    const RelationSchema* schema() const { return schema_; }

    /**
     * Reduce the number of entries to {@code factor * size}.
     *
     * Faithful to the Java {@code VerticalMap.shrink} as used by the memory watchdog:
     * only entries with arity {@code > 1} are removable and the lowest-arity entries
     * are removed first (so single-column entries are always kept). Returns the number
     * of removed entries.
     */
    int shrink(double factor) {
        int targetSize = static_cast<int>(size_ * factor);
        if (size_ <= targetSize) return 0;

        std::vector<Entry> removable;
        BitSet k(schema_->getNumColumns());
        trie_.traverseEntries(k, [&](const BitSet& bits, const Value& v) {
            if (bits.count() > 1) removable.emplace_back(schema_->getVertical(bits), v);
        });
        std::sort(removable.begin(), removable.end(),
                  [](const Entry& a, const Entry& b) { return a.first.getArity() < b.first.getArity(); });

        int removed = 0;
        for (const Entry& e : removable) {
            if (size_ <= targetSize) break;
            if (remove(e.first)) ++removed;
        }
        return removed;
    }

private:
    const RelationSchema* schema_;
    SetTrie<Value> trie_;
    int size_ = 0;
};

} // namespace pyro
