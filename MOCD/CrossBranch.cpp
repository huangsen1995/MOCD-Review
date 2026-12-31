#include "CrossBranch.h"
#include "Verify2.h"
#include "Samples.h"

namespace mocd {
Sample InputFigure3() {
    // 图3直接给出约束。为使测试经过算法1，构造与图中每条子句等价的两级复制。
    // 输入固定为 0、输出要求 1，至少放松一级。重复调用 a_j 和 s 时共享源标识。
    // 以下源语句仅代表本测试构造，不能当作论文给出的实际程序。
    Program p;
    p.inputs = {"zero"};
    Observation obs{{{"zero",false}}, {}, {}};
    for (const std::string j : {"1","2"}) {
        for (const bool shared : {true, false}) {
            const auto tag = (shared ? "L" : "R") + j;
            const auto x = "x"+tag, z = "z"+tag;
            const auto name = shared ? std::string("s") : "b"+j;
            p.gates.push_back({x,Op::Copy,{"zero"},name,"图3构造 "+name+"(0) 复制输入"});
            p.gates.push_back({z,Op::Copy,{x},"a"+j,"图3构造 a"+j+"(x) 复制前级输出"});
            obs.expected[z] = true;
        }
    }
    return {p, {obs}, {}};
}

void RunFigure3() {
    const auto input = InputFigure3();
    const auto& p = input.program;
    const auto& obs = input.observations.front();
    const auto r = Algorithm1(p, {obs});
    const auto& f = r.fault;
    const Var s=f.at("s"), a1=f.at("a1"), a2=f.at("a2"), b1=f.at("b1"), b2=f.at("b2");
    // 以下四条子句仅用于验收，不传给算法2。
    Require(r.compressed == Normalize({{s,a1},{a1,b1},{s,a2},{a2,b2}}), "图3约束未正确生成");

    Algorithm2Options opt;
    opt.mode = SplitMode::Specified;
    opt.specified = {s};
    const auto run = CheckPipeline(r, opt, {{"a1","a2"},{"s","a1","b2"},
                                            {"s","b1","a2"},{"s","b1","b2"}});
    const auto& rows = run.answer.branches;
    Require(rows.size() == 2 && rows[0].theta.at(s) && rows[0].candidates.size() == 4 &&
            rows[0].candidates.count({s,a1,a2}) && !rows[1].theta.at(s) &&
            rows[1].candidates == DiagnosisFamily{{a1,a2}}, "图3的五个分支候选");
    Require(!run.answer.diagnoses.count({s,a1,a2}) && run.answer.diagnoses.size() == 4,
            "图3第14行没有删除严格超集");
    ExportPipeline("Figure3", r, run, "图3  用等价的两级复制程序生成论文四条约束\n" + Trace(r, {obs}));
}
} // namespace mocd
