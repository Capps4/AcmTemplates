#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T>
T linearRecurrence(const std::vector<T> &a, const std::vector<T> &c,
                   std::uint64_t k) {
    assert(c.size() <= std::size_t(std::numeric_limits<int>::max() / 2));
    assert(a.size() >= c.size());
    int n = int(c.size());
    if (k < a.size())
        return a[std::size_t(k)];
    if (n == 0)
        return T{};
    std::vector<T> p(n), q(n + 1), np(n), nq(n + 1), mq(n + 1);
    q[0] = T(1);
    for (int i = 0; i < n; ++i)
        q[i + 1] = -c[i];
    for (int i = 0; i < n; ++i) {
        T s = a[i];
        for (int j = 1; j <= i; ++j)
            s += q[j] * a[i - j];
        p[i] = s;
    }
    while (k != 0) {
        for (int i = 0; i <= n; ++i)
            mq[i] = (i & 1) ? -q[i] : q[i];
        if (k == 1)
            return n == 1 ? p[0] * mq[1] : p[0] * mq[1] + p[1] * mq[0];
        int par = int(k & 1);
        for (int t = 0; t < n; ++t) {
            int s = (t << 1) | par;
            int lo = std::max(0, s - n), hi = std::min(n - 1, s);
            T sum{};
            for (int i = lo; i <= hi; ++i)
                sum += p[i] * mq[s - i];
            np[t] = sum;
        }
        for (int t = 0; t <= n; ++t) {
            T s{};
            int lim = std::min(t, n - t);
            for (int d = 1; d <= lim; ++d)
                s += q[t - d] * mq[t + d];
            nq[t] = q[t] * mq[t] + s + s;
        }
        p.swap(np);
        q.swap(nq);
        k >>= 1;
    }
    return p[0];
}

template <class T>
std::vector<T> berlekampMassey(const std::vector<T> &a) {
    static_assert(!std::is_integral_v<T>, "Berlekamp-Massey needs a field");
    assert(a.size() <= std::size_t(std::numeric_limits<int>::max() / 2));
    std::vector<T> c{T(1)}, b{T(1)};
    int n = 0, m = 1;
    T id = T(1);
    for (int i = 0; i < int(a.size()); ++i) {
        T v = a[i];
        for (int j = 1; j <= n; ++j)
            v += c[j] * a[i - j];
        if (v == T{}) {
            ++m;
            continue;
        }
        bool grow = 2 * n <= i;
        std::vector<T> pre;
        if (grow)
            pre = c;
        T q = v * id;
        if (c.size() < b.size() + m)
            c.resize(b.size() + m);
        for (int j = 0; j < int(b.size()); ++j)
            c[j + m] -= q * b[j];
        if (grow) {
            n = i + 1 - n;
            b = std::move(pre);
            id = T(1) / v;
            m = 1;
        } else {
            ++m;
        }
    }
    c.resize(n + 1);
    c.erase(c.begin());
    for (auto &x : c)
        x = -x;
    return c;
}
