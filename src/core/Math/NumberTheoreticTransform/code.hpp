#pragma once
#include "Include.hpp"

// SNIPPET BEGIN
namespace _ntt {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// Z must have a compile-time fixed prime modulus.
constexpr auto root() {
    using V = Z::ValueType;
    constexpr V p = Z::getMod();
    static_assert(p >= 2, "NTT modulus must be at least 2");
    if (p == 2) return V(1);
    std::array<V, 20> div{};
    int cnt = 0;
    V x = p - 1;
    for (V i = 2; i <= x / i; ++i) {
        if (x % i != 0) continue;
        div[cnt++] = i;
        while (x % i == 0) x /= i;
    }
    if (x > 1) div[cnt++] = x;
    for (V g = 2; g < p; ++g) {
        bool ok = true;
        for (int i = 0; i < cnt and ok; ++i)
            ok = Z(g).power((p - 1) / div[i]) != Z(1);
        if (ok) return g;
    }
    return V(0);
}

struct Poly : public std::vector<Z> {
    static constexpr auto P = Z::getMod();
    static constexpr auto G = root();
    static_assert(G != 0, "NTT primitive root not found");
    static constexpr bool FAST = sizeof(Z::ValueType) <= 4 and P > 2 and P < (1 << 30) and P % 2 == 1;
    static_assert(!FAST or sizeof(Z) == sizeof(u32));
    static constexpr u32 M = FAST ? u32(P) : 1u, M2 = M * 2;

    struct Tw {
        u32 w1, p1, w2, p2, w3, p3;
    };
    struct T2 {
        u32 w, p;
    };
    inline static u32 im = 1, imp = 0, iim = 1, iimp = 0;
    inline static std::array<u32, 30> r2{}, ir2{}, r3{}, ir3{};
    inline static std::vector<Tw> fw, bw;
    inline static std::vector<T2> fw2, bw2;
    inline static std::vector<u32> buf;
    inline static std::vector<Z> w, iw, invs{0, 1};

    static constexpr u32 norm(u32 x) noexcept { return x >= M ? x - M : x; }
    static constexpr u32 cut(u32 x) noexcept { return x >= M2 ? x - M2 : x; }
    static constexpr u32 bar(u32 x) noexcept { return u32((u64(x) << 32) / M); }
    static constexpr u32 mul(u32 a, u32 b) noexcept { return u32(u64(a) * b % M); }
    static constexpr u32 shp(u32 a, u32 b, u32 bp) noexcept {
        return a * b - u32((u64(a) * bp) >> 32) * M;
    }

    static bool canTransform(int n) {
        return n > 0 and (n & (n - 1)) == 0 and (P - 1) % n == 0;
    }

    static int up2(int n) {
        int s = 1;
        while (s < n)
            s <<= 1;
        return s;
    }

    static void init() {
        int rk = __builtin_ctz(FAST ? M - 1 : 2u);
        std::array<u32, 30> rt{}, irt{};
        Z base = Z(G).power((P - 1) >> rk);
        rt[rk] = u32(base.val());
        irt[rk] = u32(base.inv().val());
        for (int i = rk; i > 0; --i) {
            rt[i - 1] = mul(rt[i], rt[i]);
            irt[i - 1] = mul(irt[i], irt[i]);
        }
        if (rk >= 2) {
            im = rt[2];
            iim = irt[2];
        }
        imp = bar(im);
        iimp = bar(iim);
        u32 p = 1, ip = 1;
        for (int i = 0; i <= rk - 2; ++i) {
            r2[i] = mul(rt[i + 2], p);
            ir2[i] = mul(irt[i + 2], ip);
            p = mul(p, irt[i + 2]);
            ip = mul(ip, rt[i + 2]);
        }
        p = ip = 1;
        for (int i = 0; i <= rk - 3; ++i) {
            r3[i] = mul(rt[i + 3], p);
            ir3[i] = mul(irt[i + 3], ip);
            p = mul(p, irt[i + 3]);
            ip = mul(ip, rt[i + 3]);
        }
    }

