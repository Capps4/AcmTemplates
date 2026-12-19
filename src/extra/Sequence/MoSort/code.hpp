#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
// 0-based half-open query [l, r); id is the original query index.
struct Query {
    int l, r, id;

    Query(int l, int r, int id) : l(l), r(r), id(id) {}

};

class MoSort {
    int b;
    std::uint64_t inv;

    int blk(int x) const {
        assert(x >= 0);
        return int((static_cast<unsigned __int128>(std::uint32_t(x)) * inv) >> 63);
    }

public:
    MoSort(int n, int q) : b(1), inv(1ULL << 63) {
        assert(n >= 0 and q >= 0);
        b = std::max(1, int(n / std::sqrt(double(std::max(1, q)))));
        inv = ((1ULL << 63) + std::uint64_t(b) - 1) / std::uint64_t(b);
    }

    bool operator()(const Query &x, const Query &y) const {
        int l = blk(x.l), r = blk(y.l);
        if (l != r)
            return l < r;
        return (l & 1) == 0 ? x.r < y.r : x.r > y.r;
    }
};
