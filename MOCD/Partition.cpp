#include "Partition.h"
#include "Components.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>

namespace mocd {
namespace {
double Cost(std::size_t n, const Algorithm2Options& opt) {
    return opt.h + std::exp2(opt.a * static_cast<double>(n));
}

// 第6.3节。删除连接变量的超边，估计实际块大小。此时尚未代入任何布尔值。
std::vector<std::size_t> EstimateBlocks(const CNF& f, const Variables& w) {
    CNF reduced;
    for (const auto& c : f) {
        Clause keep;
        for (int lit : c) if (!w.count(std::abs(lit))) keep.push_back(lit);
        if (!keep.empty()) reduced.push_back(std::move(keep));
    }
    std::vector<std::size_t> sizes;
    for (const auto& part : ConnectedComponents(reduced)) sizes.push_back(Support(part).size());
    return sizes;
}

// 根据各块中的变量集合计算跨块变量，检查每块均有内部变量。
bool Boundary(const std::vector<Variables>& blocks, Variables& w) {
    Variables seen;
    for (const auto& group : blocks) for (Var v : group)
        if (!seen.insert(v).second) w.insert(v);
    for (const auto& group : blocks)
        if (std::all_of(group.begin(), group.end(), [&](Var v) { return w.count(v); })) return false;
    return true;
}
} // namespace

SplitDecision SelectConnectors(const CNF& f, const Algorithm2Options& opt) {
    SplitDecision result;
    const auto all = Support(f);
    if (opt.mode == SplitMode::TwoStage)
        throw std::invalid_argument("两阶段选择需要故障映射，请通过 Algorithm2 或 Algorithm3 调用");
    if (opt.mode == SplitMode::Specified) {
        for (Var v : opt.specified) if (all.count(v)) result.chosen.insert(v);
        if (result.chosen.size() > opt.smax) throw std::invalid_argument("指定的连接变量数超过 smax");
        result.reason = "使用指定集合与本分量的交集";
        return result;
    }
    if (opt.mode == SplitMode::NaturalOnly || opt.smax == 0) {
        result.reason = "仅自然分解";
        return result;
    }
    for (double x : {opt.a, opt.h, opt.c0, opt.d, opt.tau, opt.epsilon})
        if (!std::isfinite(x) || x < 0) throw std::invalid_argument("划分参数必须为非负有限数");
    if (opt.a == 0 || opt.tau >= 1) throw std::invalid_argument("要求 a > 0 且 tau < 1");

    // 第04行的基本自适应策略。大分量、超预算和浮点溢出均安全回退到 W 为空。
    result.direct = Cost(all.size(), opt);
    if (f.size() > 64 || !std::isfinite(result.direct)) {
        result.reason = "超出小规模划分搜索范围，直接求解";
        return result;
    }
    std::size_t literals = 0;
    for (const auto& c : f) literals += c.size();
    const double length = static_cast<double>(literals);
    double best = std::numeric_limits<double>::infinity();
    bool exhausted = false;
    for (std::size_t k = 2; k <= 4 && k <= f.size(); ++k) {
        // 式（9）。按首次出现顺序编号块，跳过仅由块编号置换产生的重复划分。
        const double limit = (1 + opt.epsilon) * length / static_cast<double>(k);
        std::vector<std::size_t> group(f.size()), load(k);
        std::size_t minCut = opt.smax;
        double score = std::numeric_limits<double>::infinity();
        Variables winner;
        std::vector<std::size_t> sizes;
        std::function<void(std::size_t, std::size_t)> visit =
            [&](std::size_t i, std::size_t used) {
                if (exhausted || f.size() - i < k - used) return;
                if (result.visited >= opt.searchBudget) { exhausted = true; return; }
                ++result.visited;
                if (i != f.size()) {
                    for (std::size_t j = 0; j < k && j <= used; ++j) {
                        if (static_cast<double>(load[j] + f[i].size()) > limit) continue;
                        group[i] = j;
                        load[j] += f[i].size();
                        visit(i + 1, std::max(used, j + 1));
                        load[j] -= f[i].size();
                        if (exhausted) return;
                    }
                    return;
                }
                std::vector<Variables> blocks(k);
                for (std::size_t row = 0; row < f.size(); ++row)
                    for (int lit : f[row]) blocks[group[row]].insert(std::abs(lit));
                Variables w;
                if (!Boundary(blocks, w) || w.empty() || w.size() > minCut) return;
                auto actual = EstimateBlocks(f, w);
                if (actual.size() < 2) return;
                // 式（10）。同一目标块数先最小化连接数，再比较成本。
                double branch = opt.d * length;
                for (auto n : actual) branch += Cost(n, opt);
                const double split = opt.c0 + std::exp2(static_cast<double>(w.size())) * branch;
                if (w.size() < minCut || split < score) {
                    minCut = w.size();
                    winner = std::move(w);
                    score = split;
                    sizes = std::move(actual);
                }
            };
        visit(0, 0);
        if (exhausted) {
            result.reason = "划分搜索超出预算，回退直接求解";
            return result;
        }
        if (score < best) {
            best = score;
            result.candidate = std::move(winner);
            result.blockSizes = std::move(sizes);
        }
    }
    if (!std::isfinite(best)) {
        result.reason = "无可行划分，直接求解";
        return result;
    }
    // 式（11）。严格超过阈值才分割，拒绝分割也须完整枚举当前分量。
    result.split = best;
    result.gain = 1 - best / result.direct;
    if (result.gain > opt.tau) {
        result.chosen = result.candidate;
        result.reason = "预测收益超过阈值";
    } else result.reason = "预测收益未超过阈值，直接求解";
    return result;
}
} // namespace mocd
