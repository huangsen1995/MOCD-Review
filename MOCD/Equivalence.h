#pragma once
#include "CNF.h"

namespace mocd {
enum class Verdict { Equal, Different, Unknown };
struct Check {
    Verdict verdict;
    Assignment counterexample;
};
bool Satisfiable(const CNF& f, const Assignment& fixed = {});
Check CheckEquivalence(const CNF& original, const CNF& candidate,
                       const Variables& retained, std::size_t maxVariables);
} // namespace mocd