    static void fit(int lim) {
        if (int(fw.size()) >= lim)
            return;
        if (fw.empty())
            init();
        int old = int(fw.size());
        fw.resize(lim);
        bw.resize(lim);
        u32 r = old ? mul(fw[old - 1].w1, r3[__builtin_ctz(~u32(old - 1))]) : 1;
        u32 ir = old ? mul(bw[old - 1].w1, ir3[__builtin_ctz(~u32(old - 1))]) : 1;
        for (int s = old; s < lim; ++s) {
            u32 s2 = mul(r, r), s3 = mul(s2, r);
            u32 is2 = mul(ir, ir), is3 = mul(is2, ir);
            fw[s] = {r, bar(r), s2, bar(s2), s3, bar(s3)};
            bw[s] = {ir, bar(ir), is2, bar(is2), is3, bar(is3)};
            if (s + 1 < lim) {
                int z = __builtin_ctz(~u32(s));
                r = mul(r, r3[z]);
                ir = mul(ir, ir3[z]);
            }
        }
    }

    static void fit2(int lim) {
        if (int(fw2.size()) >= lim)
            return;
        int old = int(fw2.size());
        fw2.resize(lim);
        bw2.resize(lim);
        u32 r = old ? mul(fw2[old - 1].w, r2[__builtin_ctz(~u32(old - 1))]) : 1;
        u32 ir = old ? mul(bw2[old - 1].w, ir2[__builtin_ctz(~u32(old - 1))]) : 1;
        for (int s = old; s < lim; ++s) {
            fw2[s] = {r, bar(r)};
            bw2[s] = {ir, bar(ir)};
            if (s + 1 < lim) {
                int z = __builtin_ctz(~u32(s));
                r = mul(r, r2[z]);
                ir = mul(ir, ir2[z]);
            }
        }
    }

    // Separate __restrict__ params + multiple-of-4 trip count lets GCC/Clang -O2 auto-vectorize.
    template <bool Vec>
    static void dif4(u32 *__restrict__ x0p, u32 *__restrict__ x1p,
                     u32 *__restrict__ x2p, u32 *__restrict__ x3p,
                     int p, Tw tw, u32 qi, u32 qip) noexcept {
        int lim = Vec ? (p & ~3) : p;
        for (int i = 0; i < lim; ++i) {
            u32 x0 = cut(x0p[i]), x1 = shp(x1p[i], tw.w1, tw.p1);
            u32 x2 = shp(x2p[i], tw.w2, tw.p2), x3 = shp(x3p[i], tw.w3, tw.p3);
            u32 a02 = cut(x0 + x2), a0m2 = cut(x0 + M2 - x2);
            u32 a13 = cut(x1 + x3), a1n = shp(x1 + M2 - x3, qi, qip);
            x0p[i] = a02 + a13;
            x1p[i] = a02 + M2 - a13;
            x2p[i] = a0m2 + a1n;
            x3p[i] = a0m2 + M2 - a1n;
        }
    }

    template <bool Vec>
    static void dit4(u32 *__restrict__ x0p, u32 *__restrict__ x1p,
                     u32 *__restrict__ x2p, u32 *__restrict__ x3p,
                     int p, Tw tw, u32 qi, u32 qip) noexcept {
        int lim = Vec ? (p & ~3) : p;
        for (int i = 0; i < lim; ++i) {
            u32 x0 = x0p[i], x1 = x1p[i], x2 = x2p[i], x3 = x3p[i];
            u32 t0 = cut(x0 + x1), t1 = cut(x0 + M2 - x1);
            u32 t2 = cut(x2 + x3), t3 = shp(x2 + M2 - x3, qi, qip);
            x0p[i] = cut(t0 + t2);
            x1p[i] = shp(t1 + t3, tw.w1, tw.p1);
            x2p[i] = shp(t0 + M2 - t2, tw.w2, tw.p2);
            x3p[i] = shp(t1 + M2 - t3, tw.w3, tw.p3);
        }
    }

