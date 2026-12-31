#include "Algorithm3.h"
#include "Search3.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace mocd {
namespace {
// 频繁进入的第01行只需构造一次字符串，避免逐分量创建流并格式化浮点数。
std::string FormatMs(double x) {
    char buf[64];
    const auto end = std::to_chars(buf, buf + sizeof(buf), x, std::chars_format::general, 9);
    return std::string(buf, end.ptr);
}
std::string Names(const Variables& set, const FaultIndex& faults) {
    std::string s = "{";
    for (Var v : set) {
        if (s.size() > 1) s += ", ";
        s += "b_" + faults.at(v);
    }
    return s + "}";
}

// 算法3 第05、10行共用同一模型。此时搜索成本已经发生，不能再把 Tstart 加进分子。
double RemainingRatio(const TimingProfile& t, std::size_t length, double direct,
                      const Variables& w, const std::vector<BlockSize>& blocks, SplitDecision& stats, std::ostream& log) {
    const double branches = std::exp2(static_cast<double>(w.size()));
    const double simp = branches * static_cast<double>(length) * t.simplifyPerLit;
    double enumeration = 0;
    log << "    实际块(故障数,剩余文字数)";
    for (const auto& b : blocks) {
        enumeration += branches * t.Direct(b.faults, b.literals);
        log << " (" << b.faults << ',' << b.literals << ')';
    }
    const double merge = branches * static_cast<double>(blocks.size()) * t.mergePerBlock;
    stats.simpMs = simp;
    stats.enumMs = enumeration;
    stats.mergeMs = merge;
    const double rho = (simp + enumeration + merge) / direct;
    log << "\n    预计 " << branches << " 个分支，Tsimp=" << simp << " ms，Tenum="
        << enumeration << " ms，Tmerge=" << merge << " ms，ρ=" << rho << '\n';
    return rho;
}

// 第05行。任一前提不成立只代表 ρ 未知，仍须进入第07行。
std::optional<double> EstimateIfApplicable(const CNF& f0, const Variables& active,
        const FaultGroups& groups, const TimingProfile& t, std::size_t length,
        double direct, SplitDecision& stats, std::ostream& log) {
    const auto& u = groups.common;
    if (u.empty() || !t.InRange(active.size(), length)) return std::nullopt;
    for (const auto& c : f0) for (int lit : c)
        if (lit < 0 && u.count(std::abs(lit))) return std::nullopt;
    for (const auto& row : groups.rows)
        if (std::includes(u.begin(), u.end(), row.begin(), row.end())) return std::nullopt;
    const auto blocks = ProjectedBlocks(f0, active, u);
    if (blocks.size() < 2) return std::nullopt;
    return RemainingRatio(t, length, direct, u, blocks, stats, log);
}
} // namespace

SplitDecision Algorithm3(const CNF& f0, const FaultIndex& faults, const Algorithm2Options& opt) {
    if (!std::isfinite(opt.tau) || opt.tau < 0 || opt.tau >= 1 ||
        !std::isfinite(opt.epsilon) || opt.epsilon < 0)
        throw std::invalid_argument("要求 0 <= tau < 1，epsilon >= 0");
    SplitDecision out;
    auto finish = [&](std::string text, int line, const std::string& reason) {
        out.exitLine = line;
        out.reason = reason;
        text += "  [算法3 ";
        if (line < 10) text += '0';
        text += std::to_string(line) + "] " + reason + "，返回 " + Names(out.chosen, faults) + '\n';
        out.trace = std::move(text);
        return out;
    };
    const auto& t = opt.timing ? *opt.timing : LocalTiming();
    t.Validate();
    Variables active;
    std::size_t length = 0;
    // 故障编号一般集中在低位。超出范围的状态文字只计入负载。
    const Var high = faults.empty() ? 0 : faults.rbegin()->first;
    for (const auto& c : f0) {
        length += c.size();
        if (active.size() == faults.size()) continue;
        for (int lit : c) {
            const Var v = std::abs(lit);
            if (v <= high && faults.count(v)) active.insert(v);
        }
    }

    // 01 启动筛选。只统计当前自然分量的活跃故障变量。两个门槛都须严格超过。
    const double direct = out.dirMs = t.Direct(active.size(), length);
    const double start = out.startMs = t.startPerItem * static_cast<double>(active.size() + length);
    std::string header = "  [算法3 01] " + t.source + "\n    活跃故障数=" + std::to_string(active.size())
        + "，L=" + std::to_string(length) + "，Tdir=" + FormatMs(direct)
        + " ms，Tstart=" + FormatMs(start) + " ms，启动门槛=max(4 ms,Tstart)，τ=" + FormatMs(opt.tau) + '\n';
    if (!std::isfinite(direct) || direct <= std::max(4.0, start))
        return finish(std::move(header), 1, "未通过启动筛选，跳过搜索");
    std::ostringstream log;
    log << std::setprecision(9) << header;

    // 02 按非故障变量连通。03 所有组的交集 U 是任何可行连接集的必选部分。
    auto groups = GroupByState(f0, active);
    log << "  [算法3 02] 按非故障变量得到 " << groups.rows.size() << " 组\n";
    for (const auto& row : groups.rows) log << "    " << Names(row, faults) << '\n';
    out.mandatory = groups.common = Intersection(groups);
    log << "  [算法3 03] U=" << Names(groups.common, faults) << "，smax=" << opt.smax << '\n';
    // 04 连接变量预算不足，算法2仍会完整枚举原分量。
    if (groups.common.size() > opt.smax) return finish(log.str(), 4, "必选集超过预算");

    // 05 符合提前估计条件时试算 U。06 提前否决不需要核验负载。
    log << "  [算法3 05] 尝试提前估计 U\n";
    out.rho = EstimateIfApplicable(f0, active, groups, t, length, direct, out, log);
    if (!out.rho) log << "    不满足提前估计条件，ρ 未知\n";
    if (out.rho && 1 - *out.rho <= opt.tau) return finish(log.str(), 6, "提前估计的收益未超过阈值");

    // 07 即使 U 的估计收益很高，仍须检查式（9）的负载、内部变量和真正的跨块集合。
    log << "  [算法3 07] 搜索候选划分\n";
    const auto plan = Search3(f0, active, groups, opt, out, log);
    log << "    完整核验 " << out.verified << " 个候选，访问 " << out.visited << " 个搜索节点\n";
    // 08 没有找到合法划分时回退。
    if (!plan) return finish(log.str(), 8, "预算内没有找到合法划分");
    out.candidate = plan->w;
    out.targetLoads = plan->loads;
    for (const auto& block : plan->actual) out.blockSizes.push_back(block.faults);
    log << "  [算法3 09] W(Π)=" << Names(plan->w, faults) << "，目标块数 " << plan->loads.size() << '\n';
    // 09–10 未提前估计，或最终 W 不等于 U，必须使用最终划分重估。
    if (!out.rho || plan->w != groups.common) {
        log << "  [算法3 10] 按所选划分重估\n";
        out.rho = RemainingRatio(t, length, direct, plan->w, plan->actual, out, log);
    } else log << "    所选集合等于 U，复用第05行的估计\n";

    // 11 只比较剩余用时。12 收益等于阈值时也必须回退。
    out.gain = 1 - *out.rho;
    log << "  [算法3 11] 1−ρ=" << out.gain << "，τ=" << opt.tau << '\n';
    if (std::isfinite(out.gain) && out.gain > opt.tau) {
        out.chosen = plan->w;
        return finish(log.str(), 11, "收益严格超过阈值，采用分割");
    }
    return finish(log.str(), 12, "收益未超过阈值，直接求解");
}
} // namespace mocd
