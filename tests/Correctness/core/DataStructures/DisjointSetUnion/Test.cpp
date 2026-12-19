#include "../../../../Support/CaseSupport.hpp"
#include "../../../../../src/core/DataStructures/DisjointSetUnion/code.hpp"
#include "../../../../Support/TestSupport.hpp"
#include <algorithm>

int coreCases() {
    DSU empty;
    CHECK(empty.size.empty());
    for (int trial = 0; trial < 8; ++trial) {
        test_context::step = trial;
        int n = randomInt(1, 100);
        DSU d(n);
        std::vector<int> labels(n), cnt(n, 1);
        std::iota(labels.begin(), labels.end(), 0);
        for (int step = 0; step < 32; ++step) {
        test_context::step = step;
            int x = randomInt(0, n - 1), y = randomInt(0, n - 1);
            int a = labels[x], b = labels[y], leader = d.find(x);
            d.Union(x, y);
            if (a != b) {
                for (int& label : labels) if (label == b) label = a;
                cnt[a] += cnt[b];
                cnt[b] = 0;
            }
            CHECK(d.find(y) == leader);
            for (int i = 0; i < n; ++i) {
                CHECK(d.size[d.find(i)] == cnt[labels[i]]);
                CHECK((d.find(x) == d.find(i)) == (labels[x] == labels[i]));
            }
        }
        d.init(n);
        for (int i = 0; i < n; ++i) CHECK(d.find(i) == i && d.size[i] == 1);
    }
    DSU chain(4096);
    for (int i = 1; i < 4096; ++i) chain.Union(i, i - 1);
    CHECK(chain.size[chain.find(0)] == 4096 && chain.find(0) == 4095);
    std::cout << "DSU: label/size oracle, directional leaders, reset, empty and 4096 chain PASS\n";
    return 0;
}

#include "../../../../../src/core/DataStructures/DisjointSetUnion/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

namespace boundary_cases {
void verifyAdded(int n, int shape) {
    DSU d(n);
    std::vector<int> p(n), cnt(n, 1);
    std::iota(p.begin(), p.end(), 0);
    for (int i = 0; i < n; ++i) {
        int a = shape ? 0 : i, b = (i * 7 + 3) % n, old = p[b], to = p[a];
        d.Union(a, b);
        if (old != to) {
            for (auto &x : p)
                if (x == old)
                    x = to;
            cnt[to] += cnt[old];
            cnt[old] = 0;
        }
        for (int u = 0; u < n; ++u) {
            CHECK(d.size[d.find(u)] == cnt[p[u]]);
            for (int v = 0; v < n; ++v)
                CHECK((d.find(u) == d.find(v)) == (p[u] == p[v]));
        }
    }
    d.init(n);
    for (int i = 0; i < n; ++i)
        CHECK(d.size[d.find(i)] == 1);
}

int run() {
    runCase("DisjointSetUnion/empty", [] {
        verifyAdded(0, 0);
    });
    runCase("DisjointSetUnion/single", [] {
        verifyAdded(1, 0);
    });
    runCase("DisjointSetUnion/pair", [] {
        verifyAdded(2, 0);
    });
    runCase("DisjointSetUnion/star", [] {
        verifyAdded(3, 1);
    });
    runCase("DisjointSetUnion/partition-reset", [] {
        verifyAdded(32, 1);
    });
    return 0;
}
}

int main() {
    runCase("DisjointSetUnion/oracle-and-contracts", [] { CHECK(coreCases() == 0); });
    CHECK(boundary_cases::run() == 0);
    return 0;
}
