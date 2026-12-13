#include "psychology_internal.hpp"
#include <iostream>
using namespace corerpg::psych::detail;
int main() {
#define SIZE(T) std::cout << #T << " " << sizeof(T) << '\n'
    SIZE(Body);
    SIZE(Cell);
    SIZE(Bodies);
    SIZE(Block);
    SIZE(Decision);
    SIZE(corerpg::TemporalAnchor);
    SIZE(corerpg::psych::body::Capacity);
    SIZE(corerpg::psych::body::Effects);
    SIZE(BodyPtr);
}
