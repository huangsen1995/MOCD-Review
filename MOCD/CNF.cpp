#include "CNF.h"
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace mocd {
CNF Normalize(CNF f) {
    std::size_t keep = 0;
    for (auto& c : f) {
        for (int lit : c)
            if (lit == 0 || lit == (std::numeric_limits<int>::min)())
                throw std::invalid_argument("非法 CNF 文字");
        std::sort(c.begin(), c.end());
        c.erase(std::unique(c.begin(), c.end()), c.end());
        // 同时含 x 和 ¬x 的子句恒真。不要误删空子句。
        if (std::any_of(c.begin(), c.end(), [&](int lit) {
            return lit < 0 && std::binary_search(c.begin(), c.end(), -lit);
        })) continue;
        if (&c != &f[keep]) f[keep] = std::move(c);
        ++keep;
    }
    // 和 set<Clause> 具有相同的字典序与去重语义，复用输入向量及子句存储。
    f.resize(keep);
    std::sort(f.begin(), f.end());
    f.erase(std::unique(f.begin(), f.end()), f.end());
    return f;
}

CNF Restrict(const CNF& f, const Assignment& fixed) {
    CNF out;
    for (const auto& c : f) {
        bool satisfied = false;
        Clause rest;
        for (int lit : c) {
            const auto it = fixed.find(std::abs(lit));
            if (it == fixed.end()) rest.push_back(lit);
            else if (it->second == (lit > 0)) { satisfied = true; break; }
        }
        if (!satisfied) out.push_back(std::move(rest));
    }
    return Normalize(std::move(out));
}

Variables Support(const CNF& f) {
    Variables vars;
    for (const auto& c : f) for (int lit : c) vars.insert(std::abs(lit));
    return vars;
}

void Append(CNF& target, const CNF& source) {
    target.insert(target.end(), source.begin(), source.end());
}

CNF Instantiate(const CNF& local, const std::map<Var, Var>& ids) {
    CNF result = local;
    for (auto& c : result) for (auto& lit : c) {
        const int global = ids.at(std::abs(lit));
        lit = lit > 0 ? global : -global;
    }
    return Normalize(std::move(result));
}

std::string FormatCNF(const CNF& f, const std::map<Var, std::string>& names) {
    if (f.empty()) return "TRUE";
    std::ostringstream out;
    for (std::size_t i = 0; i < f.size(); ++i) {
        if (i) out << " AND ";
        out << '(';
        if (f[i].empty()) out << "FALSE";
        for (std::size_t j = 0; j < f[i].size(); ++j) {
            if (j) out << " OR ";
            const int lit = f[i][j];
            if (lit < 0) out << '!';
            out << names.at(std::abs(lit));
        }
        out << ')';
    }
    return out.str();
}
} // namespace mocd
