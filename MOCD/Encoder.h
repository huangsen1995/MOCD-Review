#pragma once
#include "Program.h"

namespace mocd {
// 数组按局部变量编号索引。-1 未确定，0 假，1 真。
struct Facts {
    std::vector<signed char> hard, targets;
    CNF external;
    Var lastInput = 0;
};
Facts PrepareFacts(const Program& p, const Layout& l, const Observation& obs);
CNF LocalOriginal(const Layout& l, const Region& r, const CNF& general, const Facts& facts);
struct Context {
    Assignment inputs, hard, targets;
    CNF external;
};
Context MakeContext(const Program& p, const Layout& l, const Observation& obs);
CNF EncodeRegion(const Program& p, const Layout& l, const Region& r);
CNF Original(const Program& p, const Layout& l, const Region& r,
             const CNF& general, const Context& ctx);
Assignment FixedBoundary(const Region& r, const Context& ctx);
} // namespace mocd
