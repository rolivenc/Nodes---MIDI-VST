#pragma once
// Deterministic RNG (xoshiro256** seeded by splitmix64).
// Same seed -> same numbers on every compiler / OS, unlike std:: distributions.
#include <cstdint>
#include <vector>
#include <utility>

namespace nodes {

class Rng {
public:
    explicit Rng(uint64_t seed = 0) { reseed(seed); }

    void reseed(uint64_t seed) {
        uint64_t x = seed;
        for (auto& s : state) s = splitmix(x);
    }

    uint64_t next() {
        const uint64_t result = rotl(state[1] * 5, 7) * 9;
        const uint64_t t = state[1] << 17;
        state[2] ^= state[0]; state[3] ^= state[1];
        state[1] ^= state[2]; state[0] ^= state[3];
        state[2] ^= t;
        state[3] = rotl(state[3], 45);
        return result;
    }

    /// [0, 1)
    double random() { return double(next() >> 11) * (1.0 / 9007199254740992.0); }
    double uniform(double a, double b) { return a + (b - a) * random(); }
    /// [0, n)
    int below(int n) { return n <= 0 ? 0 : int(random() * n); }

    template <typename T>
    void shuffle(std::vector<T>& v) {
        for (int i = int(v.size()) - 1; i > 0; --i)
            std::swap(v[size_t(i)], v[size_t(below(i + 1))]);
    }

private:
    static uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    static uint64_t splitmix(uint64_t& x) {
        uint64_t z = (x += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint64_t state[4]{};
};

/// Weighted choice over parallel (item, weight) pairs, in order. Ignores weights <= 0.
template <typename K>
K weightedChoice(Rng& rng, const std::vector<std::pair<K, double>>& items) {
    double total = 0;
    for (auto& kv : items) if (kv.second > 0) total += kv.second;
    K last{};
    bool any = false;
    for (auto& kv : items) if (kv.second > 0) { last = kv.first; any = true; }
    if (!any) return items.empty() ? K{} : items.front().first;
    double r = rng.random() * total;
    for (auto& kv : items) {
        if (kv.second <= 0) continue;
        r -= kv.second;
        if (r <= 0) return kv.first;
    }
    return last;
}

} // namespace nodes
