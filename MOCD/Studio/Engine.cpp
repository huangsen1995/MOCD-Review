#include "Engine.h"
#include "Samples.h"
#include "Components.h"
#include "Verify2.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace studio {
using namespace mocd;

std::string Quote(const std::string& text) {
    std::string s = "\"";
    constexpr auto hex = "0123456789abcdef";
    for (unsigned char ch : text) {
        if (ch == '"' || ch == '\\') { s += '\\'; s += static_cast<char>(ch); }
        else if (ch < 32 || ch == '<') { s += "\\u00"; s += hex[ch/16]; s += hex[ch%16]; }
        else s += static_cast<char>(ch);
    }
    return s + '"';
}

namespace {
template<class Range, class Fn>
std::string Array(const Range& items, Fn render) {
    std::string result = "[";
    for (const auto& item : items) {
        if (result.size() > 1) result += ',';
        result += render(item);
    }
    return result + ']';
}

template<class Range> std::string Numbers(const Range& values) {
    return Array(values, [](auto v) { return std::to_string(v); });
}

Sample Load(const std::string& id) {
    if (id == "2") return Input2();
    if (id == "4") return Input4();
    if (id == "7") return Input7();
    if (id == "8") return Input8();
    if (id == "9") return {};
    if (id == "fig3") return InputFigure3();
    if (id == "shared") return InputShared();
    throw std::invalid_argument("没有找到该算例");
}

std::string Rounds(const Result& input, const Sample& sample) {
    std::size_t index = 0;
    return Array(input.rounds, [&](const Round& row) {
        const auto& obs = sample.observations.at(index++);
        std::ostringstream text;
        for (const auto& [key, val] : obs.input) text << key << '=' << val << "  ";
        if (!obs.expected.empty()) text << " → ";
        for (const auto& [key, val] : obs.expected) text << key << '=' << val << "  ";
        return "{\"values\":" + Quote(text.str()) + ",\"added\":" + std::to_string(row.added) +
            ",\"total\":" + std::to_string(row.total) + ",\"steps\":" +
            Array(row.steps, [&](const Step& step) {
                const auto action = step.action == Action::Reused ? "复用" :
                    step.action == Action::Computed ? "新建" :
                    step.action == Action::BudgetFallback ? "预算回退" : "等价检查回退";
                return "{\"region\":" + Quote(step.region) + ",\"action\":" + Quote(action) +
                    ",\"sources\":" + Numbers(step.match.sources) +
                    ",\"pred\":" + Array(step.predecessors, [](const Sources& s){return Numbers(s);}) +
                    ",\"rejected\":" + std::to_string(step.match.rejected) +
                    ",\"clause\":" + Quote(FormatCNF(step.installed, input.names)) + "}";
            }) + "}";
    });
}
} // namespace

