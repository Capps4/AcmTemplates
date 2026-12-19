#include "../../../../../src/extra/DataStructures/MonotonyStack/code.hpp"
#include "../../../../Support/CaseSupport.hpp"

int main() {
    runCase("MonotonyStack/oracle", [] {
        auto checkLess = [](const std::vector<int>& a) {
            MonotonyStack<int> st(INT_MIN, -1);
            for (int i = 0; i < int(a.size()); ++i) {
                int j = i - 1;
                while (j >= 0 and a[j] >= a[i]) --j;
                CHECK(st.push(a[i], i) == j);
            }
        };
        auto checkGreater = [](const std::vector<int>& a) {
            MonotonyStack<int, std::less_equal<int>> st(INT_MAX, -1);
            for (int i = 0; i < int(a.size()); ++i) {
                int j = i - 1;
                while (j >= 0 and a[j] <= a[i]) --j;
                CHECK(st.push(a[i], i) == j);
            }
        };
        checkLess({5});
        checkGreater({5});
        checkLess({4, 4, 4, 4, 4});
        checkGreater({4, 4, 4, 4, 4});
        checkLess({-10, -5, 0, 5, 10});
        checkGreater({-10, -5, 0, 5, 10});
        checkLess({10, 5, 0, -5, -10});
        checkGreater({10, 5, 0, -5, -10});
        checkLess({INT_MIN + 1, 0, INT_MAX, INT_MIN + 1});
        checkGreater({INT_MAX - 1, 0, INT_MIN, INT_MAX - 1});
        for (int it = 0; it < 20; ++it) {
            std::vector<int> a(80);
            for (auto& x : a) x = randomInt(-20, 20);
            checkLess(a);
            checkGreater(a);
        }
    });
    return 0;
}
