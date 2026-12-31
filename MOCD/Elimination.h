#pragma once
#include "CNF.h"
#include <cstddef>

namespace mocd {
struct Projection {
    CNF formula;
    std::size_t pairs = 0;
    bool complete = false;
};

// 算法1的 local 已规范化。面向任意外部输入仍使用下方的 ElimB。
Projection ElimCanonical(const CNF& local, const Variables& internal, std::size_t budget);

// 每个区域单独计数。超出 B 时返回原式，不发布消到一半的结果。
Projection ElimB(const CNF& original, const Variables& internal, std::size_t budget);
} // namespace mocd
