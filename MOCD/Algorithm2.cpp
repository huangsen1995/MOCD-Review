#include "Algorithm2.h"
#include "Components.h"
#include "MinDiag.h"
#include "Algorithm3.h"
#include <sstream>
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
namespace mocd {
namespace {
// 算法1已输出规范 CNF。独立调用时仍检查文字、重言式和子句的严格顺序。
bool Canonical(const CNF& f) {
    const Clause* prev = nullptr;
    for (const auto& c : f) {
        if (prev && !(*prev < c)) return false;
        prev = &c;
        int last = (std::numeric_limits<int>::min)();
        for (int l : c) {
            if (!l || l <= last) return false;
            last = l;
        }
        for (int l : c) {
            if (l > 0) break;
            if (std::binary_search(c.begin(), c.end(), -l)) return false;
        }
    }
    return true;
}

// 第06行。按 1、0 的次序枚举，不把连接变量数限制在机器字长之内。
// 空赋值也要进入循环一次，这样 W 为空时会直接求解原始分量。
bool NextAssignment(Assignment& theta) {
    for (auto it = theta.rbegin(); it != theta.rend(); ++it) {
        if (it->second) { it->second = false; return true; }
        it->second = true;
    }
    return false;
}

void ShowChange(const DiagnosisFamily& before, const DiagnosisFamily& current,
                const DiagnosisFamily& after, const FaultIndex& index, std::ostream& log) {
    DiagnosisFamily united = before;
    united.insert(current.begin(), current.end());
    log << "  [14] 去重后 " << united.size() << " 项";
    for (const auto& d : united) if (!after.count(d))
        log << "，删除严格超集 " << ShowDiagnosis(d, index);
    log << "，保留 " << ShowFamily(after, index) << '\n';
}
} // namespace

Algorithm2Result Algorithm2(const Result& input, const Algorithm2Options& opt) {
    Algorithm2Result out;
    std::ostringstream log;
    // 只为需要打印的子句解析名称，避免为整个状态空间复制字符串。
    std::map<Var, Name> names;
    for (const auto& [name, v] : input.fault) {
        if (v <= 0 || !out.faults.emplace(v, name).second)
            throw std::invalid_argument("故障变量编号必须唯一且为正数");
        names[v] = "b_" + name;
    }
    CNF buffer;
    const CNF& formula = Canonical(input.compressed) ? input.compressed : (buffer = Normalize(input.compressed));
    auto nameOf = [&](Var v) -> const Name& {
        auto it = names.find(v);
        if (it != names.end()) return it->second;
        auto found = input.names.find(v);
        return names.emplace(v, found != input.names.end() ? found->second : "v" + std::to_string(v)).first->second;
    };
    auto describe = [&](const CNF& f) {
        if (externalModel && f.size() > 100) return "代入后子句数 " + std::to_string(f.size());
        for (const auto& c : f) for (int l : c) nameOf(std::abs(l));
        return FormatCNF(f, names);
    };
    log << "算法2  分解与极小诊断枚举\n";
    // 01 含空子句即为假。无诊断 ∅ 与仅有空诊断 {∅} 必须区分。
    if (HasEmptyClause(formula)) {
        out.trace = log.str() + "[01] 含空子句，无解 ∅\n";
        return out;
    }
    if (opt.mode == SplitMode::Specified) {
        const auto active = Support(formula);
        for (Var v : opt.specified) if (!active.count(v))
            throw std::invalid_argument("指定的连接变量未出现在压缩公式中");
    }
    // 02 空诊断是独立组合的单位元。空公式跳过第03行，直接返回此集合族。
    DiagnosisFamily global{Diagnosis{}};
    const auto components = opt.decompose || formula.empty() ? ConnectedComponents(formula) : std::vector<CNF>{formula};  // 03 先对完整压缩公式按变量连通性分解。
    log << (opt.decompose ? "[03] 自然连通分量 " : "[03] 整体求解 ") << components.size() << " 个\n";
    for (const auto& f0 : components) {
        // 04 TwoStage 调用算法3。其余模式沿用手动指定、自然分解或式（11）。
        out.decisions.push_back(opt.mode == SplitMode::TwoStage
            ? out.TimedSelection(f0, opt) : SelectConnectors(f0, opt));
        const auto& decision = out.decisions.back();
        const auto& w = decision.chosen;
        log << decision.trace << "[04] 分量 " << out.decisions.size() << "，" << decision.reason << "，W = {";
        for (Var v : w) log << (v == *w.begin() ? "" : ", ") << nameOf(v);
        log << "}\n";
        if (decision.split > 0) log << "  直接成本 " << decision.direct << "，分割成本 "
                                    << decision.split << "，收益 " << 100 * decision.gain << "%\n";
        // 05 各赋值分支属于备选解释，当前还没有可行候选。
        DiagnosisFamily d0;
        Assignment theta;
        for (Var v : w) theta[v] = true;
        // 06 枚举 W 的所有赋值，包括 W 为空时唯一的空赋值。
        do {
            BranchSummary summary;
            summary.component = out.decisions.size();
            summary.theta = theta;
            log << "  [06] 分支";
            if (theta.empty()) log << " 空赋值";
            for (const auto& [v, value] : theta) log << ' ' << nameOf(v) << '=' << value;
            // 07 仅代入 theta，不提前传播并丢掉表示故障的剩余单元子句。
            CNF restricted;
            if (!theta.empty()) restricted = Restrict(f0, theta);
            const CNF& f = theta.empty() ? f0 : restricted;
            log << "\n  [07] " << describe(f) << '\n';
            // 08 空子句只否定当前分支，继续下一赋值。
            if (HasEmptyClause(f)) {
                summary.conflict = true;
                out.branches.push_back(std::move(summary));
                log << "  [08] 出现空子句，跳过本分支\n";
                continue;
            }
            // 09 式（6）。只有固定为真的故障变量计入 ΔW；状态变量不计入。
            DiagnosisFamily branch{FixedFaults(theta, out.faults)};
            log << "  [09] 固定故障 " << ShowDiagnosis(*branch.begin(), out.faults) << '\n';
            // 10 重新分组。真公式没有剩余块，保留第09行确定的故障。
            // 无连接变量时 f0 已经是一个自然连通分量，直接复用。
            const bool reuse = opt.decompose && theta.empty();
            std::vector<CNF> blocks;
            if (!reuse) blocks = ConnectedComponents(f);
            summary.blocks = reuse ? 1 : blocks.size();
            log << "  [10] 剩余独立块 " << summary.blocks << " 个\n";
            for (std::size_t j=0; j < summary.blocks; ++j) {
                const auto& fj = reuse ? f0 : blocks[j];
                // 11 在每个块内用真子集检验和式（8）做完整枚举。
                ++out.blockCalls;
                const auto local = MinDiag(fj, out.faults, log);
                // 12 式（6）。从两边各取一个诊断，做集合并。
                branch = Combine(branch, local);
                log << "    [12] 分支内组合 " << ShowFamily(branch, out.faults) << '\n';
                // 13 任一块无解，当前分支不再贡献候选。
                if (branch.empty()) { log << "    [13] 当前块无解\n"; break; }
            }
            // 14 式（7）。每个分支结束都按包含关系删除严格超集，而非只去重。
            const auto before = d0;
            for (const auto& d : branch) InsertMinimal(d0, d);
            ShowChange(before, branch, d0, out.faults, log);
            summary.candidates = std::move(branch);
            out.branches.push_back(std::move(summary));
        } while (NextAssignment(theta));
        // 15 某个自然分量无解则全局无解。
        if (d0.empty()) {
            out.trace = log.str() + "[15] 分量无解，全局无解 ∅\n";
            return out;
        }
        // 16 式（5）。独立分量不共享变量，组合后不需要跨分量再筛选。
        if (d0.size() != 1 || !d0.begin()->empty()) global = Combine(global, d0);
        log << "[16] 独立分量组合 " << ShowFamily(global, out.faults) << '\n';
    }
    // 17 全部子集极小诊断，允许不同基数的解同时存在。
    out.diagnoses = std::move(global);
    log << "[17] 返回 " << out.diagnoses.size() << " 个子集极小诊断 "
        << ShowFamily(out.diagnoses, out.faults) << '\n';
    out.trace = log.str();
    return out;
}
} // namespace mocd

#include <chrono>
namespace mocd {
SplitDecision Algorithm2Result::TimedSelection(const CNF& f, const Algorithm2Options& opt) {
    const auto begin = std::chrono::steady_clock::now();
    auto decision = Algorithm3(f, faults, opt);
    selectionSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    return decision;
}
} // namespace mocd
