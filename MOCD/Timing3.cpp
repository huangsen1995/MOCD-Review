#include "Timing3.h"
#include "Components.h"
#include "MinDiag.h"
#include "Search3.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace mocd {
namespace {
std::size_t ChainLength(std::size_t n) {
    return n < 2 ? 1 : 2 * (n - 1);
}

// 每项做一次预热，随后取五批的中位数。只用独立的短链，不求解待诊断分量。
template<class Work>
double MedianMs(Work work, int repeat) {
    using Clock = std::chrono::steady_clock;
    std::array<double, 5> samples{};
    if (!work()) throw std::runtime_error("计时用例未得到结果");
    for (double& ms : samples) {
        const auto begin = Clock::now();
        for (int i = 0; i < repeat; ++i)
            if (!work()) throw std::runtime_error("计时用例失败");
        const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - begin);
        ms = elapsed.count() / repeat;
    }
    std::sort(samples.begin(), samples.end());
    return samples[2];
}

TimingProfile MeasureLocal() {
    TimingProfile p;
    p.source = "本机短链微计时（当前 C++ 求解器，非论文原型标定）";
    CNF chain;
    FaultIndex faults;
    Variables active;
    for (int n = 0; n <= 13; ++n) {
        if (n) {
            active.insert(n);
            faults.emplace(n, "v" + std::to_string(n));
        }
        if (n < 2) chain = {{1}};
        else {
            if (n == 2) chain.clear();
            chain.push_back({n-1, n});
        }
        p.referenceMs.push_back(MedianMs([&] {
            std::ostringstream sink;
            return !MinDiag(chain, faults, sink).empty();
        }, n < 6 ? 10 : 1));
    }
    const double length = static_cast<double>(ChainLength(active.size()));
    p.startPerItem = MedianMs([&] {
        const auto groups = GroupByState(chain, active);
        return groups.rows.size() == chain.size() && Intersection(groups).empty();
    }, 40) / (length + static_cast<double>(active.size()));
    const Assignment theta{{5, false}};
    p.simplifyPerLit = MedianMs([&] {
        return ConnectedComponents(Restrict(chain, theta)).size() == 2;
    }, 40) / length;
    const DiagnosisFamily left{{1}}, right{{2}};
    p.mergePerBlock = MedianMs([&] {
        DiagnosisFamily merged;
        for (const auto& d : Combine(left, right)) InsertMinimal(merged, d);
        return merged.size() == 1;
    }, 100);
    p.Validate();
    return p;
}
} // namespace

void TimingProfile::Validate() const {
    if (referenceMs.size() < 3) throw std::invalid_argument("时间表至少需要故障数 0、1、2 三项");
    for (double ms : referenceMs)
        if (!std::isfinite(ms) || ms <= 0) throw std::invalid_argument("枚举用时须为正有限数");
    for (double rate : {startPerItem, simplifyPerLit, mergePerBlock})
        if (!std::isfinite(rate) || rate < 0) throw std::invalid_argument("开销须为非负有限数");
}

bool TimingProfile::InRange(std::size_t n, std::size_t length) const {
    return n < referenceMs.size() && length > 0 && length <= ChainLength(referenceMs.size()-1);
}

// 论文未给出时间模型的系数。工程用同故障数短链查表，按文字数线性缩放。
// 超过最后一行时，用末行的单位文字耗时外推，只允许在第10行使用外推的分支估计。
double TimingProfile::Direct(std::size_t n, std::size_t length) const {
    const auto row = std::min(n, referenceMs.size()-1);
    return referenceMs.at(row) * static_cast<double>(length) / static_cast<double>(ChainLength(row));
}

const TimingProfile& LocalTiming() {
    static const auto timing = MeasureLocal();
    return timing;
}

std::string DescribeTiming(const TimingProfile& t) {
    std::ostringstream log;
    log << std::setprecision(10) << t.source << "\n活跃故障数、参考文字数、参考枚举耗时(ms)\n";
    for (std::size_t i = 0; i < t.referenceMs.size(); ++i)
        log << i << '\t' << ChainLength(i) << '\t' << t.referenceMs[i] << '\n';
    log << "启动 ms/项 = " << t.startPerItem << "，化简 ms/文字 = " << t.simplifyPerLit
        << "，合并 ms/块 = " << t.mergePerBlock << "\n";
    return log.str();
}
} // namespace mocd
