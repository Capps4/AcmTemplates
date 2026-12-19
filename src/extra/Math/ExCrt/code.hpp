#pragma once
#include "../../../../Headers/Headers.hpp"

template <class T>
class ExCrt {
    static_assert(std::is_integral_v<T> and std::is_signed_v<T> and sizeof(T) <= 8);
    std::vector<std::pair<T, T>> q{};
    using U = unsigned __int128;

    static long long gcd(long long a, long long b, long long &x, long long &y) {
        if (b == 0) {
            x = 1;
            y = 0;
            return a;
        }
        long long g = gcd(b, a % b, y, x);
        y -= a / b * x;
        return g;
    }

public:
    void insert(T a, T mod) {
        assert(mod > 0);
        q.emplace_back(a, mod);
    }

    // Consume all equations. -1 means inconsistent; overflow throws.
    T get() {
        auto eq = std::move(q);
        q.clear();
        long long res = 0, mod = 1;
        for (auto [a, m] : eq) {
            long long m64 = m;
            long long am = static_cast<long long>(a) % m64;
            if (am < 0)
                am += m64;
            long long d = am - res % m64;
            if (d < 0)
                d += m64;
            long long x = 0, y = 0, g = gcd(mod, m64, x, y);
            if (d % g != 0)
                return -1;
            long long mg = m64 / g;
            x %= mg;
            if (x < 0)
                x += mg;
            long long k = static_cast<long long>(U(x) * (d / g) % mg);
            if (mod / g > std::numeric_limits<T>::max() / m64)
                throw std::overflow_error("ExCrt modulus exceeds result type");
            res += mod * k;
            mod = (mod / g) * m64;
        }
        return T(res);
    }
};
