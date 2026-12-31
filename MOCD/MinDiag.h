#pragma once
#include "Diagnosis.h"
#include <iosfwd>

namespace mocd {
DiagnosisFamily MinDiag(const CNF& original, const FaultIndex& faults, std::ostream& log);
} // namespace mocd
