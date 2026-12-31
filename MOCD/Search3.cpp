#include "Search3.h"
#include "Components.h"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <tuple>
#include <utility>

namespace mocd {
FaultGroups GroupByState(const CNF& f0, const Variables& active) {
    FaultGroups result;
    // 第02行。忽略故障超边，剩余的状态变量、辅助变量仍按绝对编号连通。
    const auto ids = ComponentIds(f0, active);
    const Var high = active.empty() ? 0 : *active.rbegin();
    for (std::size_t i=0; i < f0.size(); ++i) {
        if (ids[i] == result.rows.size()) result.rows.emplace_back();
        auto& row = result.rows[ids[i]];
        for (int l : f0[i]) {
            const Var v = std::abs(l);
            if (v <= high && active.count(v) && row.insert(v).second)
                ++result.frequency[v];
        }
    }
    return result;
}

Variables Intersection(const FaultGroups& groups) {
    // 第03行。出现组数等于总组数，等价于对所有行取交集。
    Variables common;
    for (const auto& [v, count] : groups.frequency)
        if (count == groups.rows.size()) common.insert(v);
    return common;
}

namespace {
struct Piece {
    std::size_t load = 0;   // 原子句文字数，包含 W
    BlockSize size;         // 仅统计不属于 W 的故障变量和文字
    Variables touched;      // 这部分子句中出现的 W 的成员
};

// 第05、07行。在原 F0 上忽略 W 的超边，保留所有子句。即使某组失去了
// 最后一个故障变量，也能区分仍有状态变量的块和只含 W 的待分配子句。
std::vector<Piece> Pieces(const CNF& f0, const Variables& active, const Variables& w) {
    std::vector<Piece> pieces;
    const auto ids = ComponentIds(f0, w);
    std::vector<Variables> local;
    const Var high = active.empty() ? 0 : *active.rbegin();
    for (std::size_t i=0; i < f0.size(); ++i) {
        const auto id = ids[i];
        if (id == pieces.size()) { pieces.emplace_back(); local.emplace_back(); }
        auto& p = pieces[id];
        p.load += f0[i].size();
        for (int lit : f0[i]) {
            const Var v = std::abs(lit);
            if (w.count(v)) p.touched.insert(v);
            else {
                ++p.size.literals;
                if (v <= high && active.count(v) && local[id].insert(v).second) ++p.size.faults;
            }
        }
    }
    return pieces;
}

std::vector<BlockSize> Actual(const std::vector<Piece>& pieces) {
    std::vector<BlockSize> blocks;
    for (const auto& part : pieces) if (part.size.literals) blocks.push_back(part.size);
    return blocks;
}

// 第07行。每个实际分量不可拆开，否则会引入 W 以外的跨块变量。
// 再检查每个 w 是否确实至少出现在两个目标块中，排除虚假的 W。
bool CheckBoundary(const std::vector<Piece>& parts, const std::vector<std::size_t>& owner,
                   const Variables& w, std::size_t k) {
    std::vector<bool> internal(k);
    std::map<Var, std::size_t> first;
    Variables crossed;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].size.literals) internal[owner[i]] = true;
        for (Var v : parts[i].touched) {
            auto [it, fresh] = first.emplace(v, owner[i]);
            if (!fresh && it->second != owner[i]) crossed.insert(v);
        }
    }
    return crossed == w && std::all_of(internal.begin(), internal.end(), [](bool x) { return x; });
}

// 式（9）。实际分量数可大于目标块数，允许把多个互相独立的分量装入同一块。
// 迭代回溯按块首次出现顺序打破对称性。预算只约束选择器，永不截断算法2的枚举。
bool Pack(const std::vector<Piece>& pieces, Candidate3& plan, std::size_t k, double limit,
          std::size_t& visited, std::size_t budget) {
    const auto n = pieces.size();
    if (static_cast<double>(pieces.front().load) > limit) return false;
    std::vector<std::size_t> load(k), owner(n), next(n), used(n+1);
    std::size_t i = 0;
    while (visited < budget) {
        ++visited;
        if (i == n) {
            if (used[i] == k && CheckBoundary(pieces, owner, plan.w, k)) {
                plan.loads = std::move(load);
                return true;
            }
        } else if (n - i >= k - used[i] && next[i] < k && next[i] <= used[i]) {
            const auto j = next[i]++;
            if (static_cast<double>(load[j] + pieces[i].load) > limit) continue;
            owner[i] = j;
            load[j] += pieces[i].load;
            used[i+1] = std::max(used[i], j+1);
            ++i;
            continue;
        }
        if (i == 0) return false;
        if (i < n) next[i] = 0;
        --i;
        load[owner[i]] -= pieces[i].load;
    }
    return false;
}

