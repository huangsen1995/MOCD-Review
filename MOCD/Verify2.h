#pragma once
#include "Algorithm2.h"
#include "Verify.h"

namespace mocd {
using NamedFamily = std::set<std::set<Name>>;
struct CheckedRun {
    Algorithm2Result answer;
    std::string report, rows, mapping, selectionReport, logicReport;
};
void Certify(const Result& input, const Algorithm2Result& out);
CheckedRun CheckPipeline(const Result& input, const Algorithm2Options& options,
                         const NamedFamily& expected);
void ExportPipeline(const std::string& id, const Result& input, const CheckedRun& run,
                    const std::string& log, const std::string& cases = {});
void RunAlgorithm2Checks();
} // namespace mocd
