#pragma once
#include "Algorithm2.h"

namespace mocd {
void RunAlgorithm3Checks();
void RunSharedTest();
std::string CheckSelectionLogic(const Result& input, const Algorithm2Result& reference, Var connector);
} // namespace mocd
