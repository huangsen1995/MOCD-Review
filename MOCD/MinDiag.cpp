#include "MinDiag.h"
#include "SatSolver.h"
#include <ostream>
#include <sstream>
#include "BlockSat.h"

namespace mocd {
namespace {
void LogBlocked(const Diagnosis& d, const FaultIndex& faults, std::ostream& log) {
    log << "，无可行真子集。式（8）阻塞 ";
    if (d.empty()) log << "空子句";
    for (Var v : d) {
        if (v != *d.begin()) log << " ∨ ";
        log << "¬b_" << faults.at(v);
    }
    log << '\n';
}
DiagnosisFamily OriginalMinDiag(const CNF& original, const FaultIndex& faults, std::ostream& log) {
    // 算法2 第11行。search 专用于新候选，original 始终保留分支中未阻塞的原始块。
    CNF search = original;
    DiagnosisFamily result;
    const auto vars = Support(original);
    while (const auto model = FindModel(search, true)) {
        Diagnosis d = FixedFaults(*model, faults);
        log << "    [11] 候选 " << ShowDiagnosis(d, faults);
        while (!d.empty()) {
            // 将块内 D 之外的故障变量全部固定为 0，D 中至少有一个取 0。
            // 允许多个故障同时取消，状态和辅助变量仍由 SAT 求解器自由选择。
            CNF smaller = original;
            for (Var v : vars)
                if (faults.count(v) && !d.count(v)) smaller.push_back({-v});
            smaller.push_back(Block(d));
            const auto sub = FindModel(smaller);
            if (!sub) break;
            d = FixedFaults(*sub, faults);
            log << " → " << ShowDiagnosis(d, faults);
        }
        result.insert(d);
        search.push_back(Block(d));
        LogBlocked(d, faults, log);
    }
    log << "    [11] 搜索公式不可满足，该块枚举结束\n";
    return result;
}
} // namespace

DiagnosisFamily MinDiag(const CNF& original, const FaultIndex& faults, std::ostream& log) {
    // 保留未挂接外部求解器的论文演示路径，亦可作为完整的回退算法。
    if (!externalModel) return OriginalMinDiag(original, faults, log);
    // 独立单元块已完全确定，无须为一个文字建立监视表。
    if (original.size() == 1 && original.front().size() == 1) {
        const int l = original.front().front();
        if (l == 0 || l == (std::numeric_limits<int>::min)())
            return OriginalMinDiag(original, faults, log);
        Diagnosis d;
        if (l > 0 && faults.count(l)) d.insert(l);
        log << "    [11] 单元子句直接确定 " << ShowDiagnosis(d, faults) << '\n';
        return {d};
    }
    try {
        detail::BlockSat sat(original, faults);
        std::ostringstream trace;
        DiagnosisFamily result;
        while (auto d = sat.solve()) {
            trace << "    [11] 候选 " << ShowDiagnosis(*d, faults);
            for (;;) {
                // 提前阻塞 D 和它的超集。若缩减到 E ⊂ D，Block(E) 已蕴涵 Block(D)。
                // 旧阻塞不会排除 D 的子集，否则 D 自己也不可能满足该阻塞。
                sat.exclude(*d);
                if (d->empty()) break;
                auto smaller = sat.solve(&*d);
                if (!smaller) break;
                d = std::move(smaller);
                trace << " → " << ShowDiagnosis(*d, faults);
            }
            result.insert(*d);
            LogBlocked(*d, faults, trace);
        }
        log << trace.str() << "    [11] 搜索公式不可满足，该块枚举结束\n";
        return result;
    } catch (const detail::RetryOriginal&) {
        // 工作量超限不代表 UNSAT。丢弃本次搜索的全部中间结果和日志。
        return OriginalMinDiag(original, faults, log);
    }
}
} // namespace mocd
