#pragma once
#include "Include.hpp"

template <class T>
std::vector<int> twoPointerWithPolarSorting(std::vector<Vec<T>>& a) {
    int n = int(a.size());
    for (const auto& v : a) {
        assert(v != Vec<T>::O);
    }
    auto mid = std::stable_partition(a.begin(), a.end(),
                                     [](const Vec<T>& v) { return !v.half(); });
    auto cmp = [](const Vec<T>& x, const Vec<T>& y) {
        return x.cross(y) > 0;
    };
    std::stable_sort(a.begin(), mid, cmp);
    std::stable_sort(mid, a.end(), cmp);
    auto same = [](const Vec<T>& x, const Vec<T>& y) {
        return x.cross(y) == 0 and x.dot(y) > 0;
    };
    std::vector<int> ans(n);
    for (int l = 0, r = 0; l < n;) {
        int nxt = l + 1;
        while (nxt < n and same(a[l], a[nxt])) {
            ++nxt;
        }
        r = std::max(r, nxt);
        while (r < l + n) {
            int j = r >= n ? r - n : r;
            auto c = a[l].cross(a[j]);
            if (c < 0 or (c == 0 and a[l].dot(a[j]) <= 0)) {
                break;
            }
            ++r;
        }
        int res = r == l + n ? -1 : (r >= n ? r - n : r);
        for (int i = l; i < nxt; ++i) {
            ans[i] = res == -1 ? i : res;
        }
        l = nxt;
    }
    return ans;
}
