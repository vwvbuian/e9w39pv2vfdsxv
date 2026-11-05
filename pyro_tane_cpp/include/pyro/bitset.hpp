#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>
#include <functional>

namespace pyro {

/**
 * A dynamic bitset over a (possibly growing) universe of column indices.
 *
 * This is the C++ counterpart of java.util.BitSet as used throughout the Java Pyro
 * implementation.  It is intentionally small and does not try to be a full drop-in
 * replacement, but it supports all operations required by Pyro:
 *   - set / clear / test / count / nextSetBit
 *   - set algebra (or / and / andNot / xor / subset / intersects)
 *   - hashing / equality so that it can serve as a map key
 */
class BitSet {
public:
    BitSet() = default;
    explicit BitSet(int nbits) : nbits_(nbits), words_((nbits + 63) / 64, 0) {}

    int nbits() const { return nbits_; }
    int wordCount() const { return static_cast<int>(words_.size()); }
    const std::vector<uint64_t>& words() const { return words_; }
    bool empty() const { return count() == 0; }

    void set(int i) {
        ensureCapacity(i);
        words_[i >> 6] |= (uint64_t(1) << (i & 63));
    }
    void clear(int i) {
        if (i < 0 || i >= nbits_) return;
        words_[i >> 6] &= ~(uint64_t(1) << (i & 63));
    }
    bool test(int i) const {
        return i >= 0 && i < nbits_ && ((words_[i >> 6] >> (i & 63)) & 1ULL) != 0;
    }
    bool get(int i) const { return test(i); }

    int count() const {
        int c = 0;
        for (uint64_t w : words_) c += __builtin_popcountll(w);
        return c;
    }

    int nextSetBit(int from) const {
        if (from < 0) from = 0;
        int wi = from >> 6;
        if (wi >= static_cast<int>(words_.size())) return -1;
        uint64_t word = words_[wi] & (~uint64_t(0) << (from & 63));
        while (true) {
            if (word != 0) return (wi << 6) + __builtin_ctzll(word);
            if (++wi >= static_cast<int>(words_.size())) return -1;
            word = words_[wi];
        }
    }

    void setAll(const BitSet& delta) {
        if (delta.nbits_ > nbits_) ensureCapacity(delta.nbits_ - 1);
        for (int i = delta.nextSetBit(0); i != -1; i = delta.nextSetBit(i + 1)) set(i);
    }

    void flip(int from, int to) {
        if (to > nbits_) ensureCapacity(to - 1);
        for (int i = std::max(0, from); i < to; ++i) {
            if (test(i)) clear(i);
            else set(i);
        }
    }

    void flipAll() { flip(0, nbits_); }

    bool intersects(const BitSet& other) const {
        int n = std::min(static_cast<int>(words_.size()), static_cast<int>(other.words_.size()));
        for (int i = 0; i < n; ++i) if ((words_[i] & other.words_[i]) != 0) return true;
        return false;
    }

    bool isSubsetOf(const BitSet& other) const {
        for (int i = 0; i < static_cast<int>(words_.size()); ++i) {
            uint64_t a = words_[i];
            uint64_t b = i < static_cast<int>(other.words_.size()) ? other.words_[i] : 0ULL;
            if ((a & ~b) != 0) return false;
        }
        return true;
    }

    int intersectionSize(const BitSet& other) const {
        int n = std::min(static_cast<int>(words_.size()), static_cast<int>(other.words_.size()));
        int c = 0;
        for (int i = 0; i < n; ++i) c += __builtin_popcountll(words_[i] & other.words_[i]);
        return c;
    }

    void orWith(const BitSet& other) {
        ensureCapacity(other.nbits_ - 1);
        for (int i = 0; i < other.wordCount(); ++i) words_[i] |= other.words_[i];
    }
    void andWith(const BitSet& other) {
        int n = std::min(wordCount(), other.wordCount());
        for (int i = 0; i < n; ++i) words_[i] &= other.words_[i];
        for (int i = n; i < wordCount(); ++i) words_[i] = 0;
    }
    void andNotWith(const BitSet& other) {
        int n = std::min(wordCount(), other.wordCount());
        for (int i = 0; i < n; ++i) words_[i] &= ~other.words_[i];
    }
    void xorWith(const BitSet& other) {
        ensureCapacity(other.nbits_ - 1);
        for (int i = 0; i < other.wordCount(); ++i) words_[i] ^= other.words_[i];
    }

    std::vector<int> toIntVector() const {
        std::vector<int> out;
        out.reserve(count());
        for (int i = nextSetBit(0); i != -1; i = nextSetBit(i + 1)) out.push_back(i);
        return out;
    }

    bool operator==(const BitSet& o) const {
        int n = std::max(wordCount(), o.wordCount());
        for (int i = 0; i < n; ++i) {
            uint64_t a = i < wordCount() ? words_[i] : 0ULL;
            uint64_t b = i < o.wordCount() ? o.words_[i] : 0ULL;
            if (a != b) return false;
        }
        return true;
    }
    bool operator!=(const BitSet& o) const { return !(*this == o); }

    size_t hash() const {
        size_t h = 1469598103934665603ULL; // FNV-1a offset basis
        for (uint64_t w : words_) {
            h ^= static_cast<size_t>(w);
            h *= 1099511628211ULL;
        }
        return h;
    }

private:
    void ensureCapacity(int index) {
        if (index < 0) return;
        if (index < nbits_) return;
        int newBits = ((index + 64) / 64) * 64;
        words_.resize((newBits + 63) / 64, 0);
        nbits_ = newBits;
    }

    int nbits_ = 0;
    std::vector<uint64_t> words_;
};

struct BitSetHash {
    size_t operator()(const BitSet& b) const { return b.hash(); }
};

struct BitSetEqual {
    bool operator()(const BitSet& a, const BitSet& b) const { return a == b; }
};

} // namespace pyro
