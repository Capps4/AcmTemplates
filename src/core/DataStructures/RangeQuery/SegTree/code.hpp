#pragma once
#include "../../../../../Headers/Headers.hpp"

// SNIPPET BEGIN
namespace _segt {
template <class Tag>
struct Tags {
    std::vector<Tag> tag{};
    std::vector<char> has{};
};

template <>
struct Tags<void> {};
}

template <class Info, class Tag = void>
class SegTree : private _segt::Tags<Tag> {
    static constexpr bool lazy = !std::is_void_v<Tag>;
    static constexpr int DMax = std::numeric_limits<int>::digits;
    int n = 0, base = 1, dep = 0;
    std::vector<Info> info{};

    // h is the distance to the leaf layer; ignore padding on the right.
    void up(int p, int h) {
        if (((p * 2 + 1) << (h - 1)) < base + n)
            info[p] = info[p * 2] + info[p * 2 + 1];
        else
            info[p] = info[p * 2];
    }
    template <class U>
    void apply(int p, const U &v) {
        info[p].apply(v);
        if (p < base) {
            this->tag[p].apply(v);
            this->has[p] = 1;
        }
    }

    void down(int p) {
        if constexpr (lazy) {
            if (!this->has[p])
                return;
            apply(p * 2, this->tag[p]);
            apply(p * 2 + 1, this->tag[p]);
            this->tag[p] = Tag();
            this->has[p] = 0;
        }
    }
    void push(int p) {
        if constexpr (lazy)
            for (int h = dep; h; --h)
                down(p >> h);
    }

    void push(int l, int r) {
        if constexpr (lazy) {
            int lz = __builtin_ctz(l), rz = __builtin_ctz(r);
            for (int h = dep; h; --h) {
                int a = l >> h, b = (r - 1) >> h;
                bool doL = h > lz, doR = h > rz;
                if (doL)
                    down(a);
                if (doR and (!doL or b != a))
                    down(b);
            }
        }
    }

    template <bool Rev, class F>
    std::optional<int> find(int p, std::optional<Info> &acc, F &pred) {
        Info cur = acc ? (Rev ? info[p] + *acc : *acc + info[p]) : info[p];
        if (!pred(cur)) {
            acc = std::move(cur);
            return std::nullopt;
        }
        // The whole block matches; descend without visiting both branches.
        while (p < base) {
            down(p);
            p = p * 2 + int(Rev);
            cur = acc ? (Rev ? info[p] + *acc : *acc + info[p]) : info[p];
            if (!pred(cur)) {
                acc = std::move(cur);
                p ^= 1;
            }
        }
        return p - base;
    }

public:
    template <class G>
    explicit SegTree(const std::vector<G> &a) {
        n = static_cast<int>(a.size());
        if (!n)
            return;
        while (base < n) {
            base *= 2, ++dep;
        }
        info.assign(static_cast<std::size_t>(base) * 2, Info(a[0]));
        if constexpr (lazy) {
            this->tag.assign(base, Tag());
            this->has.assign(base, 0);
        }
        for (int i = 0; i < n; ++i)
            info[base + i] = Info(a[i]);
        for (int h = 1; h <= dep; ++h)
            for (int p = base >> h; p <= ((base + n - 1) >> h); ++p)
                up(p, h);
    }

    SegTree(int n, const Info &leaf) : SegTree(std::vector<Info>(n, leaf)) {}

    void modify(int p, const Info &v) {
        assert(0 <= p and p < n);
        p += base;
        push(p);
        info[p] = v;
        for (int h = 1; p > 1; ++h) {
            p >>= 1;
            up(p, h);
        }
    }
    // All intervals are [l, r).
    Info query(int l, int r) {
        assert(0 <= l and l < r and r <= n);
        l += base, r += base;
        push(l, r);
        std::optional<Info> a, b;
        while (l < r) {
            if (l & 1) {
                a = a ? *a + info[l] : info[l];
                ++l;
            }
            if (r & 1) {
                --r;
                b = b ? info[r] + *b : info[r];
            }
            l >>= 1, r >>= 1;
        }
        if (!a)
            return *b;
        if (!b)
            return *a;
        return *a + *b;
    }
    // U must equal Tag, so deduction cannot enable updates for Tag=void.
    template <class U = Tag,
              std::enable_if_t<!std::is_void_v<U> and std::is_same_v<U, Tag>, int> = 0>
    void modify(int l, int r, const U &v) {
        assert(0 <= l and l <= r and r <= n);
        if (l == r)
            return;
        l += base, r += base;
        push(l, r);
        int a = l, b = r;
        while (l < r) {
            if (l & 1)
                apply(l++, v);
            if (r & 1)
                apply(--r, v);
            l >>= 1, r >>= 1;
        }
        // Fully covered nodes retain their newly applied tags.
        int lz = __builtin_ctz(a), rz = __builtin_ctz(b);
        for (int h = 1; h <= dep; ++h) {
            int u = a >> h, w = (b - 1) >> h;
            bool doL = h > lz, doR = h > rz;
            if (doL)
                up(u, h);
            if (doR and (!doL or w != u))
                up(w, h);
        }
    }
    // pred must stay true as the prefix/suffix grows; no empty Info is tested.
    template <class F>
    std::optional<int> first(int l, int r, F pred) {
        assert(0 <= l and l <= r and r <= n);
        if (l == r)
            return std::nullopt;
        l += base, r += base;
        push(l, r);
        std::optional<Info> acc;
        std::array<int, DMax> stk{};
        int cnt = 0;
        while (l < r) {
            if (l & 1) {
                auto ans = find<false>(l++, acc, pred);
                if (ans)
                    return ans;
            }
            if (r & 1)
                stk[cnt++] = --r;
            l >>= 1, r >>= 1;
        }
        while (cnt) {
            auto ans = find<false>(stk[--cnt], acc, pred);
            if (ans)
                return ans;
        }
        return std::nullopt;
    }

    template <class F>
    std::optional<int> last(int l, int r, F pred) {
        assert(0 <= l and l <= r and r <= n);
        if (l == r)
            return std::nullopt;
        l += base, r += base;
        push(l, r);
        std::optional<Info> acc;
        std::array<int, DMax> stk{};
        int cnt = 0;
        while (l < r) {
            if (l & 1)
                stk[cnt++] = l++;
            if (r & 1) {
                auto ans = find<true>(--r, acc, pred);
                if (ans)
                    return ans;
            }
            l >>= 1, r >>= 1;
        }
        while (cnt) {
            auto ans = find<true>(stk[--cnt], acc, pred);
            if (ans)
                return ans;
        }
        return std::nullopt;
    }
};

// replace me: range add and range sum.
struct Tag {
    long long add = 0;

    void apply(const Tag &v) {
        add += v.add;
    }
};

struct Info {
    long long val;
    int len;

    explicit Info(long long val = 0, int len = 1) : val(val), len(len) {}

    Info operator+(const Info &v) const {
        return Info(val + v.val, len + v.len);
    }

    void apply(const Tag &v) {
        val += v.add * len;
    }
};
