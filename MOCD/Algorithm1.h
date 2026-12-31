#pragma once
#include "Cache.h"
#include "Program.h"

namespace mocd {
struct Options {
    std::size_t budget = 10000;         // B，每次区域消元的归结配对数上限
    std::size_t maxVariables = 18;      // 单次式（3）检查的变量数上限
    bool reuse = true;
    bool mergeLocalFanout = false;     // 例2可合并同一个区域内的多处读取
    bool compress = true;
};
enum class Action { Computed, Reused, BudgetFallback, VerificationFallback };
struct Step {
    Name region;
    std::vector<Sources> predecessors;
    Match match;
    Action action = Action::Computed;
    std::size_t pairs = 0;
    CNF installed;                     // 本次真正并入全局公式的子句
    Assignment counterexample;         // 反例使用全局变量编号
};
struct Round {
    std::vector<Step> steps;
    std::size_t added = 0, total = 0;
};
struct Result {
    CNF full, compressed;
    std::map<Name, Var> fault;
    std::map<Name, std::string> meta;
    std::map<Var, std::string> names;
    std::vector<std::map<Name, Var>> states;
    std::vector<Round> rounds;
};
Result Algorithm1(const Program& p, const std::vector<Observation>& observations,
                  Options options = {});
} // namespace mocd
