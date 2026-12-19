#include "../../../../../Support/CaseSupport.hpp"
#include "../../../../../../src/core/DataStructures/RangeQuery/SparseSegTree/code.hpp"
#include <array>
#include <cassert>
#include <iostream>



struct DemoInfo {
    long long count = 0, sum = 0;
    DemoInfo operator+(const DemoInfo& b) const { return {count + b.count, sum + b.sum}; }
    DemoInfo operator-(const DemoInfo& b) const { return {count - b.count, sum - b.sum}; }
};

int coreCases() {
    using Tree = SparseSegTree<DemoInfo, long long>;
    static_assert(sizeof(Tree) == 2 * sizeof(int), "Root and frozen boundary are stored per tree");
    Tree::clearInit(0, 16);
    {
        const auto add = [](Tree tree, long long value) {
            tree.modify(value, [value](DemoInfo old) {
                ++old.count;
                old.sum += value;
                return old;
            });
            return tree;
        };
        const auto atLeast = [](long long k) {
            return [k](const DemoInfo& info) { return info.count >= k; };
        };

        // 默认修改当前对象的根，通过 COW 保护已经保存的历史版本。
        Tree empty;
        const Tree first = add(empty, 2);
        const Tree second = add(first, 7);
        const Tree branch = add(first, 9);
        Tree assigned = first;
        assigned.modify(2, DemoInfo{3, 6}); // 自动保护与 first 共享的节点。
        assert(first.query(0, 16).count == 1 && assigned.query(0, 16).count == 3);

        // 差分视图使用与单树相同的 query / first / last。
        const auto diff = second - first; // 只有一个 7。
        assert(diff.query(0, 16).sum == 7);
        assert(diff.first(0, 16, atLeast(1)) == 7);
        assert(diff.last(0, 16, atLeast(1)) == 7);
        assert(!diff.first(0, 16, atLeast(2)));
        assert(!diff.last(5, 5, atLeast(1)));
        assert(!empty.first(0, 16, atLeast(1)));
        assert(diff.query(5, 6).count == 0);

        // 默认合并叶子相加；想保留两个输入，就先复制出结果对象。
        Tree merged = second;
        merged.merge(branch); // {2,2,7,9}
        assert(merged.query(0, 16).count == 4 && merged.query(0, 16).sum == 20);
        assert(merged.first(0, 16, atLeast(3)) == 7); // 第 3 小。
        assert(merged.last(0, 16, atLeast(2)) == 7); // 第 2 大。
        assert(merged.first(3, 10, atLeast(2)) == 9); // 限制搜索范围。
        assert(merged.last(3, 10, atLeast(2)) == 7);
        assert(second.query(0, 16).count == 2 && branch.query(0, 16).count == 2);
        Tree doubled = second;
        doubled.merge(doubled);
        assert(doubled.query(0, 16).count == 4);
        Tree unique = second;
        unique.merge(branch, [](const DemoInfo& a, const DemoInfo& b, long long) {
            return a.count >= b.count ? a : b;
        });
        assert(unique.query(0, 16).count == 3);

        // 四根树上查询：1(5) 的孩子是 2(2)、3(7)，2 的孩子是 4(9)。
        const std::array<int, 5> parent{0, 0, 1, 1, 2};
        const std::array<long long, 5> value{0, 5, 2, 7, 9};
        std::array<Tree, 5> version;
        for (int u = 1; u <= 4; ++u) version[u] = add(version[parent[u]], value[u]);
        const auto path = version[4] + version[3] - version[1] - version[0];
        assert(path.query(0, 16).count == 4 && path.query(0, 16).sum == 23);
        assert(path.first(0, 16, atLeast(2)) == 5);
        assert(path.last(0, 16, atLeast(2)) == 7);
        // 保存根快照的视图不会随 COW 修改改变。
        version[4].modify(1, DemoInfo{1, 1});
        assert(path.query(0, 16).count == 4);
        std::cout << "path: sum=" << path.query(0, 16).sum
                  << ", second smallest=" << *path.first(0, 16, atLeast(2)) << '\n';

        // 独占节点自动原地复用；普通查询不会使节点变成共享。
        Tree a, b;
        a.modify(3, DemoInfo{1, 3});
        b.modify(3, DemoInfo{1, 3});
        b.modify(8, DemoInfo{1, 8});
        assert(b.query(0, 16).sum == 11);
        b.modify(8, [](DemoInfo old) { return old; });
        const Tree saved = b;
        a.merge(std::move(b));
        assert(a.query(0, 16).sum == 14 && b.query(0, 16).count == 0);
        a.modify(8, DemoInfo{2, 16});
        assert(saved.query(0, 16).sum == 11); // 被消费右树的历史版本仍然有效。

        // 冻结后只复制第一次触及的旧路径；同一路径继续修改时复用新节点。
        Tree c;
        c.modify(3, DemoInfo{1, 3});
        c.modify(12, DemoInfo{1, 12});
        const auto snap = c.view();
        c.modify(3, DemoInfo{2, 6});
        c.modify(3, DemoInfo{3, 9});
        c.modify(12, DemoInfo{2, 24});
        assert(snap.query(0, 16).sum == 15 && c.query(0, 16).sum == 33);
        Tree d = std::move(c);
        d.modify(12, DemoInfo{3, 36});
        assert(c.query(0, 16).count == 0);
        assert(snap.query(0, 16).sum == 15 && d.query(0, 16).sum == 45);
    }
    // 重置值域并清池。optional 允许 -1 本身是一个有效答案。
    Tree::clearInit(-8, 8);
    Tree fresh;
    fresh.modify(-1, DemoInfo{1, -1});
    assert(fresh.first(-8, 8, [](const DemoInfo& x) { return x.count >= 1; }) == -1);
    return 0;
}

