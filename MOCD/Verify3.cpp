#include "Verify3.h"
#include "Samples.h"
#include "Verify2.h"
#include "Algorithm3.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace mocd {
// 单元测试桩。二进制整分数便于精确覆盖等号。严禁当作本机计时或论文实验数据。
Algorithm2Options TeachingOptions() {
    Algorithm2Options opt;
    opt.mode = SplitMode::TwoStage;
    opt.timing = TimingProfile{"单元测试输入（人为设置，仅验证控制流）",
        {1,1,2,4,8,16,32,64,128,256,512}, 0.125, 0.0625, 0.125};
    return opt;
}

namespace {
Result Formula(const CNF& f) {
    Result r;
    r.fault = {{"a",1},{"b",2},{"c",3},{"d",4},{"e",5}};
    r.full = r.compressed = Normalize(f);
    return r;
}

// 五个故障指示变量加一个状态变量。直接计算全部 64 种赋值，按真子集关系筛选。
// 不调用 SAT 求解器、算法2的集合合并或极小化函数。
DiagnosisFamily TruthTable(const CNF& f) {
    DiagnosisFamily feasible, minimal;
    for (unsigned m = 0; m < 64; ++m) {
        auto value = [m](int lit) {
            const bool bit = (m & (1u << (std::abs(lit)-1))) != 0;
            return bit == (lit > 0);
        };
        bool ok = true;
        for (const auto& c : f) if (!std::any_of(c.begin(), c.end(), value)) { ok = false; break; }
        if (!ok) continue;
        Diagnosis d;
        for (int i = 1; i <= 5; ++i) if (value(i)) d.insert(i);
        feasible.insert(d);
    }
    for (const auto& a : feasible) {
        const bool smaller = std::any_of(feasible.begin(), feasible.end(), [&](const auto& b) {
            return b.size() < a.size() && std::includes(a.begin(), a.end(), b.begin(), b.end());
        });
        if (!smaller) minimal.insert(a);
    }
    return minimal;
}
} // namespace

std::string CheckSelectionLogic(const Result& input, const Algorithm2Result& reference, Var connector) {
    const auto opt = TeachingOptions();
    const auto r = Algorithm2(input, opt);
    Require(r.decisions.size() == 1 && r.decisions[0].chosen == Variables{connector} &&
            r.decisions[0].exitLine == 11 && r.branches.size() == 2 &&
            r.diagnoses == reference.diagnoses, "例8或例9两阶段演示未通过");
    return "控制流演示。下表是人为设置的单元测试输入，不能用来报告用时或加速比。\n"
           "本机计时路径见 Algorithm3.txt。算法3没有预先指定连接变量。\n" +
           DescribeTiming(*opt.timing) + "\n" + r.trace + "[PASS] 自动选择及分支解集均通过核验。\n";
}

// 工程自检用例，独立于论文算例和论文实验。每条通道需放松共享 s 或局部 a_i。
// 使用真实的算法1、算法2和本机计时路径，不强行要求机器相关的分割决定。
Sample InputShared() {
    Program program;
    program.inputs = {"zero"};
    Observation obs{{{"zero", false}}, {}, {}};
    for (int i = 1; i <= 12; ++i) {
        const auto j = std::to_string(i), x = "x"+j, z = "z"+j, a = "a"+j;
        program.gates.push_back({x, Op::Copy, {"zero"}, "s", "工程自检：共用复制组件 s"});
        program.gates.push_back({z, Op::Copy, {x}, a, "工程自检：复制组件 "+a});
        obs.expected[z] = true;
    }
    return {program, {obs}, {}};
}

void RunSharedTest() {
    const auto sample = InputShared();
    std::set<Name> leaves;
    for (int i = 1; i <= 12; ++i) leaves.insert("a" + std::to_string(i));
    const auto input = Algorithm1(sample.program, sample.observations);
    Require(input.compressed.size() == 12 && input.fault.size() == 13, "共享组件测试编码错误");
    Algorithm2Options opt;
    opt.mode = SplitMode::TwoStage;
    opt.smax = 5;
    const auto run = CheckPipeline(input, opt, {{"s"},leaves});
    const auto& selection = run.answer.decisions.at(0);
    Require(selection.chosen.empty() || selection.chosen == Variables{input.fault.at("s")},
            "星形结构唯一可选的连接变量是 s");
    ExportPipeline("Shared12", input, run, "工程功能自检，12 条共享通道，不属于论文实验。\n" +
                   Trace(input, sample.observations));
}