    static void initW(int r) {
        assert(canTransform(r));
        if (static_cast<int>(w.size()) >= r)
            return;
        w.assign(r, 0);
        iw.assign(r, 0);
        w[r >> 1] = iw[r >> 1] = 1;
        Z s = Z(G).power((P - 1) / r), is = s.inv();
        for (int i = r / 2 + 1; i < r; ++i) {
            w[i] = w[i - 1] * s;
            iw[i] = iw[i - 1] * is;
        }
        for (int i = r / 2 - 1; i > 0; --i) {
            w[i] = w[i * 2];
            iw[i] = iw[i * 2];
        }
    }

    static void invN(int n) {
        assert(n < P);
        int old = int(invs.size());
        if (old > n)
            return;
        invs.resize(n + 1);
        for (int i = old; i <= n; ++i)
            invs[i] = invs[P % i] * (P - P / i);
    }

    static void trim(Poly &a) {
        while (!a.empty() and a.back() == Z(0))
            a.pop_back();
    }

    static void dot(Poly &a, const Poly &b) {
        for (int i = 0; i < int(a.size()); ++i)
            a[i] *= b[i];
    }

    static void mulD(Poly &a, const Poly &bd) {
        dft(a);
        dot(a, bd);
        idft(a);
    }

    // Shared Newton inverse step: lift g from mod x^h to mod x^min(2h, m) reusing gd = dft(g).
    static void lift(Poly &g, const Poly &fd, const Poly &gd, int h, int m) {
        int k = h << 1;
        Poly t = fd;
        dot(t, gd);
        idft(t);
        std::fill_n(t.begin(), h, Z(0));
        mulD(t, gd);
        int lim = std::min(k, m);
        g.resize(lim);
        for (int i = h; i < lim; ++i)
            g[i] = -t[i];
    }

    friend void dft(Poly &a) {
        const int n = int(a.size());
        if (n <= 1)
            return;
        assert(canTransform(n));
        if constexpr (FAST) {
            // Z (ModuloInteger<int, P>) is a 4-byte trivially-copyable wrapper holding [0, P).
            fit(std::max(1, n >> 2));
            buf.resize(n);
            u32 *d = buf.data();
            std::memcpy(d, a.data(), std::size_t(n) * sizeof(u32));
            const u32 qi = im, qip = imp;
            const Tw *tw = fw.data();
            int len = n;
            for (; len >= 16; len >>= 2) {
                int p = len >> 2;
                for (int s = 0, lim = n / len; s < lim; ++s) {
                    u32 *x = d + s * len;
                    dif4<true>(x, x + p, x + 2 * p, x + 3 * p, p, tw[s], qi, qip);
                }
            }
            if (len >= 4) {
                int p = len >> 2;
                for (int s = 0, lim = n / len; s < lim; ++s) {
                    u32 *x = d + s * len;
                    dif4<false>(x, x + p, x + 2 * p, x + 3 * p, p, tw[s], qi, qip);
                }
                len >>= 2;
            }
            if (len == 2) {
                fit2(n >> 1);
                const T2 *t2 = fw2.data();
                for (int s = 0, lim = n >> 1; s < lim; ++s) {
                    u32 *x = d + (s << 1);
                    u32 x0 = cut(x[0]), x1 = shp(x[1], t2[s].w, t2[s].p);
                    x[0] = norm(cut(x0 + x1));
                    x[1] = norm(cut(x0 + M2 - x1));
                }
            } else {
                for (int i = 0; i < n; ++i)
                    d[i] = norm(cut(d[i]));
            }
            std::memcpy(static_cast<void *>(a.data()), d, std::size_t(n) * sizeof(u32));
            return;
        }
        initW(n);
        for (int k = n >> 1; k; k >>= 1)
            for (int i = 0; i < n; i += k << 1)
                for (int j = 0; j < k; ++j) {
                    Z u = a[i + j], v = a[i + j + k];
                    a[i + j] = u + v;
                    a[i + j + k] = (u - v) * w[k + j];
                }
    }

