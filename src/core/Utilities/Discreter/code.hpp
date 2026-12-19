#pragma once
#include "Include.hpp"
// Sorted basis: borrow lvalues and own rvalues.
template<class List>
auto discreteFrom(List&& b) {
    return seq::Op{[t = std::tuple<List>(std::forward<List>(b))](const auto& a) {
        const auto& b = std::get<0>(t);
        const auto fst = b.begin();
        const std::size_t m = b.size();
        std::vector<int> res(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) {
            const auto& x = a[i];
            std::size_t l = 0, len = m;
            while (len > 1) {
                std::size_t h = len >> 1;
                l += fst[l + h - 1] < x ? h : 0;
                len -= h;
            }
            res[i] = int(l + (len and fst[l] < x));
        }
        return res;
    }};
}
