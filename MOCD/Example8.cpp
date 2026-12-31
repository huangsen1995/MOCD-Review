#include "Example8.h"
#include "Verify2.h"
#include "Samples.h"
#include "Verify3.h"
namespace mocd {
Sample Input8() {
    // 例6的两个 emit 调用：共用源组件 s，不同调用的返回值 z1、z2 独立。
    Program p;
    for (const std::string j : {"1","2"}) {
        const auto u="u"+j, x="x"+j, y="y"+j, t="r"+j;
        p.inputs.push_back(u);
        p.gates.push_back({x, Op::Copy, {u}, "a"+j, "bool "+x+" = "+u+";"});
        p.gates.push_back({y, Op::Not, {u}, "b"+j, "bool "+y+" = !"+u+";"});
        p.gates.push_back({t, Op::And, {x,y}, "", "bool "+t+" = "+x+" && "+y+";"});
        p.gates.push_back({"z"+j, Op::Copy, {t}, "s", "emit: bool z = r;"});
    }
    std::vector<Observation> obs;
    for (bool u : {false,true})
        obs.push_back({{{"u1",u},{"u2",u}},{{"z1",true},{"z2",true}},{}});
    return {p, obs, {}};
}

void RunExample8() {
    const auto& [p, obs, defaults] = Input8();
    const auto r = Algorithm1(p, obs);
    const auto& f = r.fault;
    const Var s = f.at("s");
    Require(f.size() == 5 && r.compressed == Normalize({{f.at("a1"),s},{f.at("b1"),s},
            {f.at("a2"),s},{f.at("b2"),s}}), "例8应生成例6的四个子句并共享同一个 s");

    // 算法2 第04行。按表6指定连接变量，以便直接观察两个赋值分支。
    Algorithm2Options opt;
    opt.mode = SplitMode::Specified;
    opt.smax = 1;
    opt.specified = {s};
    auto run = CheckPipeline(r, opt, {{"s"},{"a1","b1","a2","b2"}});
    const auto& rows = run.answer.branches;
    Require(rows.size() == 2 && rows[0].theta.at(s) && rows[0].blocks == 0 &&
            rows[0].candidates == DiagnosisFamily{{s}}, "例8真分支须保留固定故障 s");
    Require(!rows[1].theta.at(s) && rows[1].blocks == 4 &&
            rows[1].candidates == DiagnosisFamily{{f.at("a1"),f.at("a2"),f.at("b1"),f.at("b2")}},
            "例8假分支须保留四个单元子句");
    run.logicReport = CheckSelectionLogic(r, run.answer, s);
    ExportPipeline("Example8", r, run, "例8  表6固定共享组件的两个分支\n" + Trace(r, obs));
}
} // namespace mocd
