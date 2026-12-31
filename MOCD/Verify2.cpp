#include "Verify2.h"
#include "Equivalence.h"
#include "MinDiag.h"
#include <cmath>
#include <iostream>
#include <sstream>

namespace mocd {

// 用原始完整公式和算法1的独立 SAT 判定器核对第6.2节的三个要求。
void Certify(const Result& input, const Algorithm2Result& out) {
    CNF remainder = input.full;
    for (const auto& d : out.diagnoses) {
        Assignment exact, otherHealthy;
        for (const auto& [v, name] : out.faults) {
            exact[v] = d.count(v) != 0;
            if (!exact[v]) otherHealthy[v] = false;
        }
        Require(Satisfiable(input.full, exact), "输出诊断在原始公式中不可行");
        // 保留 D 中的自由选择，并要求至少一项取 0，检验全部可行真子集。
        CNF strict = input.full;
        strict.push_back(Block(d));
        Require(!Satisfiable(strict, otherHealthy), "输出诊断存在可行真子集");
        remainder.push_back(Block(d));
    }
    Require(!Satisfiable(remainder), "按式（8）阻塞全部输出后仍有遗漏");
}


CheckedRun CheckPipeline(const Result& input, const Algorithm2Options& options,
                         const NamedFamily& expected) {
    CheckedRun run;
    // 唯一的正式求解入口。验证器不会把预期解或穷举结果传给算法2。
    run.answer = Algorithm2(input, options);
    const auto& out = run.answer;
    Certify(input, out);
    NamedFamily found;
    std::ostringstream mapping, report, rows;
    report << out.trace << "诊断与源语句\n";
    mapping << "diagnosis\tcomponents\tcomponent\tfault_id\tsource\n";
    std::size_t number = 0;
    for (const auto& d : out.diagnoses) {
        const auto text = ShowDiagnosis(d, out.faults);
        std::set<Name> named;
        ++number;
        report << "  D" << number << " = " << text << '\n';
        if (d.empty()) {
            report << "    空诊断，全部组件可保持健康\n";
            mapping << number << "\t{}\t\t\t\n";
        }
        for (Var v : d) {
            const auto& name = out.faults.at(v);
            named.insert(name);
            report << "    " << name << "  " << input.meta.at(name) << '\n';
            mapping << number << '\t' << text << '\t' << name << '\t' << v << '\t'
                    << input.meta.at(name) << '\n';
        }
        found.insert(named);
    }
    Require(found == expected, "算法2输出与论文预期集合不同");
    // 下列穷举仅供小实例交叉验证，算法2本身不编码为 64 位掩码。
    Require(input.fault.size() <= 16, "小实例核验限制为16个组件");
    const Mask total = Mask{1} << input.fault.size();
    std::set<Mask> feasible;
    rows << "mask";
    for (const auto& [v, name] : out.faults) rows << '\t' << name;
    rows << "\tfull\tcompressed\tminimal\n";
    for (Mask m = 0; m < total; ++m) {
        const auto fixed = FaultAssignment(input, m);
        const bool full = Satisfiable(input.full, fixed);
        const bool compressed = Satisfiable(input.compressed, fixed);
        Require(full == compressed, "压缩前后故障假设可行性不一致");
        if (full) feasible.insert(m);
        rows << m;
        for (const auto& kv : fixed) rows << '\t' << kv.second;
        rows << '\t' << full << '\t' << compressed << '\t'
             << out.diagnoses.count(FixedFaults(fixed, out.faults)) << '\n';
    }
    Require(found == Minimal(input, feasible), "与独立穷举得到的极小集不一致");

    // 额外对照。保持同一变量映射，分别直接求解原式、压缩式，并自动选择划分。
    Algorithm2Options natural;
    auto raw = input;
    raw.compressed = input.full;
    Require(Algorithm2(raw, natural).diagnoses == out.diagnoses, "完整公式的诊断不同");
    Require(Algorithm2(input, natural).diagnoses == out.diagnoses, "自然分解结果不同");
    Algorithm2Options adaptive;
    adaptive.mode = SplitMode::Adaptive;
    adaptive.smax = options.smax;
    const auto automatic = Algorithm2(input, adaptive);
    Require(automatic.diagnoses == out.diagnoses, "自适应划分结果不同");
    report << "独立核验通过。完整与压缩公式 " << total << "/" << total
           << " 组赋值一致，可行 " << feasible.size() << " 组。\n"
           << "通过可行性、真子集、全体阻塞完备性检查。原式、自然分解、自适应和穷举结果一致。\n";
    // 单独运行算法3，保留例8、图3指定 W 的原始轨迹，二者的诊断集合必须相同。
    Algorithm2Options stages;
    stages.mode = SplitMode::TwoStage;
    stages.smax = 5;
    const bool primary = options.mode == SplitMode::TwoStage;
    const auto alternate = primary ? Algorithm2Result{} : Algorithm2(input, stages);
    const auto& selected = primary ? out : alternate;
    Require(selected.diagnoses == out.diagnoses, "两阶段选择改变了极小诊断集合");
    const auto& timing = primary && options.timing ? *options.timing : LocalTiming();
    run.selectionReport = DescribeTiming(timing) + "\n" + selected.trace +
        "[PASS] 算法3与直接枚举、原始公式和穷举核验的诊断集合一致。\n";
    run.mapping = mapping.str();
    run.report = report.str();
    run.rows = rows.str();
    return run;
}

void RunAlgorithm2Checks() {
    // 算法2边界测试。若任一判断失败，Debug 和 Release 均返回非零退出码。
    Result r;
    r.fault = {{"a",1},{"b",2},{"unused",3}};
    const DiagnosisFamily emptyOnly{Diagnosis{}};
    Require(Algorithm2(r).diagnoses == emptyOnly, "真公式应只有一个空诊断");
    r.compressed = {{}};
    Require(Algorithm2(r).diagnoses.empty(), "空子句应无解");
    r.compressed = {{1},{-1}};
    Require(Algorithm2(r).diagnoses.empty(), "矛盾单元子句应无解");
    r.compressed = {{1,4},{2,-4}};
    Algorithm2Options fixed;
    fixed.mode = SplitMode::Specified;
    fixed.specified = {4};
    const DiagnosisFamily two{{1},{2}};
    const auto byState = Algorithm2(r, fixed);
    Require(byState.diagnoses == two && byState.branches.size() == 2 &&
            Algorithm2(r).diagnoses == two, "状态变量连接或未出现的故障变量处理错误");
    // 同时固定故障变量和普通状态变量，必须走完四个分支，结果与未分割相同。
    auto pair = fixed;
    pair.smax = 2;
    pair.specified = {1,4};
    const auto twoVars = Algorithm2(r, pair);
    Require(twoVars.branches.size() == 4 && twoVars.diagnoses == two, "双连接变量的赋值枚举");
    r.compressed = {{-4},{1,4}};
    const auto conflict = Algorithm2(r, fixed);
    Require(conflict.branches.at(0).conflict && conflict.diagnoses == DiagnosisFamily{{1}},
            "应跳过一个含空子句的分支");
    r.compressed = {{1,-2},{-1,2}};
    Require(Algorithm2(r).diagnoses == emptyOnly, "缩减时必须支持同时删除多个故障");
    DiagnosisFamily kept{{1,2,3}};
    InsertMinimal(kept, {1,2});
    InsertMinimal(kept, {1,2,3});
    Require(kept == DiagnosisFamily{{1,2}}, "严格超集筛选应与顺序无关");

    // 例9，按式（9）至（11）校验分割条件。该对照只检查成本公式，不标定时间。
    Algorithm2Options opt;
    opt.mode = SplitMode::Adaptive;
    const CNF chain{{1,2},{-2,3},{-3,4},{-4,5}};
    const auto split = SelectConnectors(chain, opt);
    Require(split.chosen == Variables{3} && split.direct == 33 && split.split == 29 &&
            std::abs(split.gain - 4.0/33.0) < 1e-12, "例9的候选与成本");
    Result chainInput;
    chainInput.compressed = chain;
    chainInput.fault = {{"a",1},{"b",2},{"c",3},{"d",4},{"e",5}};
    const auto autoChain = Algorithm2(chainInput, opt);
    Require(autoChain.branches.size() == 2 &&
            autoChain.diagnoses == Algorithm2(chainInput).diagnoses, "自动分割与直接枚举结果");
    opt.tau = split.gain;
    Require(SelectConnectors(chain, opt).chosen.empty(), "收益等于阈值时应回退");
    opt.searchBudget = 0;
    Require(SelectConnectors(chain, opt).chosen.empty(), "搜索超限时应直接求解");
    std::cout << "[PASS] 算法2边界检查与例9成本核验。直接成本 " << split.direct
              << "，分割成本 " << split.split << "，收益 " << 100 * split.gain << "%\n";
}
} // namespace mocd
