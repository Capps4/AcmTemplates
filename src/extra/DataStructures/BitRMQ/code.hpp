#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T, class Cmp = std::less<T>>
class BitRMQ {
    static constexpr int B = 64;
    using U = std::uint64_t;
    const int n, m;
    Cmp cmp;
    std::vector<T> ini, st{};
    std::vector<U> stk;

    const T& best(const T& x, const T& y) const { return cmp(y, x) ? y : x; }

public:
    explicit BitRMQ(const std::vector<T>& v, Cmp c = {})
        : n(int(v.size())), m(n == 0 ? 0 : (n - 1) / B + 1), cmp(std::move(c)), ini(v), stk(n) {
        if (n == 0)
            return;
        int lg = 31 - __builtin_clz(unsigned(m));
        st.resize(std::size_t(lg + 1) * m);
        for (int b = 0, l = 0; l < n; ++b, l += B) {
            int r = std::min(n, l + B);
            U s = 0;
            for (int j = l; j < r; ++j) {
                while (s != 0) {
                    int top = 63 - __builtin_clzll(s);
                    if (!cmp(ini[j], ini[l + top]))
                        break;
                    s ^= U(1) << top;
                }
                s |= U(1) << (j - l);
                stk[j] = s;
            }
            st[b] = ini[l + __builtin_ctzll(s)];
        }
        for (int j = 1; j <= lg; ++j) {
            int off = (j - 1) * m, cur = j * m, step = 1 << (j - 1), lim = m - (1 << j);
            for (int i = 0; i <= lim; ++i)
                st[cur + i] = best(st[off + i], st[off + i + step]);
        }
    }

    T operator()(int l, int r) const {
        assert(0 <= l and l < r and r <= n);
        int lb = l >> 6, rb = (r - 1) >> 6;
        if (lb == rb)
            return ini[l + __builtin_ctzll(stk[r - 1] >> (l & 63))];
        const T& pre = ini[l + __builtin_ctzll(stk[(lb << 6) | 63] >> (l & 63))];
        const T& suf = ini[(rb << 6) + __builtin_ctzll(stk[r - 1])];
        T ans = best(pre, suf);
        int lo = lb + 1, hi = rb;
        if (lo < hi) {
            int k = 31 - __builtin_clz(unsigned(hi - lo));
            int off = k * m;
            ans = best(ans, best(st[off + lo], st[off + hi - (1 << k)]));
        }
        return ans;
    }
};