// 若各组都有剩余故障变量，按组的故障超边即可判断能否断开。
// 一旦有组丢失全部故障变量，不能把该组丢掉，交给原始 F0 完整核验。
bool NeedsCheck(const FaultGroups& groups, const Variables& w) {
    CNF projected;
    for (const auto& row : groups.rows) {
        Clause left;
        for (Var v : row) if (!w.count(v)) left.push_back(v);
        if (left.empty()) return true;
        projected.push_back(std::move(left));
    }
    const auto ids = ComponentIds(projected);
    return std::any_of(ids.begin(), ids.end(), [](std::size_t id) { return id != 0; });
}

// 相同 |W| 时，先比较最大实际块中的故障数，再比较最大实际文字负载
// 和目标块峰值。最后按变量编号消除并列，便于逐次调试。
auto Rank(const Candidate3& p) {
    std::size_t faults = 0, length = 0;
    for (const auto& b : p.actual) {
        faults = std::max(faults, b.faults);
        length = std::max(length, b.literals);
    }
    return std::make_tuple(faults, length, *std::max_element(p.loads.begin(), p.loads.end()), p.w);
}

bool Advance(std::vector<std::size_t>& pick, std::size_t pool) {
    for (std::size_t i = pick.size(); i > 0; --i) {
        if (pick[i-1] >= pool - pick.size() + i-1) continue;
        ++pick[i-1];
        for (std::size_t j = i; j < pick.size(); ++j) pick[j] = pick[j-1] + 1;
        return true;
    }
    return false;
}
} // namespace

std::vector<BlockSize> ProjectedBlocks(const CNF& f0, const Variables& active, const Variables& w) {
    return Actual(Pieces(f0, active, w));
}

std::optional<Candidate3> Search3(const CNF& f0, const Variables& active, const FaultGroups& groups,
                                 const Algorithm2Options& opt, SplitDecision& out, std::ostream& log) {
    if (groups.rows.size() < 2 || groups.common.size() > opt.smax) return std::nullopt;
    // 第07行。只从跨组的故障变量中补选。U 非空时先单独核验 U，自小到大逐层搜索。
    std::vector<Var> pool;
    for (const auto& [v, count] : groups.frequency)
        if (count > 1 && !groups.common.count(v)) pool.push_back(v);
    std::stable_sort(pool.begin(), pool.end(), [&](Var a, Var b) {
        return groups.frequency.at(a) > groups.frequency.at(b);
    });
    std::size_t length = 0;
    for (const auto& c : f0) length += c.size();
    const auto maxExtra = std::min(pool.size(), opt.smax - groups.common.size());
    std::optional<Candidate3> best;
    for (std::size_t extra = groups.common.empty() ? 1 : 0; extra <= maxExtra; ++extra) {
        std::vector<std::size_t> pick(extra);
        std::iota(pick.begin(), pick.end(), std::size_t{0});
        do {
            if (out.visited >= opt.searchBudget || out.verified >= opt.maxVerified) {
                log << "    达到搜索或完整核验上限，保留已通过的候选\n";
                return best;
            }
            ++out.visited;
            Candidate3 plan;
            plan.w = groups.common;
            for (auto idx : pick) plan.w.insert(pool[idx]);
            if (!NeedsCheck(groups, plan.w)) continue;
            ++out.verified;
            auto parts = Pieces(f0, active, plan.w);
            plan.actual = Actual(parts);
            if (plan.actual.size() < 2) {
                log << "    原公式核验后不足两个含内部变量的实际块\n";
                continue;
            }
            std::stable_sort(parts.begin(), parts.end(), [](const Piece& x, const Piece& y) {
                return x.load > y.load;
            });
            log << "    核验 W 的编号 {";
            for (Var v : plan.w) log << (v == *plan.w.begin() ? "" : ",") << v;
            log << "}，实际块 " << plan.actual.size();
            for (std::size_t k = 2; k <= 4 && k <= plan.actual.size(); ++k) {
                const double limit = (1 + opt.epsilon) * static_cast<double>(length) / static_cast<double>(k);
                if (!Pack(parts, plan, k, limit, out.visited, opt.searchBudget)) continue;
                log << "\n      k=" << k << "，各块负载";
                for (auto n : plan.loads) log << ' ' << n;
                log << "，上限 " << limit << "，跨块变量核验通过";
                if (!best || Rank(plan) < Rank(*best)) best = plan;
            }
            if (!plan.loads.empty()) log << '\n';
            else log << (out.visited >= opt.searchBudget ?
                "，节点预算耗尽\n" : "，未通过负载或跨块检查\n");
        } while (Advance(pick, pool.size()));
        if (best) return best;
    }
    return std::nullopt;
}
} // namespace mocd