// 只有固定的运行协议，没有命令行拼接。每次都从 C++ 算例构造器取得新输入。
Reply Run(const std::string& request) {
    std::istringstream in(request);
    std::string cmd, id, mode, variable, extra;
    int useTable, reuse;
    Algorithm2Options opt;
    std::size_t budget;
    if (!(in >> cmd >> id >> mode >> opt.smax >> opt.epsilon >> opt.tau >> useTable
             >> reuse >> budget >> variable) || (in >> extra) || cmd != "run" ||
        opt.smax > 5 || !std::isfinite(opt.epsilon) || opt.epsilon < 0 || opt.epsilon > 1 ||
        !std::isfinite(opt.tau) || opt.tau < 0 || opt.tau >= 1 || budget > 100000 ||
        (useTable != 0 && useTable != 1) || (reuse != 0 && reuse != 1))
        throw std::invalid_argument("请检查输入范围。τ 需小于 1，ε 可取 0 到 1，smax 可取 0 到 5。");
    if (mode == "stage") opt.mode = SplitMode::TwoStage;
    else if (mode == "cost") opt.mode = SplitMode::Adaptive;
    else if (mode == "fixed") opt.mode = SplitMode::Specified;
    else if (mode == "natural" || mode == "compress") opt.mode = SplitMode::NaturalOnly;
    else throw std::invalid_argument("请选择运行方式");
    if (mode == "compress" && id == "9") throw std::invalid_argument("例9直接给出 CNF，请选择带观测的算例");
    if (mode == "stage" && useTable) opt.timing = TeachingOptions().timing;
    auto sample = Load(id);
    sample.options.budget = budget;
    sample.options.reuse = reuse != 0;
    // 算法1。例9沿用论文的四条子句，其余算例均从程序与观测开始。
    const auto r = id == "9" ? Input9() : Algorithm1(sample.program, sample.observations, sample.options);
    if (mode == "fixed") {
        if (!r.fault.count(variable) || opt.smax == 0)
            throw std::invalid_argument("指定模式要求一个当前算例的故障变量，且 smax 至少为 1。");
        opt.specified.insert(r.fault.at(variable));
    }
    const auto components = ConnectedComponents(r.compressed);
    const auto trace1 = id == "9" ? "例9输入为抽象 CNF，x1 至 x5 均作为可选故障指示量。\n" :
                                   Trace(r, sample.observations);
    const auto raw = FormatCNF(r.full, r.names), compact = FormatCNF(r.compressed, r.names);
    std::ostringstream report, json;
    json << std::setprecision(17);
    report << std::setprecision(12);
    report << "MOCD  " << id << "  " << mode << "\nsmax=" << opt.smax << "  ε=" << opt.epsilon
           << "  τ=" << opt.tau << "  B=" << budget << "  reuse=" << reuse
           << "\n\n原公式\n" << raw << "\n\n" << trace1 << "\n当前公式\n" << compact << "\n\n";
    json << "{\"id\":" << Quote(id) << ",\"mode\":" << Quote(mode)
         << ",\"table\":" << (mode == "stage" && useTable) << ",\"tau\":" << opt.tau
         << ",\"eps\":" << opt.epsilon << ",\"smax\":" << opt.smax
         << ",\"rawCount\":" << r.full.size() << ",\"count\":" << r.compressed.size()
         << ",\"raw\":" << Quote(raw) << ",\"cnf\":" << Quote(compact)
         << ",\"obs\":" << Rounds(r, sample) << ",\"log1\":" << Quote(trace1)
         << ",\"groups\":" << components.size()
         << ",\"metadata\":" << Array(r.fault, [&](const auto& kv) {
                return "[" + Quote(kv.first) + "," + Quote(r.meta.at(kv.first)) + "]";
            });
    if (mode == "compress") return {json.str() + "}", report.str()};

    // 算法2第04行根据 mode 调用算法3。记录结构化快照，界面不解析日志来猜测结果。
    const auto solution = Algorithm2(r, opt);
    Certify(r, solution);   // 用原始公式核验可行性、极小性、完备性
    auto names = [&](const Variables& values) {
        return Array(values, [&](Var v) { return Quote(r.names.at(v)); });
    };
    auto family = [&](const DiagnosisFamily& ds) {
        return Array(ds, [&](const Diagnosis& d) { return Quote(d.empty() ? "∅" : ShowDiagnosis(d, solution.faults)); });
    };
    if (mode == "stage") report << DescribeTiming(opt.timing ? *opt.timing : LocalTiming()) << '\n';
    report << solution.trace << "\n原式核验通过。所有输出均可行、极小，阻塞后无剩余解。\n";
    json << ",\"decisions\":" << Array(solution.decisions, [&](const SplitDecision& d) {
        std::ostringstream item;
        item << std::setprecision(17) << "{\"w\":" << names(d.chosen) << ",\"candidate\":" << names(d.candidate)
             << ",\"u\":" << names(d.mandatory) << ",\"sizes\":" << Numbers(d.blockSizes)
             << ",\"loads\":" << Numbers(d.targetLoads) << ",\"verified\":" << d.verified
             << ",\"line\":" << d.exitLine << ",\"reason\":" << Quote(d.reason)
             << ",\"direct\":" << d.direct << ",\"split\":" << d.split << ",\"gain\":" << d.gain
             << ",\"dir\":" << d.dirMs << ",\"start\":" << d.startMs << ",\"simp\":" << d.simpMs
             << ",\"enumerate\":" << d.enumMs << ",\"merge\":" << d.mergeMs;
        if (d.rho) item << ",\"rho\":" << *d.rho;
        item << '}';
        return item.str();
    });
    json << ",\"branches\":" << Array(solution.branches, [&](const BranchSummary& b) {
        std::string label;
        for (const auto& [v, bit] : b.theta)
            label += (label.empty() ? "" : ", ") + r.names.at(v) + "=" + (bit ? "1" : "0");
        const auto f = Restrict(components.at(b.component - 1), b.theta);
        return "{\"component\":" + std::to_string(b.component) + ",\"label\":" +
            Quote(label.empty() ? "空赋值" : label) + ",\"blocks\":" + std::to_string(b.blocks) +
            ",\"reduced\":" + Quote(FormatCNF(f, r.names)) + ",\"candidates\":" + family(b.candidates) + "}";
    });
    json << ",\"result\":" << family(solution.diagnoses) << ",\"trace\":" << Quote(solution.trace);
    if (id == "9") {
        // 独立的式（11）对照，不能将成本值当成算法3的毫秒估计。
        auto baseline = opt;
        baseline.mode = SplitMode::Adaptive;
        const auto b = SelectConnectors(r.compressed, baseline);
        json << ",\"baseline\":{\"direct\":" << b.direct << ",\"split\":" << b.split
             << ",\"gain\":" << std::setprecision(15) << b.gain << ",\"candidate\":" << names(b.candidate) << '}';
        report << "例9基准对照　" << b.reason << "　C(n)=" << b.direct;
        if (b.split > 0) report << " C(Π)=" << b.split << " G=" << b.gain;
        report << '\n';
    }
    json << '}';
    return {json.str(), report.str()};
}
} // namespace studio
