#include "Verify2.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace mocd {
namespace {
std::string ShowSources(const Sources& s) {
    std::string v = "{";
    for (auto id : s) {
        if (v.size() > 1) v += ',';
        v += std::to_string(id);
    }
    return v + "}";
}

std::string Dimacs(const Result& r, const CNF& f) {
    std::ostringstream out;
    // 沿用全局编号，文件中允许编号空洞，两份公式可直接对照 Meta。
    Var maxId = static_cast<Var>(r.fault.size());
    for (auto v : Support(f)) if (v > maxId) maxId = v;
    for (const auto& kv : r.names) if (kv.first <= maxId)
        out << "c " << kv.first << ' ' << kv.second << '\n';
    out << "p cnf " << maxId << ' ' << f.size() << '\n';
    for (const auto& c : f) {
        for (int l : c) out << l << ' ';
        out << "0\n";
    }
    return out.str();
}
void Save(const std::filesystem::path& file, const std::string& data) {
    std::ofstream stream;
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream.open(file, std::ios::binary | std::ios::trunc);
    stream << data;
    stream.close();
}
} // namespace

void Require(bool ok, const std::string& message) {
    // Release 下仍执行每一项验证，不依赖 assert 宏。
    if (!ok) throw std::runtime_error("验证失败，" + message);
}

std::string Trace(const Result& r, const std::vector<Observation>& obs) {
    std::ostringstream out;
    for (std::size_t i = 0; i < r.rounds.size(); ++i) {
        const auto& row = r.rounds[i];
        out << "o" << (i+1);
        for (const auto& kv : obs.at(i).input) out << "  " << kv.first << '=' << kv.second;
        out << "  新增 " << row.added << "  累计 " << row.total << '\n';
        for (const auto& s : row.steps) {
            out << "  " << s.region << "  ";
            if (!s.predecessors.empty()) {
                out << "前驱来源 ";
                for (const auto& set : s.predecessors) out << ShowSources(set) << ' ';
            }
            if (s.match.mixed) {
                out << "式（4）成立，拒绝 " << s.match.rejected << " 项不等价关系，未知 "
                    << s.match.unknown << " 项  ";
                if (!s.counterexample.empty()) {
                    out << "首个反例 ";
                    for (const auto& kv : s.counterexample) out << r.names.at(kv.first) << '=' << kv.second << ' ';
                }
            }
            switch (s.action) {
            case Action::Computed: out << "新建"; break;
            case Action::Reused: out << "复用 o" << *s.match.sources.begin()
                                     << "  全部来源 " << ShowSources(s.match.sources); break;
            case Action::BudgetFallback: out << "超出消元预算，保留原式"; break;
            case Action::VerificationFallback: out << "等价性未确认，保留原式"; break;
            }
            out << "  归结配对 " << s.pairs << "  " << FormatCNF(s.installed, r.names) << '\n';
        }
    }
    out << "原式 " << r.full.size() << " 条，压缩后 " << r.compressed.size() << " 条\n"
        << FormatCNF(r.compressed, r.names) << "\n";
    return out.str();
}

std::size_t CountAction(const Result& r, Action action) {
    std::size_t n = 0;
    for (const auto& row : r.rounds) for (const auto& s : row.steps) if (s.action == action) ++n;
    return n;
}

Assignment FaultAssignment(const Result& r, Mask bits) {
    Require(r.fault.size() < 63, "小型验证器的故障变量过多");
    Assignment a;
    for (const auto& kv : r.fault) a[kv.second] = ((bits >> (kv.second-1)) & 1) != 0;
    return a;
}

// 只对小例子做穷举验证，检查任意真子集，不以最小基数代替子集极小性。
std::set<std::set<Name>> Minimal(const Result& r, const std::set<Mask>& feasible) {
    std::set<std::set<Name>> answer;
    for (Mask bits : feasible) {
        bool minimal = true;
        if (bits) for (Mask sub = (bits-1) & bits; ; sub = (sub-1) & bits) {
            if (feasible.count(sub)) { minimal = false; break; }
            if (!sub) break;
        }
        if (!minimal) continue;
        std::set<Name> diagnosis;
        for (const auto& kv : r.fault) if ((bits >> (kv.second-1)) & 1) diagnosis.insert(kv.first);
        answer.insert(std::move(diagnosis));
    }
    return answer;
}

std::string FormatSet(const std::set<Name>& items) {
    std::string out = "{";
    for (const auto& item : items) {
        if (out.size() > 1) out += ", ";
        out += item;
    }
    return out + "}";
}

void ExportResults(const std::string& example, const Result& r,
                   const std::string& report, const std::string& cases) {
    const auto dir = std::filesystem::path("output") / example;
    std::filesystem::create_directories(dir);
    std::ostringstream meta;
    meta << "故障变量编号\t组件\t源语句\n";
    for (const auto& kv : r.fault) meta << kv.second << '\t' << kv.first << '\t' << r.meta.at(kv.first) << '\n';
    meta << "\n全局编号\t名称（@后为观测号）\n";
    for (const auto& kv : r.names) meta << kv.first << '\t' << kv.second << '\n';
    Save(dir / "Full.cnf", Dimacs(r, r.full));
    Save(dir / "Compressed.cnf", Dimacs(r, r.compressed));
    Save(dir / "Meta.txt", meta.str());
    Save(dir / "Cases.tsv", cases);
    Save(dir / "Result.txt", report);
    std::cout << report << '\n';
}

void ExportPipeline(const std::string& id, const Result& input, const CheckedRun& run,
                    const std::string& log, const std::string& cases) {
    const auto dir = std::filesystem::path("output") / id;
    std::filesystem::create_directories(dir);
    Save(dir / "Algorithm2.txt", run.report);
    Save(dir / "Algorithm3.txt", run.selectionReport);
    if (!run.logicReport.empty()) Save(dir / "Algorithm3-logic.txt", run.logicReport);
    Save(dir / "Diagnoses.tsv", run.mapping);
    Save(dir / "FaultCases.tsv", run.rows);
    ExportResults(id, input, log + "\n" + run.report + "[PASS] " + id + "\n",
                  cases.empty() ? run.rows : cases);
}
} // namespace mocd
