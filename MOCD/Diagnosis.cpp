#include "Diagnosis.h"
#include <algorithm>
#include <utility>

namespace mocd {
Diagnosis FixedFaults(const Assignment& values, const FaultIndex& faults) {
    Diagnosis result;
    for (const auto& [v, value] : values)
        if (value && faults.count(v)) result.insert(v);
    return result;
}

// 算法2 第12、16行，式（5）、（6）。空集合族吸收，含空诊断的集合族是单位元。
DiagnosisFamily Combine(const DiagnosisFamily& left, const DiagnosisFamily& right) {
    DiagnosisFamily out;
    for (const auto& a : left) for (const auto& b : right) {
        Diagnosis united = a;
        united.insert(b.begin(), b.end());
        out.insert(std::move(united));
    }
    return out;
}

// 算法2 第14行，式（7）。已有子集时跳过当前项，否则删除已有的严格超集。
// 调用前后 minimal 内任意两个不同的集合均互不包含。
bool InsertMinimal(DiagnosisFamily& minimal, const Diagnosis& candidate) {
    for (const auto& old : minimal)
        if (std::includes(candidate.begin(), candidate.end(), old.begin(), old.end())) return false;
    for (auto it = minimal.begin(); it != minimal.end();) {
        if (std::includes(it->begin(), it->end(), candidate.begin(), candidate.end()))
            it = minimal.erase(it);
        else ++it;
    }
    minimal.insert(candidate);
    return true;
}

// 式（8）。阻塞 D 及所有包含 D 的故障集，D 为空时生成空子句。
Clause Block(const Diagnosis& d) {
    Clause c;
    for (Var v : d) c.push_back(-v);
    return c;
}

std::string ShowDiagnosis(const Diagnosis& d, const FaultIndex& faults) {
    std::string s = "{";
    for (Var v : d) {
        if (s.size() > 1) s += ", ";
        s += faults.at(v);
    }
    return s + "}";
}
std::string ShowFamily(const DiagnosisFamily& family, const FaultIndex& faults) {
    if (family.empty()) return "∅";
    if (family.size() == 1 && family.begin()->empty()) return "{∅}";
    std::string s = "{";
    for (const auto& d : family) {
        if (s.size() > 1) s += ", ";
        s += ShowDiagnosis(d, faults);
    }
    return s + "}";
}
} // namespace mocd
