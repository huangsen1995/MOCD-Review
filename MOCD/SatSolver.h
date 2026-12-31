#pragma once
#include "CNF.h"
#include <optional>

namespace mocd {
// 返回满足赋值。nullopt 表示无解，空赋值则可表示空公式的一个解。
std::optional<Assignment> FindModel(const CNF& formula, bool preferTrue = false);
} // namespace mocd
