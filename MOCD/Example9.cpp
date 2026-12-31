#include "Example9.h"
#include "Samples.h"
#include "Verify3.h"
#include "Verify2.h"
#include <cmath>
#include <sstream>

namespace mocd {
Result Input9() {
    // 例9给出的是抽象 CNF，没有源程序。直接输入这四条子句，保留所有负号。
    // 为测试仅选故障变量的算法3，演示时将 x1...x5 全部登记为可选故障指示量。
    Result input;
    input.full = input.compressed = Normalize({{1,2},{-2,3},{-3,4},{-4,5}});
    for (int i = 1; i <= 5; ++i) {
        const auto name = "x" + std::to_string(i);
        input.fault[name] = i;
        input.names[i] = "b_" + name;
        input.meta[name] = "例9抽象变量 " + name + "，演示时作为故障指示量";
    }
    return input;
}
void RunExample9() {
    const auto input = Input9();
    // 基准策略只计算式（9）～（11）的无量纲成本。
    Algorithm2Options baseline;
    baseline.mode = SplitMode::Adaptive;
    const auto cost = SelectConnectors(input.compressed, baseline);
    Require(cost.chosen == Variables{3} && cost.direct == 33 && cost.split == 29 &&
            std::abs(cost.gain - 4.0/33) < 1e-12, "例9基准策略与论文不符");
    std::ostringstream intro;
    intro << "例9  四个子句的分割判定。演示中将 x1 至 x5 作为故障指示量。\n"
          << FormatCNF(input.compressed, input.names) << '\n'
          << "式（9）～（11）选 x3，直接成本 " << cost.direct << "，分割成本 " << cost.split
          << "，预测收益 " << cost.gain*100 << "%。相对成本不带时间单位。\n"
          << "以下使用本机计时估计。单元测试输入和分支演示另见 Algorithm3-logic.txt。\n";

    // 主路径严格走算法2第04行的两阶段判定，不预先指定 x3。
    Algorithm2Options opt;
    opt.mode = SplitMode::TwoStage;
    opt.smax = 1;
    auto run = CheckPipeline(input, opt, {{"x1"}, {"x2","x3","x4","x5"}});
    run.logicReport = CheckSelectionLogic(input, run.answer, 3);
    ExportPipeline("Example9", input, run, intro.str());
}
} // namespace mocd
