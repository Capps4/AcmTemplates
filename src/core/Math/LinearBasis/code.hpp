#pragma once
#include "../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
template <class T>
class LinearBasis {
    static_assert(std::is_integral_v<T> and !std::is_same_v<T, bool>);
    static constexpr int bits = std::numeric_limits<T>::digits;
    bool chg = false;

    static int msb(T v) {
        if constexpr (sizeof(T) <= 4)
            return 31 - __builtin_clz(static_cast<unsigned int>(v));
        else if constexpr (sizeof(T) <= 8)
            return 63 - __builtin_clzll(static_cast<unsigned long long>(v));
        int i = bits - 1;
        while (i > 0 and !((v >> i) & 1))
            --i;
        return i;
    }

    void work() {
        if (!chg)
            return;
        for (int i = 1; i < bits; ++i)
            for (int j = i - 1; j >= 0; --j)
                if ((b[i] >> j) & 1)
                    b[i] ^= b[j];
        chg = false;
    }

public:
    std::array<T, bits> b{};
    int rank = 0;
    bool canZero = false; // A nonempty subset can produce zero.
    LinearBasis() = default;

    void clear() {
        b.fill(0);
        rank = 0;
        canZero = chg = false;
    }

    void insert(T v) {
        if constexpr (std::is_signed_v<T>)
            assert(v >= 0);
        if (rank == bits) {
            canZero = true;
            return;
        }
        while (v) {
            int i = msb(v);
            if (!b[i]) {
                b[i] = v;
                ++rank;
                chg = true;
                return;
            }
            v ^= b[i];
        }
        canZero = true;
    }

    bool check(T v) const {
        if constexpr (std::is_signed_v<T>)
            if (v < 0)
                return false;
        if (rank == bits)
            return true;
        while (v) {
            int i = msb(v);
            if (!b[i])
                return false;
            v ^= b[i];
        }
        return true;
    }

    T getMax(T on = 0) const {
        if constexpr (std::is_signed_v<T>)
            assert(on >= 0);
        for (int i = bits - 1; i >= 0; --i) {
            T nxt = on ^ b[i];
            if (nxt > on)
                on = nxt;
        }
        return on;
    }

    T getMin(T on = 0) const {
        if constexpr (std::is_signed_v<T>)
            assert(on >= 0);
        for (int i = bits - 1; i >= 0; --i) {
            T nxt = on ^ b[i];
            if (nxt < on)
                on = nxt;
        }
        return on;
    }

    // Zero-based order among distinct XOR values of nonempty subsets.
    // Requires a valid index.
    T findByOrder(T k) {
        // 若允许空集，注释掉下面这行。
        k += !canZero;
        work();
        T ans = 0;
        int j = 0;
        for (int i = 0; i < bits; ++i)
            if (b[i]) {
                if ((k >> j) & 1)
                    ans ^= b[i];
                ++j;
            }
        return ans;
    }
};
