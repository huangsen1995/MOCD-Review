#pragma once
#include "Algorithm1.h"
#include <cstdint>
#include <string>

namespace mocd {
using Mask = std::uint64_t;
void Require(bool ok, const std::string& message);
std::string Trace(const Result& result, const std::vector<Observation>& obs);
std::size_t CountAction(const Result& result, Action action);
Assignment FaultAssignment(const Result& result, Mask bits);
std::set<std::set<Name>> Minimal(const Result& result, const std::set<Mask>& feasible);
std::string FormatSet(const std::set<Name>& items);
void ExportResults(const std::string& example, const Result& result,
                   const std::string& report, const std::string& cases);
} // namespace mocd
