#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
/*
维基百科 :
n < 4e9, primes = [2, 7, 61]
n < 3e14, primes = [2, 3, 5, 7, 11, 13, 17]
n < 3e18, primes = [2, 3, 5, 7, 11, 13, 17, 19, 23]
n < 3e23, primes = [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37]
*/
// 上面是原版基底范围注释；当前 64 位分支使用下面七个确定性基底覆盖完整范围。
template <class T>
class MillerRabin {
    static_assert(std::is_integral_v<T> and !std::is_same_v<T, bool> and sizeof(T) <= 8);
    using U = std::make_unsigned_t<T>;
    using U64 = std::uint64_t;
    using U128 = unsigned __int128;

    // Subtraction-form 64-bit Montgomery multiplication: exact for all odd n < 2^64.
    struct Mont {
        U64 n, inv, one, r2;
        constexpr explicit Mont(U64 m) : n(m), inv(m), one(U64(-m) % m), r2(U64(-U128(m) % m)) {
            for (int i = 0; i < 5; ++i)
                inv *= 2 - n * inv;
        }
        constexpr U64 mul(U64 a, U64 b) const {
            U128 x = U128(a) * b;
            U64 lo = U64(x), hi = U64(x >> 64);
            U64 m = U64((U128(lo * inv) * n) >> 64);
            return hi >= m ? hi - m : n - (m - hi);
        }
        constexpr U64 to(U64 a) const {
            return mul(a, r2);
        }
        constexpr U64 pow(U64 base, U64 exp) const {
            U64 res = one;
            for (; exp; exp >>= 1) {
                if (exp & 1)
                    res = mul(res, base);
                base = mul(base, base);
            }
            return res;
        }
    };

    static constexpr std::uint32_t p32(std::uint32_t base, std::uint32_t exp, std::uint32_t mod) {
        std::uint32_t res = 1;
        for (; exp; exp >>= 1) {
            if (exp & 1)
                res = std::uint32_t(U64(res) * base % mod);
            base = std::uint32_t(U64(base) * base % mod);
        }
        return res;
    }

public:
    // Deterministic throughout the input type's complete 32/64-bit range.
    constexpr bool operator()(T v) const {
        if (v < 2)
            return false;
        U64 n = U64(U(v));
        for (U64 p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL, 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
            if (n % p == 0)
                return n == p;
        }
        if (n < 41ULL * 41ULL)
            return true;
        int twos = 0;
        U64 odd = n - 1;
        while (!(odd & 1)) {
            odd >>= 1;
            ++twos;
        }
        if (n <= std::uint32_t(-1)) {
            std::uint32_t m = std::uint32_t(n), d = std::uint32_t(odd);
            for (std::uint32_t a : {2U, 7U, 61U}) {
                std::uint32_t base = a % m;
                if (base == 0)
                    continue;
                std::uint32_t x = p32(base, d, m);
                if (x == 1 or x == m - 1)
                    continue;
                bool ok = false;
                for (int i = 1; i < twos; ++i) {
                    x = std::uint32_t(U64(x) * x % m);
                    if (x == m - 1) {
                        ok = true;
                        break;
                    }
                }
                if (!ok)
                    return false;
            }
            return true;
        }
        Mont mt(n);
        U64 neg = n - mt.one;
        for (U64 a : {2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL, 9780504ULL, 1795265022ULL}) {
            U64 base = a % n;
            if (base == 0)
                continue;
            U64 x = mt.pow(mt.to(base), odd);
            if (x == mt.one or x == neg)
                continue;
            bool ok = false;
            for (int i = 1; i < twos; ++i) {
                x = mt.mul(x, x);
                if (x == neg) {
                    ok = true;
                    break;
                }
            }
            if (!ok)
                return false;
        }
        return true;
    }
};

constexpr MillerRabin<long long> isPrime;
