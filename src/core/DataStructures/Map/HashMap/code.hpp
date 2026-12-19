#pragma once
#include "../../../../../Headers/Headers.hpp"
using u64 = unsigned long long;
using u32 = unsigned int;

// Competition use: one translation unit; the modulus is a compile-time prime.
namespace _hashmap {
    constexpr u64 mix(u64 x) {
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }
    constexpr u64 fold(u64 x, const char* str, int idx = 0) {
        return str[idx] == '\0' ? x : fold(mix(x ^ u64(str[idx])), str, idx + 1);
    }
    constexpr u64 rng(u64 seed) {
        return fold(seed ^ __LINE__, __TIME__ __TIMESTAMP__ __FILE__);
    }
    constexpr u64 root(u64 x) {
        u64 l = 0, r = x < (1ULL << 32) ? x : (1ULL << 32);
        while (l < r) {
            u64 m = l + ((r - l + 1) >> 1);
            if (m <= x / m)
                l = m;
            else
                r = m - 1;
        }
        return l;
    }
    constexpr bool prm(u64 n) {
        if (n < 2)
            return false;
        if (n % 2 == 0 or n % 3 == 0)
            return n == 2 or n == 3;
        for (u64 i = 5; i <= n / i; i += 6)
            if (n % i == 0 or n % (i + 2) == 0)
                return false;
        return true;
    }
    constexpr int sqr(u64 x) {
        if (x <= 2)
            return int(x < 1 ? 1 : x);
        u64 lo = x - rng(x) % (root(x) + 1) + 1;
        if (lo > x)
            lo = x;
        for (u64 p = lo; p >= 2; --p)
            if (prm(p))
                return int(p);
        return 2;
    }
    inline u64 seed() noexcept {
        static const u64 s = [] {
            u64 z = u64(std::chrono::steady_clock::now().time_since_epoch().count());
            return mix(z ^ (u64(reinterpret_cast<std::uintptr_t>(&z)) * 0x9e3779b97f4a7c15ULL));
        }();
        return s;
    }

template <class Val, int Mod, int Capa> class Impl;

template <class Val, int Mod, int Capa>
class Pool {
    friend class Impl<Val, Mod, Capa>;
    static_assert(Mod > 0 and Capa > 0 and Capa < std::numeric_limits<int>::max(), "Invalid pool size");
    static_assert(std::is_trivially_destructible<Val>::value or
                  (std::is_nothrow_default_constructible<Val>::value and
                   std::is_nothrow_move_assignable<Val>::value and
                   std::is_nothrow_destructible<Val>::value), "Val must support noexcept reset");

    int head[Mod]{}, next[Capa + 1]{}, link[Capa + 1]{};
    u64 key[Capa + 1]{};
    u32 own[Capa + 1]{};
    Val val[Capa + 1]{};
    int top = 0, act = 0;
    u32 ser = 0;

    int hash(u64 x, u64 mul, u64 off) const noexcept {
        u64 z = x * mul + off;
        return int((u64(u32(z >> 32)) * u64(u32(Mod))) >> 32);
    }
    u32 take() {
        if (ser == std::numeric_limits<u32>::max() or act == std::numeric_limits<int>::max())
            throw std::overflow_error("HashMap own limit");
        ++act;
        return ++ser;
    }
    void wipe(std::true_type) noexcept {}
    void wipe(std::false_type) noexcept {
        for (int i = 1; i <= top; ++i)
            val[i] = Val{};
    }
    void reset() noexcept {
        wipe(std::is_trivially_destructible<Val>());
        if (top > (Mod - 1) / 32)
            std::fill(head, head + Mod, 0); // Mod <= 32 * top.
        else
            for (int i = 1; i <= top; ++i)
                if (next[i] < 0)
                    head[-next[i] - 1] = 0;
        top = 0;
        ser = 0;
    }
    u32 init() {
        if (act == 1)
            reset();
        if (ser == std::numeric_limits<u32>::max())
            throw std::overflow_error("HashMap own limit");
        return ++ser;
    }
    void drop() noexcept {
        if (--act == 0)
            reset();
    }
    int find(u64 x, u32 id, int h, int beg, int last) const noexcept {
        for (int i = head[h]; i > 0; i = next[i])
            if (key[i] == x and (u32(i - beg) < u32(last - beg) or own[i] == id))
                return i;
        return 0;
    }
    int add(u64 x, u32 id, int h) {
        if (top == Capa)
            throw std::length_error("HashMap pool full");
        int i = top + 1;
        val[i] = Val{}; // Publish only after value initialization succeeds.
        key[i] = x;
        own[i] = id;
        next[i] = head[h] ? head[h] : -h - 1; // Chain tail also records its hash.
        return head[h] = top = i;
    }
    void join(int beg, int last, int nxt) noexcept {
        // One-node run: -next. Longer run: length at beg, next at last.
        if (beg == last)
            link[beg] = -nxt;
        else {
            link[beg] = last - beg + 1;
            link[last] = nxt;
        }
    }
    int end(int beg) const noexcept { return beg + (link[beg] < 0 ? 1 : link[beg]); }
    int step(int last) const noexcept { return link[last] < 0 ? -link[last] : link[last]; }
};

template <class Val, int Mod, int Capa>
class Impl {
    static Pool<Val, Mod, Capa>& get() {
        static Pool<Val, Mod, Capa> pool;
        return pool;
    }
    u32 id;
    u64 mul, off;
    int fst = 0, beg = 0, last = 0; // Tail run: [beg, last).

