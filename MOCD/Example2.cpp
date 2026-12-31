#include "Example2.h"
#include "Verify2.h"
#include "Samples.h"

namespace mocd {
Sample Input2() {
    // 例1原程序及表1两项观测。例2将每次调用连同 z=1 一起纳入区域。
    const Program p{{"u","v"}, {
        {"t", Op::Xor,  {"u","v"}, "", "bool t = u ^ v;"},
        {"s", Op::Not,  {"t"},     "", "bool s = !t;"},
        {"x", Op::Copy, {"t"},     "a", "bool x = t;"},
        {"y", Op::Copy, {"s"},     "b", "bool y = s;"},
        {"r", Op::And,  {"x","y"}, "", "bool r = x && y;"},
        {"z", Op::Copy, {"r"},     "c", "bool z = r;"}
    }, {}, {}};
    const std::vector<Observation> obs{
        {{{"u",false},{"v",false}}, {{"z",true}}, {}},
        {{{"u",true}, {"v",false}}, {{"z",true}}, {}}};
    Options compression;
    compression.mergeLocalFanout = true;
    return {p, obs, compression};
}

void RunExample2() {
    const auto& [p, obs, compression] = Input2();
    const auto r = Algorithm1(p, obs, compression);
    const auto& v = r.fault;
    Require(r.compressed == Normalize({{v.at("a"),v.at("c")},{v.at("b"),v.at("c")}}),
            "例2应得到两条缩减关系，实际为 " + FormatCNF(r.compressed, r.names));
    const auto run = CheckPipeline(r, {}, {{"c"},{"a","b"}});
    Require(run.answer.blockCalls == 1 && run.answer.branches.size() == 1,
            "例2应只在一个块内枚举");
    ExportPipeline("Example2", r, run, "例2  消去内部状态，按表7检验缩减和阻塞\n" + Trace(r, obs));
}
} // namespace mocd
