#include "../../../../../src/extra/Tree/DecareTree/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("DecareTree/oracle", [] {
        DecareTree<int> empty({});
        CHECK(empty.root == -1);
        auto checkMin = [](const std::vector<int>& a) {
            DecareTree<int> t(a);
            auto rec = [&](auto&& self, int l, int r, int x) -> void {
                if (l == r) { CHECK(x == -1); return; }
                int p = l;
                for (int i = l + 1; i < r; ++i)
                    if (a[i] <= a[p]) p = i;
                CHECK(x == p);
                self(self, l, p, t.t[x].first);
                self(self, p + 1, r, t.t[x].second);
            };
            rec(rec, 0, int(a.size()), t.root);
        };
        auto checkMax = [](const std::vector<int>& a) {
            DecareTree<int, std::greater<int>> t(a);
            auto rec = [&](auto&& self, int l, int r, int x) -> void {
                if (l == r) { CHECK(x == -1); return; }
                int p = l;
                for (int i = l + 1; i < r; ++i)
                    if (a[i] >= a[p]) p = i;
                CHECK(x == p);
                self(self, l, p, t.t[x].first);
                self(self, p + 1, r, t.t[x].second);
            };
            rec(rec, 0, int(a.size()), t.root);
        };
        checkMin({7});
        checkMax({7});
        checkMin({3, 3, 3, 3, 3});
        checkMax({3, 3, 3, 3, 3});
        checkMin({INT_MIN, 0, INT_MAX, INT_MIN, INT_MAX});
        checkMax({INT_MIN, 0, INT_MAX, INT_MIN, INT_MAX});
        std::vector<int> asc(32), desc(32);
        std::iota(asc.begin(), asc.end(), -16);
        std::iota(desc.rbegin(), desc.rend(), -16);
        checkMin(asc);
        checkMax(asc);
        checkMin(desc);
        checkMax(desc);
        for (int it = 0; it < 30; ++it) {
            std::vector<int> a(30);
            for (auto& x : a) x = randomInt(0, 5);
            checkMin(a);
            checkMax(a);
        }
        // Linear-time iterative build on deep monotone chains.
        std::vector<int> chain(4000);
        std::iota(chain.begin(), chain.end(), 0);
        DecareTree<int> incTree(chain);
        CHECK(incTree.root == 0);
        for (int i = 0; i < 4000; ++i)
            CHECK(incTree.t[i].first == -1 and incTree.t[i].second == (i + 1 < 4000 ? i + 1 : -1));
        std::reverse(chain.begin(), chain.end());
        DecareTree<int> decTree(chain);
        CHECK(decTree.root == 3999);
        for (int i = 0; i < 4000; ++i)
            CHECK(decTree.t[i].second == -1 and decTree.t[i].first == (i > 0 ? i - 1 : -1));
    });
    return 0;
}
