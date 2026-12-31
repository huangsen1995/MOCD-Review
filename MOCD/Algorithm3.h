#pragma once
#include "Partition.h"
#include "Diagnosis.h"

namespace mocd {
// 论文第6.3节，算法2第04行调用。只选择连接集，不删除任何诊断。
SplitDecision Algorithm3(const CNF& f0, const FaultIndex& faults, const Algorithm2Options& opt);
} // namespace mocd