#include "../../../../../../src/core/DataStructures/RangeQuery/SparseSegTree/code.hpp"
#include "../../../../../Support/CaseSupport.hpp"

namespace boundary_cases {
struct AddedInfo {
    long long count = 0, sum = 0;
    AddedInfo operator+(const AddedInfo &b) const {
        return {count + b.count, sum + b.sum};
    }
    AddedInfo operator-(const AddedInfo &b) const {
        return {count - b.count, sum - b.sum};
    }
};
using AddedTree = SparseSegTree<AddedInfo, long long>;
void verifyAdded(const std::vector<int> &xs) {
    AddedTree::clearInit(-32, 33);
    AddedTree d;
    std::vector<int> a;
    auto verify = [&](auto &&tree, const std::vector<int> &v) {
        for (int l = -32; l <= 32; ++l)
            for (int r = l + 1; r <= 33; ++r) {
                long long cnt = 0, sum = 0;
                for (int x : v)
                    if (l <= x and x < r) {
                        ++cnt;
                        sum += x;
                    }
                auto got = tree.query(l, r);
                CHECK(got.count == cnt and got.sum == sum);
            }
    };
    for (int x : xs) {
        auto old = d;
        auto snapshot = a;
        auto view = d.view();
        d.modify(x, [x](AddedInfo v) {
            ++v.count;
            v.sum += x;
            return v;
        });
        a.push_back(x);
        verify(d, a);
        verify(old, snapshot);
        verify(view, snapshot);
        auto diff = d - old;
        verify(diff, std::vector<int>{x});
    }
    auto copy = d;
    copy.merge(d);
    auto twice = a;
    twice.insert(twice.end(), a.begin(), a.end());
    verify(copy, twice);
    verify(d, a);
}

int run() {
    runCase("SparseSegTree/empty", [] {
        verifyAdded({});
    });
    runCase("SparseSegTree/origin", [] {
        verifyAdded({0});
    });
    runCase("SparseSegTree/left-boundary", [] {
        verifyAdded({-32});
    });
    runCase("SparseSegTree/right-boundary", [] {
        verifyAdded({32});
    });
    runCase("SparseSegTree/both-boundaries", [] {
        verifyAdded({-32, 32});
    });
    runCase("SparseSegTree/duplicate-point", [] {
        verifyAdded({1, 1, 1});
    });
    runCase("SparseSegTree/neighboring-points", [] {
        verifyAdded({0, -1, 1});
    });
    runCase("SparseSegTree/persistent-mixed-points", [] {
        verifyAdded({7, -2, 7, 0, -2, 31});
    });
    return 0;
}
}

