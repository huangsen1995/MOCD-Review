#pragma once
#include "CNF.h"

namespace mocd {
// 第 i 项是子句 i 的分量编号，按首次出现的次序连续编号。
std::vector<std::size_t> ComponentIds(const CNF& f, const Variables& ignored = {});
bool HasEmptyClause(const CNF& f);
std::vector<CNF> ConnectedComponents(const CNF& f, const Variables& ignored = {});
} // namespace mocd