    friend void idft(Poly &a) {
        const int n = int(a.size());
        if (n <= 1)
            return;
        assert(canTransform(n));
        if constexpr (FAST) {
            fit(std::max(1, n >> 2));
            buf.resize(n);
            u32 *d = buf.data();
            std::memcpy(d, a.data(), std::size_t(n) * sizeof(u32));
            const u32 qi = iim, qip = iimp;
            const Tw *tw = bw.data();
            int len = 1;
            if (__builtin_ctz(n) & 1) {
                fit2(n >> 1);
                const T2 *t2 = bw2.data();
                for (int s = 0, lim = n >> 1; s < lim; ++s) {
                    u32 *x = d + (s << 1);
                    u32 x0 = cut(x[0]), x1 = cut(x[1]);
                    x[0] = cut(x0 + x1);
                    x[1] = shp(x0 + M2 - x1, t2[s].w, t2[s].p);
                }
                len = 2;
            }
            if (len < n and len < 4) {
                int p = len;
                len <<= 2;
                for (int s = 0, lim = n / len; s < lim; ++s) {
                    u32 *x = d + s * len;
                    dit4<false>(x, x + p, x + 2 * p, x + 3 * p, p, tw[s], qi, qip);
                }
            }
            while (len < n) {
                int p = len;
                len <<= 2;
                for (int s = 0, lim = n / len; s < lim; ++s) {
                    u32 *x = d + s * len;
                    dit4<true>(x, x + p, x + 2 * p, x + 3 * p, p, tw[s], qi, qip);
                }
            }
            u32 iv = M - (M - 1) / u32(n), ivp = bar(iv);
            for (int i = 0; i < n; ++i)
                d[i] = norm(shp(d[i], iv, ivp));
            std::memcpy(static_cast<void *>(a.data()), d, std::size_t(n) * sizeof(u32));
            return;
        }
        initW(n);
        for (int k = 1; k < n; k <<= 1)
            for (int i = 0; i < n; i += k << 1)
                for (int j = 0; j < k; ++j) {
                    Z u = a[i + j], v = a[i + j + k] * iw[k + j];
                    a[i + j] = u + v;
                    a[i + j + k] = u - v;
                }
        a *= P - (P - 1) / n;
    }

public:
    using std::vector<Z>::vector;

    Poly mod(int k) const {
        assert(k >= 0);
        Poly p(this->begin(), this->begin() + std::min(k, int(this->size())));
        p.resize(k);
        return p;
    }

    Poly mulxk(int k) const {
        assert(k >= 0);
        Poly b = *this;
        b.insert(b.begin(), k, 0);
        return b;
    }

    Poly divxk(int k) const {
        assert(k >= 0);
        if (static_cast<int>(this->size()) <= k)
            return Poly{};
        return Poly(this->begin() + k, this->end());
    }

    Z whenXis(Z x) const {
        Z res = 0;
        for (auto it = this->rbegin(); it != this->rend(); ++it)
            res = res * x + *it;
        return res;
    }

    Poly &operator+=(const Poly &b) & {
        if (this->size() < b.size())
            this->resize(b.size());
        for (int i = 0; i < int(b.size()); ++i)
            (*this)[i] += b[i];
        return *this;
    }

    Poly &operator-=(const Poly &b) & {
        if (this->size() < b.size())
            this->resize(b.size());
        for (int i = 0; i < int(b.size()); ++i)
            (*this)[i] -= b[i];
        return *this;
    }

    Poly &operator*=(const Poly &b) & { return *this = *this * b; }

    Poly &operator*=(Z b) & {
        for (auto &v : *this)
            v *= b;
        return *this;
    }

    Poly &operator/=(Z b) & { return *this *= b.inv(); }

    friend Poly operator+(Poly a, const Poly &b) { return a += b; }
    friend Poly operator-(Poly a, const Poly &b) { return a -= b; }
    friend Poly operator-(Poly a) {
        for (auto &v : a)
            v = -v;
        return a;
    }
    friend Poly operator*(Z a, Poly b) { return b *= a; }
    friend Poly operator*(Poly a, Z b) { return a *= b; }
    friend Poly operator/(Poly a, Z b) { return a /= b; }