void RunAlgorithm3Checks() {
    const CNF star{{1,2},{1,3},{1,4},{1,5}};
    const CNF chain{{1,2},{-2,3},{-3,4},{-4,5}};
    const auto regular = TeachingOptions();
    std::size_t count = 0;
    auto expect = [&](const CNF& f, const Algorithm2Options& opt, int line) {
        const auto r = Algorithm2(Formula(f), opt);
        Require(r.decisions.size() == 1 && r.decisions.front().exitLine == line,
                "算法3应在第 " + std::to_string(line) + " 行返回\n" + r.trace);
        Require(r.diagnoses == TruthTable(f), "算法3与真值表的极小诊断不同");
        ++count;
        return r.decisions.front();
    };
    auto opt = regular;
    opt.timing->referenceMs[5] = 4;
    Require(expect(star, opt, 1).visited == 0, "Tdir 等于 4 ms 必须跳过搜索");
    opt = regular;
    opt.timing->startPerItem = 2;
    expect(star, opt, 1);
    expect({{1,2,3},{1,2,4}}, regular, 4);
    auto s = expect(star, regular, 11);
    Require(s.chosen == Variables{1} && s.mandatory == s.chosen && s.verified == 1 &&
            s.targetLoads.size() == 4 && s.blockSizes.size() == 4 && s.trace.find("复用第05行") != std::string::npos,
            "例8应只核验 U，并复用提前估计");
    opt = regular;
    opt.tau = s.gain;
    Require(expect(star, opt, 6).visited == 0, "第06行收益等于阈值必须提前退出");
    opt.tau = 0;
    const auto triple = expect({{1,2},{1,3},{1,4}}, opt, 11);
    Require(triple.targetLoads == std::vector<std::size_t>{2,2,2}, "应使用三个等负载的目标块");
    // W={1} 后，负载为 4 和 2，上限 3.75。提前预测通过也不能直接接受。
    Require(expect({{1,2,3,4},{1,5}}, regular, 8).verified == 1, "第07行应拒绝不均衡划分");
    opt = regular;
    opt.searchBudget = 0;
    expect(star, opt, 8);
    opt = regular;
    opt.maxVerified = 0;
    expect(chain, opt, 8);
    opt = regular;
    opt.smax = 0;
    expect(chain, opt, 8);
    const auto x = expect(chain, regular, 11);
    Require(x.mandatory.empty() && x.chosen == Variables{3} && x.rho == 13.5/16,
            "例9应在第10行重估，排除已发生的启动成本");
    opt = regular;
    opt.tau = x.gain;
    expect(chain, opt, 12);

    // 负文字禁止提前估计。状态变量 6 连接前两条子句，绝不能进入 W。
    const auto neg = expect({{-1,2},{1,3},{1,4},{1,5}}, regular, 11);
    Require(neg.trace.find("[算法3 10]") != std::string::npos, "负文字不能复用提前估计");
    const auto grouped = expect({{1,6},{2,-6},{1,3},{1,4},{1,5}}, regular, 11);
    Require(grouped.mandatory == Variables{1} && grouped.chosen == Variables{1}, "按状态变量分组错误");
    // 失去全部故障变量的组，可能仍有纯状态块，或只剩一条仅含 W 的子句。
    Require(expect({{1,6},{1,2},{1,3},{1,4},{1,5}}, regular, 11).blockSizes.size()==5,
            "漏掉仅含状态变量的实际块");
    Require(expect({{1},{1,2},{1,3},{1,4},{1,5}}, regular, 11).blockSizes.size()==4,
            "仅含 W 的子句必须计负载，不能计作实际块");

    // U={1} 的 6+2 超负载。若选 {1,2}，分支数由 2 变为 4，必须重估。
    const CNF larger{{1,2,3},{1,2,4},{1,5}};
    opt = regular;
    opt.smax = 2;
    const auto retry = expect(larger, opt, 12);
    Require(retry.mandatory == Variables{1} && retry.candidate == Variables{1,2} &&
            retry.rho == 15.5/16 && retry.verified == 2, "W 改变后没有正确重估");
    opt.tau = 0;
    Require(expect(larger, opt, 11).chosen.size() == 2, "双连接变量分割");
    opt.maxVerified = 1;
    Require(expect(larger, opt, 8).verified == 1, "完整核验预算");
    opt = regular;
    opt.timing->referenceMs.resize(5);
    const auto outside = expect(star, opt, 12);
    Require(outside.rho == 0.9375 && outside.trace.find("[算法3 10]") != std::string::npos,
            "超出参考规模时应延迟至第10行");
    opt = regular;
    opt.timing->referenceMs[4] = std::numeric_limits<double>::quiet_NaN();
    bool failed = false;
    try { (void)Algorithm2(Formula(star), opt); } catch (const std::invalid_argument&) { failed = true; }
    Require(failed, "无效标定值必须报错");

    std::size_t split = 0;
    for (unsigned mask = 0; mask < 256; ++mask) {
        CNF f = mask % 2 ? star : chain;
        if (mask % 4 < 2) { f[0].push_back(6); f[2].push_back(-6); }
        for (unsigned j = 0; j < 8; ++j) if (mask & (1u<<j)) f[j/2][j%2] *= -1;
        const auto r = Algorithm2(Formula(f), regular);
        Require(r.diagnoses == TruthTable(f), "变号子句的真值表核验失败");
        if (!r.decisions.front().chosen.empty()) ++split;
    }
    Require(split && split < 256, "应同时覆盖分割和回退");
    std::cout << "[PASS] 算法3 " << count << " 项路径核验及无效标定检查，"
              << "256 组变号公式逐一对照 64 行真值表，分割 " << split
              << " 组，直接求解 " << 256-split << " 组。\n";
}
} // namespace mocd
