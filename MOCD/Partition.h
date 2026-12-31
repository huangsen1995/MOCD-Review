#pragma once
#include "Timing3.h"
#include <optional>

namespace mocd {
enum class SplitMode { NaturalOnly, Specified, Adaptive, TwoStage };

struct Algorithm2Options {
    SplitMode mode = SplitMode::NaturalOnly;
    std::size_t smax = 1;
    Variables specified;    // 例8、图3按论文指定 b_s，允许指定状态变量
    // 第6.3节式（9）至（11）。成本参数采用例9的演示值，未经实际用时标定。
    double epsilon = 0.25, a = 1.0, h = 1.0, c0 = 1.0, d = 0.5, tau = 0.1;
    std::size_t searchBudget = 50000;  // 候选搜索节点数，不限制诊断枚举
    std::size_t maxVerified = 18;       // 第7.5节，每个自然分量完整核验的候选上限
    std::optional<TimingProfile> timing; // 算法3留空时采用本机计时
    bool decompose = true;
};
struct SplitDecision {
    Variables chosen;
    Variables candidate;
    std::vector<std::size_t> blockSizes;
    double direct = 0, split = 0, gain = 0;
    std::size_t visited = 0;
    std::string reason;
    // 算法3专用记录。direct/split 继续只表示式（10）和（11）的相对成本。
    Variables mandatory;
    std::vector<std::size_t> targetLoads;  // 所选 Π 的原始文字负载，与实际分量数可不同
    std::size_t verified = 0;
    int exitLine = 0;
    std::optional<double> rho;
    // 用于可视化，记录算法3执行时的原始估计值（毫秒），避免从日志反推数值。
    double dirMs = 0, startMs = 0, simpMs = 0, enumMs = 0, mergeMs = 0;
    std::string trace;
};
SplitDecision SelectConnectors(const CNF& f, const Algorithm2Options& opt);
} // namespace mocd
