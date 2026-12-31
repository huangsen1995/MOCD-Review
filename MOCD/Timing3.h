#pragma once
#include "CNF.h"
#include <cstddef>

namespace mocd {
// 算法3使用毫秒。此接口单独维护，不把式（10）的相对成本当成毫秒。
struct TimingProfile {
    std::string source;
    // 下标为活跃故障数。0 表示一个纯状态单元，1 表示单个故障单元，
    // n>=2 表示 n 个故障变量组成的正文字链，共 2(n-1) 个文字。
    std::vector<double> referenceMs;
    double startPerItem = 0;       // 分组、建立搜索结构，每个故障变量或文字
    double simplifyPerLit = 0;     // 每个分支每个输入文字
    double mergePerBlock = 0;      // 每分支每块，单个局部诊断的近似
    void Validate() const;
    double Direct(std::size_t faults, std::size_t literals) const;
    bool InRange(std::size_t faults, std::size_t literals) const;
};

// 首次使用时测量一次，整个进程复用。可通过 options.timing 传入其他标定表。
const TimingProfile& LocalTiming();
std::string DescribeTiming(const TimingProfile& timing);
} // namespace mocd
