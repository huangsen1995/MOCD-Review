#pragma once
#include "Algorithm1.h"
#include "Diagnosis.h"
#include "Partition.h"

namespace mocd {
struct BranchSummary {
    std::size_t component = 0;
    Assignment theta;
    std::size_t blocks = 0;
    bool conflict = false;
    DiagnosisFamily candidates;  // 第14行之前的分支内极小诊断
};
struct Algorithm2Result {
    DiagnosisFamily diagnoses;
    FaultIndex faults;
    std::vector<SplitDecision> decisions;
    std::vector<BranchSummary> branches;
    std::size_t blockCalls = 0;
    std::string trace;
    // 记录算法2第04行中算法3的实际耗时，便于在总时间里剔除嵌套调用。
    double selectionSeconds = 0.0;
    SplitDecision TimedSelection(const CNF& component, const Algorithm2Options& options);
};

// 直接接收算法1的 Result。只读 compressed、fault 和变量名，full 保留给独立验证器。
Algorithm2Result Algorithm2(const Result& input, const Algorithm2Options& options = {});
} // namespace mocd
