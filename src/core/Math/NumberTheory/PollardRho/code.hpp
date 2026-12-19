#pragma once
#include "Include.hpp"

// SNIPPET BEGIN
template <class T>
class PollardRho {
    static_assert(std::is_integral_v<T> and !std::is_same_v<T, bool> and sizeof(T) <= 8);
    using U = std::make_unsigned_t<T>;
    using U64 = std::uint64_t;
    using U128 = unsigned __int128;
    std::mt19937_64 rng;
    MillerRabin<T> mr{};

    struct Mont {
        U64 n, inv, one;
        explicit Mont(U64 m) : n(m), inv(m), one(U64(-m) % m) {
            for (int i = 0; i < 5; ++i)
                inv *= 2 - n * inv;
        }
        U64 mul(U64 a, U64 b) const {
            U128 x = U128(a) * b;
            U64 lo = U64(x), hi = U64(x >> 64);
            U64 m = U64((U128(lo * inv) * n) >> 64);
            return hi >= m ? hi - m : n - (m - hi);
        }
    };

public:
    explicit PollardRho(
        std::uint64_t seed = std::chrono::steady_clock::now().time_since_epoch().count())
        : rng(seed) {}

    // Returns n iff n is prime; otherwise always a proper factor in [2, n).
    T findFactor(T a) {
        assert(a >= 2);
        U64 n = U64(U(a));
        for (U64 p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL, 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
            if (n % p == 0)
                return T(p);
        }
        if (mr(a))
            return a;
        Mont mt(n);
        for (;;) {
            U64 c = rng() % (n - 1) + 1, y = rng() % (n - 1) + 1;
            auto step = [&](U64 x) {
                x = mt.mul(x, x);
                return x >= n - c ? x - (n - c) : x + c;
            };
            U64 g = 1, x = 0, ys = 0;
            int bat = 0;
            for (int len = 1; g == 1 and len <= (1 << 20); len <<= 1) {
                x = y;
                for (int off = 0; off < len and g == 1; off += 128) {
                    ys = y;
                    U64 mulv = mt.one;
                    bat = std::min(128, len - off);
                    for (int i = 0; i < bat; ++i) {
                        y = step(y);
                        U64 dif = x > y ? x - y : y - x;
                        U64 nxt = mt.mul(mulv, dif);
                        if (nxt == 0) {
                            g = std::gcd(mulv, n);
                            if (g == 1)
                                g = n;
                            bat = i + 1;
                            break;
                        }
                        mulv = nxt;
                    }
                    if (g == 1)
                        g = std::gcd(mulv, n);
                }
            }
            if (g == n) {
                for (int i = 0; i < bat; ++i) {
                    ys = step(ys);
                    g = std::gcd(x > ys ? x - ys : ys - x, n);
                    if (g > 1)
                        break;
                }
            }
            if (g > 1 and g < n)
                return T(g);
        }
    }

    std::vector<std::pair<T, int>> primeFactorize(T x) {
        assert(x >= 1);
        std::vector<T> ps, stk;
        if (x > 1)
            stk.push_back(x);
        while (!stk.empty()) {
            x = stk.back();
            stk.pop_back();
            T p = findFactor(x);
            if (p == x)
                ps.push_back(x);
            else {
                stk.push_back(p);
                stk.push_back(x / p);
            }
        }
        std::sort(ps.begin(), ps.end());
        std::vector<std::pair<T, int>> fs;
        for (T p : ps) {
            if (fs.empty() or fs.back().first != p)
                fs.emplace_back(p, 1);
            else
                ++fs.back().second;
        }
        return fs;
    }
};

inline PollardRho<long long> rho;