    friend Poly operator*(const Poly &a, const Poly &b) {
        if (a.empty() or b.empty())
            return {};
        int n = int(a.size() + b.size() - 1), s = up2(n);
        if (!canTransform(s) or std::min(a.size(), b.size()) < 48) {
            Poly p(n);
            for (int i = 0; i < int(a.size()); ++i)
                for (int j = 0; j < int(b.size()); ++j)
                    p[i + j] += a[i] * b[j];
            return p;
        }
        Poly f = a.mod(s);
        dft(f);
        if (&a == &b) {
            dot(f, f);
        } else {
            Poly g = b.mod(s);
            dft(g);
            dot(f, g);
        }
        idft(f);
        f.resize(n);
        return f;
    }

    friend Poly operator/(Poly a, Poly b) {
        trim(a);
        trim(b);
        assert(!b.empty());
        if (a.size() < b.size())
            return {};
        if (b.size() == 1)
            return a / b[0];
        int na = int(a.size()), nb = int(b.size()), qn = na - nb + 1;
        Poly ra(qn), rb(std::min(qn, nb));
        for (int i = 0; i < qn; ++i)
            ra[i] = a[na - 1 - i];
        for (int i = 0; i < int(rb.size()); ++i)
            rb[i] = b[nb - 1 - i];
        Poly q = (ra * rb.inv(qn)).mod(qn);
        std::reverse(q.begin(), q.end());
        return q;
    }

    friend std::pair<Poly, Poly> divMod(Poly a, Poly b) {
        trim(a);
        trim(b);
        assert(!b.empty());
        if (a.size() < b.size())
            return {{}, a};
        if (b.size() == 1)
            return {a / b[0], {}};
        Poly q = a / b, qb = q * b, r(b.size() - 1);
        for (int i = 0; i < int(r.size()); ++i)
            r[i] = a[i] - qb[i];
        trim(r);
        return {q, r};
    }

    friend Poly operator%(const Poly &a, const Poly &b) { return divMod(a, b).second; }

    Poly deriv() const {
        int n = int(this->size());
        if (n <= 1)
            return {};
        Poly p(n - 1);
        for (int i = 1; i < n; ++i)
            p[i - 1] = i * (*this)[i];
        return p;
    }

    Poly integr() const {
        int n = int(this->size());
        invN(n);
        Poly p(n + 1);
        for (int i = 0; i < n; ++i)
            p[i + 1] = (*this)[i] * invs[i + 1];
        return p;
    }

    Poly inv(int m = -1) const {
        const int n = int(this->size());
        m = m < 0 ? n : m;
        if (m == 0)
            return {};
        assert(n > 0 and (*this)[0] != Z(0));
        Poly g{(*this)[0].inv()};
        if (canTransform(up2(m))) {
            for (int h = 1; h < m; h <<= 1) {
                int k = h << 1;
                Poly fd = mod(k), gd = g.mod(k);
                dft(fd);
                dft(gd);
                lift(g, fd, gd, h, m);
            }
            return g;
        }
        for (int k = 2; k / 2 < m; k <<= 1) {
            Poly q = (mod(k) * g).mod(k);
            for (auto &v : q)
                v = -v;
            q[0] += 2;
            g = (g * q).mod(k);
        }
        return g.mod(m);
    }

    Poly ln(int m = -1) const {
        m = m < 0 ? int(this->size()) : m;
        assert(m <= P);
        if (m == 0)
            return {};
        assert(!this->empty() and (*this)[0] == Z(1));
        return (mod(m).deriv() * inv(m - 1)).mod(m - 1).integr();
    }

    Poly exp(int m = -1) const {
        m = m < 0 ? int(this->size()) : m;
        assert(m <= P);
        if (m == 0)
            return {};
        assert(this->empty() or (*this)[0] == Z(0));
        if (m == 1)
            return {1};
        if (canTransform(up2(m))) {
            invN(m - 1);
            Poly a = mod(m), da = a.deriv(), f{1}, g{1}, fd{1};
            for (int h = 1; h < m; h <<= 1) {
                int k = h << 1;
                Poly t = da.mod(h);
                t[h - 1] = 0;
                mulD(t, fd);
                Poly u(k);
                u[0] = -t[h - 1];
                for (int j = 0; j < h - 1; ++j)
                    u[j + 1] = f[j + 1] * (j + 1) - t[j];
                Poly gd = g.mod(k);
                dft(gd);
                mulD(u, gd);
                t.assign(k, 0);
                int lim = std::min(h, m - h);
                for (int j = 0; j < lim; ++j)
                    t[j] = a[h + j] - u[j] * invs[h + j];
                u = f.mod(k);
                dft(u);
                mulD(t, u);
                f.resize(k);
                std::copy_n(t.begin(), h, f.begin() + h);
                if (k >= m)
                    break;
                fd = f;
                dft(fd);
                lift(g, fd, gd, h, k);
            }
            return f.mod(m);
        }
        Poly p{1};
        for (int k = 1; k < m;) {
            k = std::min(2 * k, m);
            p = (p * (Poly{1} - p.ln(k) + mod(k))).mod(k);
        }
        return p.mod(m);
    }

