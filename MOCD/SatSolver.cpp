#include "SatSolver.h"
#include <cstdlib>
#include <utility>

namespace mocd {
namespace {
// 返回具体模型的 DPLL。算法1的 Satisfiable 保持独立，供结果核验。
std::optional<Assignment> Search(CNF f, Assignment values, bool preferTrue) {
    while (!f.empty()) {
        Assignment units;
        Var branch = 0;
        for (const auto& c : f) {
            if (c.empty()) return std::nullopt;
            if (c.size() == 1) {
                const int lit = c.front();
                const auto [pos, fresh] = units.emplace(std::abs(lit), lit > 0);
                if (!fresh && pos->second != (lit > 0)) return std::nullopt;
            }
            for (int lit : c)
                if (branch == 0 || std::abs(lit) < branch) branch = std::abs(lit);
        }
        if (!units.empty()) {
            values.insert(units.begin(), units.end());
            f = Restrict(f, units);
            continue;
        }
        // 搜索候选时优先尝试真，缩减候选时优先尝试假。两种取值都可回溯。
        for (bool value : {preferTrue, !preferTrue}) {
            values[branch] = value;
            auto found = Search(Restrict(f, {{branch, value}}), values, preferTrue);
            if (found) return found;
        }
        return std::nullopt;
    }
    return values;
}
} // namespace

std::optional<Assignment> FindModel(const CNF& formula, bool preferTrue) {
    if (externalModel && formula.size()>48) return externalModel(formula, {});
    auto model = Search(Normalize(formula), {}, preferTrue);
    // 被已满足的子句消去而未赋值的变量可任取，补全后再投影到故障变量。
    if (model) for (Var v : Support(formula)) model->emplace(v, preferTrue);
    return model;
}
} // namespace mocd