    [[gnu::noinline]] int wake(u64 x) {
        auto& pool = get();
        id = pool.take();
        off = mix(mul ^ id);
        return pool.hash(x, mul, off);
    }
    Val& insert(u64 x, int h) {
        auto& pool = get();
        if (__builtin_expect(!id, 0))
            h = wake(x);
        int i = pool.add(x, id, h);
        if (last != i) {
            if (fst)
                pool.join(beg, last - 1, i);
            else
                fst = i;
            beg = i;
        }
        last = i + 1;
        return pool.val[i];
    }
public:
    using key_type = u64;
    using mapped_type = Val;

    struct Iterator {
        int pos, stop, tail, end;
        bool flat;
        Iterator& operator++() noexcept {
            ++pos;
            if (!flat and pos == stop and pos != end) {
                auto& pool = get();
                pos = pool.step(pos - 1);
                stop = pos == tail ? end : pool.end(pos);
            }
            return *this;
        }
        bool operator==(Iterator rhs) const noexcept { return pos == rhs.pos; }
        bool operator!=(Iterator rhs) const noexcept { return pos != rhs.pos; }
        std::pair<u64, Val> operator*() const {
            auto& pool = get();
            return {pool.key[pos], pool.val[pos]};
        }
    };

    Impl() : id(get().take()), mul(seed() | 1ULL), off(mix(mul ^ id)) {}
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    Impl(Impl&& rhs) noexcept
        : id(std::exchange(rhs.id, 0)), mul(rhs.mul), off(rhs.off),
          fst(std::exchange(rhs.fst, 0)), beg(std::exchange(rhs.beg, 0)),
          last(std::exchange(rhs.last, 0)) {}
    Impl& operator=(Impl&& rhs) noexcept {
        if (this != &rhs) {
            if (id)
                get().drop();
            id = std::exchange(rhs.id, 0);
            mul = rhs.mul;
            off = rhs.off;
            fst = std::exchange(rhs.fst, 0);
            beg = std::exchange(rhs.beg, 0);
            last = std::exchange(rhs.last, 0);
        }
        return *this;
    }
    ~Impl() {
        if (id)
            get().drop();
    }

    Iterator begin() const noexcept {
        auto& pool = get();
        int end = last;
        return {fst, fst == beg ? end : pool.end(fst), beg, end, fst == beg};
    }
    Iterator end() const noexcept {
        int end = last;
        return {end, end, end, end, true};
    }
    void clear() {
        auto& pool = get();
        id = id ? pool.init() : pool.take();
        off = mix(mul ^ id);
        fst = beg = last = 0;
    }
    std::optional<Val> operator()(u64 x) const {
        auto& pool = get();
        if (int i = pool.find(x, id, pool.hash(x, mul, off), beg, last))
            return pool.val[i];
        return std::nullopt;
    }
    Val& operator[](u64 x) {
        auto& pool = get();
        int h = pool.hash(x, mul, off), i = pool.find(x, id, h, beg, last);
        return i ? pool.val[i] : insert(x, h);
    }
};

} // namespace _hashmap

template <class Val, int N = int(5E6), int Capa = N + 3>
using HashMap = _hashmap::Impl<Val, _hashmap::sqr(N), Capa>;
