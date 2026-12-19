#pragma once
#include "Include.hpp"

using u64 = unsigned long long;

template <class T>
std::optional<Circle<T>> minimumEnclosingCircle(
    std::vector<Point<T>> ps,
    u64 seed = std::chrono::steady_clock::now().time_since_epoch().count(),
    T eps = T(1e-12)) {
    static_assert(!std::is_integral_v<T>, "MinimumEnclosingCircle needs floating coordinates");
    assert(!(eps < 0));
    assert(ps.size() <= std::size_t(std::numeric_limits<int>::max()));
    if (ps.empty())
        return std::nullopt;
    int n = int(ps.size());
    u64 st = seed;
    for (int i = n - 1; i > 0; --i) {
        st += 0x9e3779b97f4a7c15ULL;
        u64 z = st;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        z ^= z >> 31;
        std::swap(ps[i], ps[z % std::uint64_t(i + 1)]);
    }
    const T mul = T(1) + eps;
    Point<T> o = ps[0];
    T r2 = T(0), lim = T(0);
    auto set = [&](Point<T> c, T d2) {
        o = c;
        r2 = d2;
        lim = d2 * mul;
    };
    auto diam = [&](Point<T> a, Point<T> b) {
        Point<T> c = a + (b - a) / T(2);
        return std::pair<Point<T>, T>{c, c.dist2(a)};
    };
    for (int i = 0; i < n; ++i) {
        if (!(o.dist2(ps[i]) > lim))
            continue;
        set(ps[i], T(0));
        for (int j = 0; j < i; ++j) {
            if (!(o.dist2(ps[j]) > lim))
                continue;
            auto [c0, d0] = diam(ps[i], ps[j]);
            set(c0, d0);
            for (int k = 0; k < j; ++k) {
                if (!(o.dist2(ps[k]) > lim))
                    continue;
                auto u = ps[j] - ps[i], v = ps[k] - ps[i];
                T d = T(2) * u.cross(v);
                // Use an exact zero test even with a tolerant scalar wrapper.
                if (!(d < 0 or d > 0)) {
                    auto [c1, d1] = diam(ps[i], ps[j]);
                    for (auto [cq, dq] : {diam(ps[i], ps[k]), diam(ps[j], ps[k])})
                        if (dq > d1) {
                            c1 = cq;
                            d1 = dq;
                        }
                    set(c1, d1);
                } else {
                    Point<T> c1 = ps[i] + (u.rot90() * v.len2() - v.rot90() * u.len2()) / d;
                    set(c1, c1.dist2(ps[i]));
                }
            }
        }
    }
    // Cover points accepted within eps without changing the computed center.
    r2 = T(0);
    for (auto p : ps)
        r2 = std::max(r2, o.dist2(p));
    return Circle<T>{o, std::sqrt(r2)};
}
