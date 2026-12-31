#pragma once
#include <optional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mocd {
using Var = int;
using Literal = int;                  // 正整数表示变量，负整数表示否定，0 仅用于 DIMACS 行尾
using Clause = std::vector<Literal>;
using CNF = std::vector<Clause>;       // 空 CNF 为真，含空子句的 CNF 为假
using Assignment = std::map<Var, bool>;
using Variables = std::set<Var>;
// 源码分析进程可为大公式选用 Z3，原论文示例继续使用内置 SAT 求解器。
inline thread_local std::optional<Assignment> (*externalModel)(const CNF&, const Assignment&) = nullptr;

CNF Normalize(CNF f);
CNF Restrict(const CNF& f, const Assignment& fixed);
Variables Support(const CNF& f);
void Append(CNF& target, const CNF& source);
CNF Instantiate(const CNF& local, const std::map<Var, Var>& ids);
std::string FormatCNF(const CNF& f, const std::map<Var, std::string>& names);
} // namespace mocd
