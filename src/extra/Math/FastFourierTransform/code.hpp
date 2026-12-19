#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
namespace _fft {
template <class T, template <class> class Complex>
class Polynomial : public std::vector<T> {
    static_assert(std::is_floating_point_v<T>);
    struct Cpx {
        T r = 0, i = 0;
        Cpx operator+(Cpx b) const { return {r + b.r, i + b.i}; }
        Cpx operator-(Cpx b) const { return {r - b.r, i - b.i}; }
        Cpx operator*(Cpx b) const { return {r * b.r - i * b.i, r * b.i + i * b.r}; }
    };
    inline static std::vector<Cpx> w{Cpx{}, Cpx{1, 0}};

    static void init(int n) {
        int cur = int(w.size());
        if (cur >= n)
            return;
        w.resize(n);
        const T pi = std::acos(T(-1));
        for (int len = cur; len < n; len *= 2) {
            T ang = pi / len;
            for (int j = 0; j < len; ++j)
                w[len + j] = {std::cos(ang * j), std::sin(ang * j)};
        }
    }

    static void dif(std::vector<Cpx> &a) {
        int n = int(a.size());
        init(n);
        for (int len = n >> 1; len >= 1; len >>= 1) {
            for (int s = 0; s < n; s += len << 1) {
                for (int j = 0; j < len; ++j) {
                    Cpx u = a[s + j], v = a[s + len + j];
                    a[s + j] = u + v;
                    a[s + len + j] = (u - v) * w[len + j];
                }
            }
        }
    }

    static void dit(std::vector<Cpx> &a) {
        int n = int(a.size());
        for (int len = 1; len < n; len <<= 1) {
            for (int s = 0; s < n; s += len << 1) {
                for (int j = 0; j < len; ++j) {
                    Cpx u = a[s + j], tw = w[len + j];
                    Cpx v = a[s + len + j] * Cpx{tw.r, -tw.i};
                    a[s + j] = u + v;
                    a[s + len + j] = u - v;
                }
            }
        }
    }

public:
    using std::vector<T>::vector;

    friend Polynomial operator*(const Polynomial &a, const Polynomial &b) {
        if (a.empty() or b.empty())
            return {};
        int cnt = int(a.size()) + int(b.size()) - 1;
        Polynomial res(cnt);
        if (std::min(a.size(), b.size()) < 48) {
            for (int i = 0; i < int(a.size()); ++i)
                for (int j = 0; j < int(b.size()); ++j)
                    res[i + j] += a[i] * b[j];
            return res;
        }
        int sz = 1;
        while (sz < cnt)
            sz <<= 1;
        std::vector<Cpx> f(sz);
        for (int i = 0; i < int(a.size()); ++i)
            f[i].r = a[i];
        for (int i = 0; i < int(b.size()); ++i)
            f[i].i = b[i];
        dif(f);
        T iv = T(1) / sz, qv = iv * T(0.25);
        f[0] = {f[0].r * f[0].i * iv, 0};
        if (sz >= 2)
            f[1] = {f[1].r * f[1].i * iv, 0};
        for (int len = 2; len < sz; len <<= 1) {
            int hi = len + (len >> 1);
            for (int k = len, p = 3 * len - 1 - k; k < hi; ++k, --p) {
                Cpx u = f[k], v{f[p].r, -f[p].i};
                T sr = u.r + v.r, si = u.i + v.i;
                T dr = u.i - v.i, di = v.r - u.r;
                Cpx c{(sr * dr - si * di) * qv, (sr * di + si * dr) * qv};
                f[k] = c;
                f[p] = {c.r, -c.i};
            }
        }
        dit(f);
        for (int i = 0; i < cnt; ++i) {
            res[i] = f[i].r;
            // res[i] = std::round(res[i]); // 整数系数卷积时可启用。
        }
        return res;
    }
};

} // namespace _fft

using Float = double;
using Poly = _fft::Polynomial<Float, std::complex>;
