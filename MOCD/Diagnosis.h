#pragma once
#include "CNF.h"

namespace mocd {
// 元素为故障变量编号，不能把状态变量的取值当成诊断。
using Diagnosis = Variables;
using DiagnosisFamily = std::set<Diagnosis>;
using FaultIndex = std::map<Var, std::string>;

Diagnosis FixedFaults(const Assignment& values, const FaultIndex& faults);
DiagnosisFamily Combine(const DiagnosisFamily& left, const DiagnosisFamily& right);
bool InsertMinimal(DiagnosisFamily& minimal, const Diagnosis& candidate);
Clause Block(const Diagnosis& d);
std::string ShowDiagnosis(const Diagnosis& d, const FaultIndex& faults);
std::string ShowFamily(const DiagnosisFamily& family, const FaultIndex& faults);
} // namespace mocd
