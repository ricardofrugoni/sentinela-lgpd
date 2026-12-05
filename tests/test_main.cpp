#include "testing.hpp"

int main() {
    for (const auto& test : mini_test::registry()) {
        const int before = mini_test::failures();
        test.fn();
        std::cout << (mini_test::failures() == before ? "  ok    " : "  FALHA ") << test.name << '\n';
    }
    const auto total = mini_test::registry().size();
    std::cout << '\n' << total << " testes, " << mini_test::failures() << " verificações falharam\n";
    return mini_test::failures() == 0 ? 0 : 1;
}
