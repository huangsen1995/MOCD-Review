#pragma once
#include "Partition.h"
#include <optional>
#include <ostream>

namespace mocd {
struct FaultGroups {
    // 每行保存一组中的不同故障变量。不存在状态或辅助变量的子句各占一行。
    std::vector<Variables> rows;
    std::map<Var, std::size_t> frequency;
    Variables common;
};

struct BlockSize {
    std::size_t faults = 0, literals = 0;
};
struct Candidate3 {
    Variables w;
    std::vector<BlockSize> actual;   // 去掉 W 的超边后，含内部变量的实际分量
    std::vector<std::size_t> loads;  // 目标划分 Π 的负载，按原子句的文字数计算
};
FaultGroups GroupByState(const CNF& f0, const Variables& active);
Variables Intersection(const FaultGroups& groups);
std::vector<BlockSize> ProjectedBlocks(const CNF& f0, const Variables& active, const Variables& w);
std::optional<Candidate3> Search3(const CNF& f0, const Variables& active, const FaultGroups& groups,
                                 const Algorithm2Options& opt, SplitDecision& out, std::ostream& log);
} // namespace mocd