namespace contract_test {
struct Ordered {
    std::string text{};
    Ordered operator+(const Ordered &v) const { return {text + v.text}; }
};

template <class V>
static void verifyOrdered(const V &tree, const std::array<std::string, 7> &a) {
    constexpr long long lo = -3;
    for (int l = 0; l <= 7; ++l) {
        for (int r = l; r <= 7; ++r) {
            std::string joined;
            for (int x = l; x < r; ++x)
                joined += a[x];
            if (l < r)
                CHECK(tree.query(lo + l, lo + r).text == joined);
            for (const std::string pattern : {"bc", "ab", "ca", "zz"}) {
                std::optional<long long> first, last;
                std::string prefix, suffix;
                for (int x = l; x < r; ++x) {
                    prefix += a[x];
                    if (prefix.find(pattern) != std::string::npos) {
                        first = lo + x;
                        break;
                    }
                }
                for (int x = r - 1; x >= l; --x) {
                    suffix = a[x] + suffix;
                    if (suffix.find(pattern) != std::string::npos) {
                        last = lo + x;
                        break;
                    }
                }
                const auto pred = [&](const Ordered &v) {
                    return v.text.find(pattern) != std::string::npos;
                };
                CHECK(tree.first(lo + l, lo + r, pred) == first);
                CHECK(tree.last(lo + l, lo + r, pred) == last);
            }
        }
    }
}

static void plainOrdered() {
    using Tree = SparseSegTree<Ordered, long long>;
    Tree::clearInit(-3, 4, 1);
    Tree a, b;
    const std::array<std::string, 7> left{"a", "b", "c", "a", "b", "c", "z"};
    const std::array<std::string, 7> right{"x", "", "y", "", "z", "q", ""};
    for (int i = 0; i < 7; ++i) {
        a.modify(-3 + i, Ordered{left[i]});
        b.modify(-3 + i, Ordered{right[i]});
    }
    verifyOrdered(a, left);
    const auto old = a.view();
    int calls = 0;
    a.merge(b, [&](const Ordered &x, const Ordered &y, long long pos) {
        CHECK(-3 <= pos and pos < 4);
        CHECK(x.text == left[pos + 3] and y.text == right[pos + 3]);
        ++calls;
        return Ordered{x.text + y.text};
    });
    CHECK(calls == 7);
    auto joined = left;
    for (int i = 0; i < 7; ++i)
        joined[i] += right[i];
    verifyOrdered(a, joined);
    verifyOrdered(b, right);
    verifyOrdered(old, left);
}

template <class Coord>
struct CoordinateInfo {
    long long sum = 0;
    Coord l{}, r{};
    long long len = 0;
    CoordinateInfo operator+(const CoordinateInfo &v) const { return {sum + v.sum}; }
    CoordinateInfo operator-(const CoordinateInfo &v) const { return {sum - v.sum}; }
    void apply(const ::Tag &t, Coord a, Coord b) {
        l = a;
        r = b;
        len = static_cast<long long>(b - a);
        sum += t.add * len;
    }
};

template <class Coord>
static void coordinateDomain(Coord lo) {
    constexpr int n = 5;
    using Value = CoordinateInfo<Coord>;
    using Tree = SparseSegTree<Value, Coord, ::Tag>;
    const auto pos = [&](int x) { return Coord(lo + Coord(x)); };
    Tree::clearInit(lo, pos(n), 1);
    Tree tree;
    std::array<long long, n> a{2, 5, 9, 5, 3};
    tree.modify(lo, pos(n), ::Tag{2});
    tree.modify(pos(1), pos(4), ::Tag{3});
    tree.modify(pos(2), Value{9});
    tree.modify(pos(4), [&](const Value &v) {
        CHECK(v.sum == 2 and v.l == pos(4) and v.r == pos(5) and v.len == 1);
        return Value{v.sum + 1};
    });
    for (int l = 0; l <= n; ++l) {
        for (int r = l; r <= n; ++r) {
            long long sum = 0;
            for (int x = l; x < r; ++x)
                sum += a[x];
            if (l < r) {
                const auto got = tree.query(pos(l), pos(r));
                CHECK(got.sum == sum and got.len == r - l);
                CHECK(got.l == pos(l) and got.r == pos(r));
            }
            for (long long k = 0; k <= sum + 1; ++k) {
                std::optional<Coord> first, last;
                long long acc = 0;
                for (int x = l; x < r; ++x) {
                    acc += a[x];
                    if (acc >= k) {
                        first = pos(x);
                        break;
                    }
                }
                acc = 0;
                for (int x = r - 1; x >= l; --x) {
                    acc += a[x];
                    if (acc >= k) {
                        last = pos(x);
                        break;
                    }
                }
                CHECK(tree.first(pos(l), pos(r), [&](const Value &v) {
                    CHECK(v.l == pos(l) and v.r <= pos(r) and v.len > 0);
                    return v.sum >= k;
                }) == first);
                CHECK(tree.last(pos(l), pos(r), [&](const Value &v) {
                    CHECK(v.l >= pos(l) and v.r == pos(r) and v.len > 0);
                    return v.sum >= k;
                }) == last);
            }
        }
    }
}

static void coordinateTypes() {
    coordinateDomain(std::numeric_limits<int>::min());
    coordinateDomain(std::numeric_limits<int>::max() - 5);
    coordinateDomain(std::numeric_limits<unsigned long long>::max() - 5);
}

using Owned = SparseSegTree<::Info, long long, ::Tag>;
using Values = std::array<long long, 5>;

template <class V>
static void verifyValues(const V &tree, const Values &a, long long lo = -2) {
    for (int l = 0; l < 5; ++l) {
        long long sum = 0;
        for (int r = l + 1; r <= 5; ++r) {
            sum += a[r - 1];
            const auto got = tree.query(lo + l, lo + r);
            CHECK(got.sum == sum and got.len == r - l);
        }
    }
}

static void add(Owned &tree, Values &a, int l, int r, long long delta) {
    tree.modify(-2 + l, -2 + r, ::Tag{delta});
    for (int x = l; x < r; ++x)
        a[x] += delta;
}

static void lifecycle() {
    Owned::clearInit(-2, 3, 1);
    {
        const Values zero{};
        Owned a, b;
        Values av{}, bv{};
        add(a, av, 0, 5, 1);
        add(a, av, 0, 3, 2);
        a.modify(-1, ::Info{8});
        av[1] = 8;
        add(b, bv, 0, 5, 3);
        add(b, bv, 2, 5, 4);
        b.modify(2, [&](const ::Info &v) {
            CHECK(v.sum == 7 and v.len == 1);
            return ::Info{v.sum + 2};
        });
        bv[4] += 2;
        a.merge(std::move(b));
        for (int x = 0; x < 5; ++x)
            av[x] += bv[x];
        bv = zero;
        verifyValues(a, av);
        verifyValues(b, bv);
        add(a, av, 0, 5, 2);
        add(b, bv, 1, 4, 5);
        verifyValues(a, av);
        verifyValues(b, bv);

        Owned imported;
        imported.merge(std::move(b));
        verifyValues(imported, bv);
        verifyValues(b, zero);
        bv = zero;
        add(b, bv, 0, 5, 1);
        a.merge(Owned{});
        verifyValues(a, av);
        verifyValues(b, bv);

        const auto aOld = a.view();
        const Values aSaved = av;
        Owned copy = a;
        Values cv = av;
        add(a, av, 0, 2, 3);
        copy.modify(2, ::Info{17});
        cv[4] = 17;
        verifyValues(a, av);
        verifyValues(copy, cv);
        verifyValues(aOld, aSaved);

        Owned assigned;
        Values dv{};
        add(assigned, dv, 0, 5, 7);
        const auto destinationOld = assigned.view();
        const Values destinationSaved = dv;
        const auto copyOld = copy.view();
        const Values copySaved = cv;
        assigned = copy;
        dv = cv;
        add(assigned, dv, 1, 4, 2);
        Owned *alias = &assigned;
        assigned = *alias;
        assigned = std::move(*alias);
        verifyValues(assigned, dv);
        verifyValues(copy, cv);
        verifyValues(destinationOld, destinationSaved);
        verifyValues(copyOld, copySaved);

        const auto sourceOld = assigned.view();
        const Values sourceSaved = dv;
        Owned moved(std::move(assigned));
        Values mv = dv;
        verifyValues(assigned, zero);
        verifyValues(moved, mv);
        dv = zero;
        add(assigned, dv, 0, 5, 3);
        verifyValues(assigned, dv);
        verifyValues(sourceOld, sourceSaved);

        Owned target;
        Values tv{};
        add(target, tv, 0, 5, 9);
        const auto targetOld = target.view();
        const Values targetSaved = tv;
        const auto movedOld = moved.view();
        const Values movedSaved = mv;
        target = std::move(moved);
        tv = mv;
        verifyValues(target, tv);
        verifyValues(moved, zero);
        target.modify(-2, ::Info{5});
        tv[0] = 5;
        mv = zero;
        add(moved, mv, 0, 5, 4);
        verifyValues(target, tv);
        verifyValues(moved, mv);
        verifyValues(targetOld, targetSaved);
        verifyValues(movedOld, movedSaved);
        verifyValues(sourceOld, sourceSaved);

        Owned shared = target;
        const auto sharedOld = target.view();
        const Values sharedSaved = tv;
        target.merge(std::move(shared));
        for (auto &v : tv)
            v *= 2;
        verifyValues(target, tv);
        verifyValues(shared, zero);
        verifyValues(sharedOld, sharedSaved);
        const auto beforeSelf = target.view();
        const Values selfSaved = tv;
        target.merge(target);
        for (auto &v : tv)
            v *= 2;
        verifyValues(target, tv);
        verifyValues(beforeSelf, selfSaved);

        const auto preserved = target.view();
        const Values preservedValues = tv;
        target = Owned{};
        tv = zero;
        verifyValues(target, tv);
        add(target, tv, 0, 5, 2);
        verifyValues(target, tv);
        verifyValues(preserved, preservedValues);
        const auto beforeEmptyAssignment = target.view();
        const Values emptyAssignmentSaved = tv;
        Owned empty;
        Owned emptyCopy(empty);
        target = emptyCopy;
        verifyValues(target, zero);
        verifyValues(emptyCopy, zero);
        verifyValues(beforeEmptyAssignment, emptyAssignmentSaved);
        tv = zero;
        add(target, tv, 0, 5, 1);
        verifyValues(target, tv);
        verifyValues(empty, zero);
        const auto detached = [] {
            Owned local;
            local.modify(-2, 3, ::Tag{6});
            return local.view();
        }();
        verifyValues(detached, Values{6, 6, 6, 6, 6});
    }
    Owned::clearInit(7, 12, 1);
    Owned fresh;
    verifyValues(fresh, Values{}, 7);
    fresh.modify(7, 12, ::Tag{4});
    verifyValues(fresh, Values{4, 4, 4, 4, 4}, 7);
}
} // namespace contract_test