    Poly power(long long k, int m = -1) const {
        m = m < 0 ? int(this->size()) : m;
        assert(0 <= k and m <= P);
        if (m == 0)
            return {};
        if (k < 6) {
            Poly p = mod(m), ans{1};
            for (; k; k /= 2) {
                if (k & 1)
                    ans = (ans * p).mod(m);
                p = (p * p).mod(m);
            }
            return ans.mod(m);
        }
        int i = 0;
        while (i < int(this->size()) and (*this)[i] == Z{})
            ++i;
        if (i == int(this->size()) or __int128(k) * i >= m)
            return Poly(m, Z{});
        Z v = (*this)[i];
        Poly f = divxk(i) / v;
        int d = int(i * k);
        return (f.ln(m - d) * Z(k)).exp(m - d).mulxk(d) * v.power(k);
    }

    Poly sqrt(int m = -1) const {
        m = m < 0 ? int(this->size()) : m;
        if (m == 0)
            return {};
        assert(!this->empty() and (*this)[0] == Z(1));
        if (m == 1)
            return {1};
        const Z inv2 = Z(1) / 2;
        if (canTransform(up2(m))) {
            Poly f = mod(m), p{1}, g{1}, pd{1};
            for (int h = 1; h < m; h <<= 1) {
                int k = h << 1;
                Poly s = pd;
                dot(s, s);
                idft(s);
                Poly t(k);
                for (int i = 0; i < h; ++i)
                    t[i] = (h + i < m ? f[h + i] : Z(0)) - (s[i] - f[i]);
                Poly gd = g.mod(k);
                dft(gd);
                mulD(t, gd);
                p.resize(k);
                for (int i = 0; i < h; ++i)
                    p[h + i] = t[i] * inv2;
                if (k >= m)
                    break;
                pd = p;
                dft(pd);
                lift(g, pd, gd, h, k);
            }
            return p.mod(m);
        }
        Poly p{1};
        for (int k = 1; k < m;) {
            k = std::min(2 * k, m);
            p = (p + (mod(k) * p.inv(k)).mod(k)) * inv2;
        }
        return p.mod(m);
    }

    template <class Input>
    friend Input &operator>>(Input &is, Poly &a) {
        for (auto &x : a)
            is >> x;
        return is;
    }

    template <class Output>
    friend Output &operator<<(Output &os, const Poly &a) {
        for (int i = 0; i < int(a.size()); ++i) {
            if (i)
                os << ' ';
            os << a[i];
        }
        return os;
    }

    static Poly prod(const std::vector<Poly> &p) {
        if (p.empty())
            return {1};
        if (p.size() == 1)
            return p[0];
        if (p.size() == 2)
            return p[0] * p[1];
        std::vector<Poly> pool = p;
        auto cmp = [&](int a, int b) {
            return pool[a].size() > pool[b].size();
        };
        std::priority_queue<int, std::vector<int>, decltype(cmp)> pq(cmp);
        for (int i = 0; i < int(pool.size()); ++i)
            pq.push(i);
        while (pq.size() > 1) {
            int a = pq.top();
            pq.pop();
            int b = pq.top();
            pq.pop();
            pool[a] = pool[a] * pool[b];
            pool[b].clear();
            pq.push(a);
        }
        return pool[pq.top()];
    }
};

} // namespace _ntt

using Poly = _ntt::Poly;