namespace lazy_test {
using I = __int128_t;
using C = long long;
struct Tag {
    I add = 0, slope = 0;
    void apply(const Tag &v) { add += v.add; slope += v.slope; }
};
struct Info {
    I sum = 0;
    C l = 0, r = 0;
    Info operator+(const Info &v) const { return {sum + v.sum}; }
    Info operator-(const Info &v) const { return {sum - v.sum}; }
    void apply(const Tag &t, C a, C b) {
        const I len = I(b) - a;
        sum += t.add * len + t.slope * (I(a) + b - 1) * len / 2;
        l = a; r = b;
    }
};
using Tree = SparseSegTree<Info, C, Tag>;
using Arr = std::vector<I>;
static long long checks = 0;
static void need(bool ok) {
    ++checks;
    CHECK(ok);
}
static std::vector<I> prefixSums(const Arr &a) {
    std::vector<I> p(a.size() + 1, 0);
    for (std::size_t i = 0; i < a.size(); ++i)
        p[i + 1] = p[i] + a[i];
    return p;
}
template <class V>
static void verify(const V &v, const Arr &a, C lo) {
    const int n = int(a.size());
    const auto p = prefixSums(a);
    for (int l = 0; l < n; ++l) {
        for (int r = l + 1; r <= n; ++r) {
            const auto val = v.query(lo + l, lo + r);
            need(val.sum == p[r] - p[l]);
            need(val.l == lo + l and val.r == lo + r);
        }
    }
}
template <class V>
static void verifySample(const V &v, const Arr &a, C lo, std::mt19937 &rng) {
    const int n = int(a.size());
    const auto p = prefixSums(a);
    auto chk = [&](int l, int r) {
        const auto val = v.query(lo + l, lo + r);
        need(val.sum == p[r] - p[l]);
        need(val.l == lo + l and val.r == lo + r);
    };
    chk(0, n);
    chk(0, 1);
    chk(n - 1, n);
    for (int k = 0; k < 4; ++k) {
        int l = int(rng() % n), r = int(rng() % n);
        if (l > r) std::swap(l, r);
        chk(l, r + 1);
    }
}
static void upd(Tree &t, Arr &a, C lo, int l, int r, Tag tag) {
    t.modify(lo + l, lo + r, tag);
    for (int i = l; i < r; ++i) a[i] += tag.add + tag.slope * (lo + i);
}
static void exhaustive() {
    const C lo = -2;
    constexpr int n = 5;
    Tree::clearInit(lo, lo + n);
    for (int l = 0; l <= n; ++l) {
        for (int r = l; r <= n; ++r) {
            for (int d : {-1, 0, 2}) {
                Tree first;
                Arr a(n);
                upd(first, a, lo, l, r, Tag{d});
                const auto view = first.view();
                for (int ql = 0; ql <= n; ++ql) {
                    for (int qr = ql; qr <= n; ++qr) {
                        for (int e : {-1, 0, 2}) {
                            Tree b = first;
                            Arr ab = a;
                            upd(b, ab, lo, ql, qr, Tag{e});
                            verify(b, ab, lo);
                            verify(first, a, lo);
                            verify(view, a, lo);
                            Tree merged = b;
                            merged.merge(first);
                            Arr both = ab;
                            for (int i = 0; i < n; ++i) both[i] += a[i];
                            verify(merged, both, lo);
                            Arr diff = ab;
                            for (int i = 0; i < n; ++i) diff[i] -= a[i];
                            verify(b - first, diff, lo);
                        }
                    }
                }
            }
        }
    }
}
static void randomMixed() {
    constexpr int n = 17;
    const C lo = -8;
    Tree::clearInit(lo, lo + n);
    std::array<Tree, 8> trees;
    std::array<Arr, 8> vals;
    for (auto &a : vals) a.assign(n, 0);
    using Snap = std::pair<Tree::View<1>, Arr>;
    std::vector<Snap> snaps;
    std::mt19937 rng(static_cast<unsigned>(testSeed) ^ 0x51A2B3C4U);
    for (int it = 0; it < 1200; ++it) {
        const int i = int(rng() % 8), j = int(rng() % 8);
        int l = int(rng() % (n + 1)), r = int(rng() % (n + 1));
        if (l > r) std::swap(l, r);
        switch (rng() % 8) {
        case 0:
            upd(trees[i], vals[i], lo, l, r, Tag{int(rng() % 9) - 4, int(rng() % 3) - 1});
            break;
        case 1: {
            const int x = int(rng() % n);
            const I v = int(rng() % 21) - 10;
            trees[i].modify(lo + x, Info{v});
            vals[i][x] = v;
            break;
        }
        case 2: {
            const int x = int(rng() % n), d = int(rng() % 11) - 5;
            trees[i].modify(lo + x, [d, x, lo](const Info &v) -> Info {
                need(v.l == lo + x and v.r == lo + x + 1);
                return {v.sum + d};
            });
            vals[i][x] += d;
            break;
        }
        case 3:
            trees[i] = trees[j]; vals[i] = vals[j]; break;
        case 4:
            if (i != j) {
                trees[i].merge(trees[j]);
                for (int x = 0; x < n; ++x) vals[i][x] += vals[j][x];
            }
            break;
        case 5:
            if (i != j) {
                const auto old = trees[j].view();
                const Arr a = vals[j];
                trees[i].merge(std::move(trees[j]));
                for (int x = 0; x < n; ++x) vals[i][x] += vals[j][x];
                vals[j].assign(n, 0);
                verifySample(old, a, lo, rng);
            }
            break;
        case 6:
            if (snaps.size() < 150) snaps.emplace_back(trees[i].view(), vals[i]);
            else {
                trees[i].modify(lo, Info{0});
                vals[i][0] = 0;
            }
            break;
        default:
            trees[i] = Tree{}; vals[i].assign(n, 0); break;
        }
        Arr diff = vals[i], quad(n);
        for (int x = 0; x < n; ++x) {
            diff[x] -= vals[j][x];
            quad[x] = vals[i][x] + vals[j][x] - vals[0][x] - vals[1][x];
        }
        if (it % 64 == 63) {
            verify(trees[i], vals[i], lo);
            verify(trees[j], vals[j], lo);
            verify(trees[i] - trees[j], diff, lo);
            verify((trees[i] + trees[j]) - (trees[0] + trees[1]), quad, lo);
        } else {
            verifySample(trees[i], vals[i], lo, rng);
            verifySample(trees[j], vals[j], lo, rng);
            verifySample(trees[i] - trees[j], diff, lo, rng);
            verifySample((trees[i] + trees[j]) - (trees[0] + trees[1]), quad, lo, rng);
        }
        if (!snaps.empty()) {
            const auto &snap = snaps[rng() % snaps.size()];
            verifySample(snap.first, snap.second, lo, rng);
        }
    }
    for (std::size_t idx = 0; idx < snaps.size(); ++idx) {
        if (idx < 8 or idx + 8 >= snaps.size())
            verify(snaps[idx].first, snaps[idx].second, lo);
        else
            verifySample(snaps[idx].first, snaps[idx].second, lo, rng);
    }
}
template <class V>
static void verifySearch(const V &v, const Arr &a, C lo) {
    const int n = int(a.size());
    const auto p = prefixSums(a);
    for (int l = 0; l <= n; ++l) {
        for (int r = l; r <= n; ++r) {
            for (I k = 0; k <= p[r] - p[l] + 1; ++k) {
                std::optional<C> f, b;
                I s = 0;
                for (int x = l; x < r; ++x) {
                    s += a[x]; if (s >= k) { f = lo + x; break; }
                }
                s = 0;
                for (int x = r - 1; x >= l; --x) {
                    s += a[x]; if (s >= k) { b = lo + x; break; }
                }
                need(v.first(lo+l, lo+r, [k, l, r, lo](const Info &cur) {
                    need(cur.l == lo + l and cur.l < cur.r and cur.r <= lo + r);
                    return cur.sum >= k;
                }) == f);
                need(v.last(lo+l, lo+r, [k, l, r, lo](const Info &cur) {
                    need(cur.r == lo + r and lo + l <= cur.l and cur.l < cur.r);
                    return cur.sum >= k;
                }) == b);
            }
        }
    }
}
static void searchCases() {
    constexpr int n = 13;
    const C lo = -4;
    Tree::clearInit(lo, lo + n);
    Tree t;
    Arr a(n);
    upd(t, a, lo, 0, n, Tag{1});
    upd(t, a, lo, 2, 8, Tag{2});
    t.modify(lo + 6, Info{0}); a[6] = 0;
    verifySearch(t, a, lo);
    need(t.first(lo, lo + n, [k = std::make_unique<I>(4)](const Info &v) {
        return v.sum >= *k;
    }) == lo + 2);
    need(t.last(lo, lo + n, [k = std::make_unique<I>(4)](const Info &v) {
        return v.sum >= *k;
    }) == lo + 9);
}
static void nestedViews() {
    const C lo = -2;
    Tree::clearInit(lo, lo + 5, 1);
    Tree a, b, c, d;
    a.modify(lo, lo + 5, Tag{4}).modify(0, 1, Tag{1});
    b.modify(lo, lo + 5, Tag{2});
    c.modify(lo, lo + 5, Tag{1}).modify(-1, 2, Tag{2});
    d.modify(lo, lo + 5, Tag{1});
    const Arr expected{2, 0, 1, 0, 2};
    const auto check = [&](const auto &v) {
        verify(v, expected, lo);
        verifySearch(v, expected, lo);
    };
    const auto nested = (a - b) - (c - d);
    check(nested);
    check(a + (d - c) - b);
    check(a - (b + c - d));
    Tree::View<0> empty;
    check((empty - (b - a)) - (c - d));
    const Arr zero(5);
    verify(empty, zero, lo);
    verifySearch(empty, zero, lo);
    verify(nested - nested, zero, lo);
    verifySearch(nested - nested, zero, lo);
    const Arr av{4, 4, 5, 4, 4};
    verify(empty + a, av, lo);
    verifySearch(empty + a, av, lo);
    verify(empty - (empty - a), av, lo);
    verifySearch(empty - (empty - a), av, lo);
    a.modify(0, Info{99});
    d.modify(lo, lo + 5, Tag{7});
    check(nested);
}
static void extremes() {
    const C up = 1'000'000'000'000'000'000LL;
    Tree::clearInit(-up, up);
    Tree t;
    t.modify(-up, up, Tag{3});
    auto old = t.view();
    need(t.query(-up, up).sum == I(6) * up);
    t.modify(-up, Info{9});
    t.modify(up-1, Info{-2});
    need(t.query(-up, up).sum == I(6) * up + 1);
    need(old.query(-up, up).sum == I(6) * up);
    need(t.query(-123, 456).sum == I(579) * 3);
    Tree u;
    u.modify(-up, up, Tag{2, 1});
    auto before = u.view();
    t.merge(std::move(u));
    need(t.query(-up, up).sum == I(9) * up + 1);
    need(before.query(-up, up).sum == I(3) * up);
    need(u.query(-up, up).sum == 0);
    Tree::clearInit(0, 1);
    Tree one;
    one.modify(0, 1, Tag{2});
    auto snap = one.view();
    one.modify(0, [](const Info &v) { return Info{v.sum * 3}; });
    need(one.query(0, 1).sum == 6 and snap.query(0, 1).sum == 2);
    one.merge(one);
    need(one.query(0, 1).sum == 12 and snap.query(0, 1).sum == 2);
}
struct Plain {
    long long sum = 0;
    Plain operator+(const Plain &v) const { return {sum + v.sum}; }
};
struct Bits {
    unsigned mask = 0;
    void apply(const Bits &v) { mask |= v.mask; }
};
struct Blind {
    unsigned mask = 0;
    Blind operator+(const Blind &v) const { return {mask | v.mask}; }
    void apply(const Bits &t, C, C) { mask |= t.mask; }
};
static void modes() {
    using P = SparseSegTree<Plain, C>;
    static_assert(sizeof(P) == 2 * sizeof(int));
    P::clearInit(-2, 3);
    P p;
    p.modify(0, Plain{2}); p.modify(1, Plain{3});
    need(p.query(-2, 3).sum == 5);
    P q = p;
    q.merge(p, [](const Plain &a, const Plain &b, C) { return Plain{std::max(a.sum,b.sum)}; });
    need(q.query(-2, 3).sum == 5);
    using B = SparseSegTree<Blind, C, Bits>;
    B::clearInit(-8, 8);
    B b;
    b.modify(-8, 8, Bits{1});
    b.modify(-2, 3, Bits{4});
    const auto old = b.view();
    B c;
    c.modify(2, 6, Bits{2});
    b.merge(c);
    need(b.query(-8, -2).mask == 1);
    need(b.query(2, 3).mask == 7);
    need((b + c).query(-8, 8).mask == 7);
    need(old.query(-8, 8).mask == 5);
    need(b.first(-8, 8, [](const Blind &v) { return (v.mask & 4) != 0; }) == -2);
    need(b.last(-8, 8, [](const Blind &v) { return (v.mask & 4) != 0; }) == 2);
}
template <class L>
struct Meta {
    long long sum = 0;
    L len = 1;
    Meta operator+(const Meta &v) const { return {sum + v.sum, len + v.len}; }
    Meta operator-(const Meta &v) const { return {sum - v.sum, len - v.len}; }
    void apply(const ::Tag &t, C l, C r) {
        len = static_cast<L>(r - l);
        sum += t.add * len;
    }
};
template <class V>
static void verifyMeta(const V &v, const Arr &a, C lo) {
    const int n = int(a.size());
    const auto p = prefixSums(a);
    for (int l = 0; l <= n; ++l) {
        for (int r = l; r <= n; ++r) {
            if (l < r) {
                const auto val = v.query(lo + l, lo + r);
                need(val.sum == p[r] - p[l] and val.len == r - l);
            }
            for (int k = 0; k <= r - l + 1; ++k) {
                std::optional<C> first, last;
                if (l < r and k <= r - l) {
                    first = lo + l + std::max(k, 1) - 1;
                    last = lo + r - std::max(k, 1);
                }
                const auto pred = [k, l, r](const auto &cur) {
                    need(0 < cur.len and cur.len <= r - l);
                    return cur.len >= k;
                };
                need(v.first(lo + l, lo + r, pred) == first);
                need(v.last(lo + l, lo + r, pred) == last);
            }
        }
    }
}
static void metadataCases() {
    using S = SparseSegTree<Meta<int>, C, ::Tag>;
    const C lo = -3;
    S::clearInit(lo, lo + 7, 1);
    S s;
    const Arr zero(7);
    verifyMeta(s, zero, lo);
    s.modify(lo, lo + 7, ::Tag{1}).modify(-1, 2, ::Tag{3});
    const Arr a{1, 1, 4, 4, 4, 1, 1};
    const auto snap = (s + s) - (s - s);
    Arr doubled = a;
    for (auto &x : doubled) x *= 2;
    verifyMeta(s, a, lo);
    verifyMeta(snap, doubled, lo);
    verifyMeta(s - s, zero, lo);
    S::View<0> empty;
    verifyMeta(empty, zero, lo);
    verifyMeta(empty - (empty - s), a, lo);
    for (int i = 0; i < 32; ++i) {
        S branch = s;
        branch.modify(lo + i % 7, Meta<int>{i});
        Arr expected = a;
        expected[i % 7] = i;
        verifyMeta(branch, expected, lo);
    }
    verifyMeta(snap, doubled, lo);
    constexpr C imax = std::numeric_limits<int>::max();
    S::clearInit(-imax, 0);
    S t;
    need(t.query(-imax, 0).len == imax);
    t.modify(-imax, 0, ::Tag{1});
    need((t + t + t + t).query(-imax, 0).len == imax);
    need(((t - t) - (t - t)).query(-imax, 0).sum == 0);

    using W = SparseSegTree<Meta<C>, C, ::Tag>;
    constexpr C low = std::numeric_limits<C>::lowest();
    constexpr C width = std::numeric_limits<C>::max();
    W::clearInit(low, -1);
    W wide;
    wide.modify(low, -1, ::Tag{});
    const auto four = (wide + wide) - (wide - wide);
    need(four.query(low, -1).len == width and four.query(low, -1).sum == 0);
    need(four.query(low, low + 1).len == 1);
    need(four.query(-2, -1).len == 1);
    need(four.first(low, -1, [](const auto &cur) { return cur.len >= width; }) == -2);
    need(four.last(low, -1, [](const auto &cur) { return cur.len >= width; }) == low);
    need(!four.first(low, low, [](const auto &) { return true; }));
    need(!four.last(-1, -1, [](const auto &) { return true; }));
}
static void largeDomain() {
    constexpr int n = 256;
    constexpr C lim = 1'000'000'000'000'000'000LL;
    std::mt19937_64 rng(testSeed ^ 0x9182A3B4ULL);
    std::vector<std::array<C, 4>> ops(n);
    std::vector<C> xs{-lim, lim};
    for (int i = 0; i < n; ++i) {
        C l = C(rng() % (2 * lim)) - lim;
        C r = i % 2 ? std::min(lim, l + 17) : C(rng() % (2 * lim)) - lim;
        if (l > r) std::swap(l, r);
        C ql = C(rng() % (2 * lim)) - lim;
        C qr = C(rng() % (2 * lim)) - lim;
        if (ql > qr) std::swap(ql, qr);
        if (ql == qr) ++qr;
        ops[i] = {l, r, ql, qr};
        xs.push_back(l);
        xs.push_back(r);
    }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    std::vector<I> bit(xs.size() + 1), weighted(xs.size() + 1);
    const auto pos = [&](C x, bool upper) {
        std::size_t l = 0, r = xs.size();
        while (l < r) {
            const auto m = l + (r - l) / 2;
            if (xs[m] < x or (upper and xs[m] == x)) l = m + 1;
            else r = m;
        }
        return l;
    };
    const auto add = [&](C x, I d) {
        for (std::size_t i = pos(x, false) + 1;
             i < bit.size(); i += i & -i) {
            bit[i] += d;
            weighted[i] += d * x;
        }
    };
    const auto prefix = [&](C x) {
        I a = 0, b = 0;
        for (std::size_t i = pos(x, true);
             i; i -= i & -i) {
            a += bit[i];
            b += weighted[i];
        }
        return I(x) * a - b;
    };
    Tree::clearInit(-lim, lim, 1);
    Tree t;
    t.modify(-lim, lim, Tag{3});
    add(-lim, 3);
    add(lim, -3);
    auto root = t.view();
    for (int i = 0; i < n; ++i) {
        const auto &op = ops[i];
        const I d = i % 9 - 4;
        t.modify(op[0], op[1], Tag{d});
        add(op[0], d);
        add(op[1], -d);
        need(t.query(op[2], op[3]).sum == prefix(op[3]) - prefix(op[2]));
        need(root.query(op[2], op[3]).sum == I(3) * (op[3] - op[2]));
    }
    const auto snap = t.view();
    const I total = prefix(lim) - prefix(-lim);
    t.merge(t);
    need(t.query(-lim, lim).sum == 2 * total);
    need(snap.query(-lim, lim).sum == total);
    for (const auto &op : ops)
        need(t.query(op[2], op[3]).sum == 2 * (prefix(op[3]) - prefix(op[2])));
}
static void footerExample() {
    const auto joined = ::Info{5, 2} + ::Info{7, 3};
    CHECK(joined.sum == 12 and joined.len == 5);
    using S = SparseSegTree<::Info, long long, ::Tag>;
    S::clearInit(-100, 100, 1);
    S s;
    CHECK(s.query(-7, 23).sum == 0 and s.query(-7, 23).len == 30);
    s.modify(10, 20, ::Tag{1});
    s.modify(15, 25, ::Tag{1});
    CHECK(s.query(10, 25).sum == 20 and s.query(10, 25).len == 15);
    auto old = s;
    s.modify(-100, 100, ::Tag{2});
    s.modify(18, [value = std::make_unique<long long>(9)](const ::Info &v) {
        CHECK(v.len == 1 and v.sum == 4);
        return ::Info{*value};
    });
    CHECK(old.query(10, 25).sum == 20);
    CHECK(s.query(10, 25).sum == 55);
    auto diff = s - old;
    CHECK(diff.query(-100, 100).len == 200 and diff.query(-100, 100).sum == 405);
    auto zero = (s + old) - (s + old);
    CHECK(zero.query(10, 25).sum == 0 and zero.query(10, 25).len == 15);
    s.merge(old);
    CHECK(s.query(10, 25).sum == 75 and s.query(10, 25).len == 15);
    constexpr long long n = std::numeric_limits<int>::max();
    S::clearInit(-n, 0);
    S a;
    a.modify(-n, 0, ::Tag{1});
    auto b = a;
    auto four = a + b + a + b;
    CHECK(four.query(-n, 0).sum == 4 * n and four.query(-n, 0).len == n);
    auto signedFour = (a + b) - (a + b);
    CHECK(signedFour.query(-n, 0).sum == 0 and signedFour.query(-n, 0).len == n);
    a.modify(-1, ::Info{7});
    CHECK(a.query(-n, 0).sum == n + 6 and b.query(-n, 0).sum == n);
    CHECK(a.last(-n, 0, [](const ::Info &v) { return v.sum >= 7; }) == -1);
}
} // namespace lazy_test

int main() {
    runCase("SparseSegTree/oracle-and-contracts", [] { CHECK(coreCases() == 0); });
    CHECK(boundary_cases::run() == 0);
    runCase("SparseSegTree/plain-ordered-info", contract_test::plainOrdered);
    runCase("SparseSegTree/coordinate-types", contract_test::coordinateTypes);
    runCase("SparseSegTree/lazy-ownership-lifecycle", contract_test::lifecycle);
    runCase("SparseSegTree/lazy-exhaustive", lazy_test::exhaustive);
    runCase("SparseSegTree/lazy-random-cow-merge-views", lazy_test::randomMixed);
    runCase("SparseSegTree/lazy-prefix-suffix-search", lazy_test::searchCases);
    runCase("SparseSegTree/lazy-nested-view-search", lazy_test::nestedViews);
    runCase("SparseSegTree/lazy-metadata-length", lazy_test::metadataCases);
    runCase("SparseSegTree/lazy-extreme-coordinates", lazy_test::extremes);
    runCase("SparseSegTree/lazy-type-modes", lazy_test::modes);
    runCase("SparseSegTree/lazy-large-domain", lazy_test::largeDomain);
    runCase("SparseSegTree/lazy-footer-int-length", lazy_test::footerExample);
    return 0;
}
