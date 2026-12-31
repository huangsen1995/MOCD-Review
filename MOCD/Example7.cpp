#include "Example7.h"
#include "Verify2.h"
#include "Samples.h"
#include <sstream>

namespace mocd {
namespace {
// 例7沿用例5。两条通道对应不同的源语句，不能合并它们的故障变量。
Program TwoChannels() {
    Program p;
    for (const std::string j : {"1", "2"}) {
        const auto u = "u"+j, x = "x"+j, y = "y"+j, z = "z"+j;
        p.inputs.push_back(u);
        p.gates.push_back({x, Op::Copy, {u}, "a"+j, "bool "+x+" = "+u+";"});
        p.gates.push_back({y, Op::Not,  {u}, "b"+j, "bool "+y+" = !"+u+";"});
        p.gates.push_back({z, Op::And,  {x,y}, "c"+j, "bool "+z+" = "+x+" && "+y+";"});
    }
    return p;
}
Observation Inputs(bool u1, bool u2) {
    // assert(z1 && z2) 等价于两个局部单位子句，断言与对应门一起投影。
    return {{{"u1", u1}, {"u2", u2}}, {{"z1", true}, {"z2", true}}, {}};
}

// 独立参照。枚举 x、y 的值，并直接检查 z=1 是否可实现，不使用 CNF 或归结。
bool CanProduceOne(bool u, bool a, bool b, bool c) {
    for (bool x : {false, true}) for (bool y : {false, true}) {
        if (!a && x != u) continue;
        if (!b && y != !u) continue;
        if (c || (x && y)) return true;
    }
    return false;
}
bool Reference(const std::vector<Observation>& obs, const Result& r, const Assignment& fixed) {
    for (const auto& o : obs) for (const std::string j : {"1","2"}) {
        if (!CanProduceOne(o.input.at("u"+j), fixed.at(r.fault.at("a"+j)),
                           fixed.at(r.fault.at("b"+j)), fixed.at(r.fault.at("c"+j)))) return false;
    }
    return true;
}
} // namespace

Sample Input7() {
    const auto p = TwoChannels();
    const std::vector<Observation> obs{Inputs(0,0), Inputs(1,1), Inputs(0,1), Inputs(1,0)};
    return {p, obs, {}};
}

void RunExample7() {
    const auto& [p, obs, defaults] = Input7();
    const auto r = Algorithm1(p, obs);
    std::ostringstream log, cases;
    log << "例7  两个独立通道，表5逐项核验\n" << Trace(r, obs);

    // 论文表5仅用作验收标准。算法实现没有读取这张表或下列四条目标子句。
    const std::vector<std::vector<Sources>> expected{{{},{}}, {{},{}}, {{1},{2}}, {{2},{1}}};
    const std::vector<std::size_t> added{2,2,0,0}, total{2,4,4,4};
    Require(r.rounds.size() == 4 && r.fault.size() == 6, "例7观测数或组件数");
    for (std::size_t i = 0; i < r.rounds.size(); ++i) {
        const auto& row = r.rounds[i];
        Require(row.added == added[i] && row.total == total[i], "表5子句增长");
        Require(row.steps.size() == 2, "例7应分为两个区域");
        for (std::size_t j = 0; j < 2; ++j)
            Require(row.steps[j].match.sources == expected[i][j], "表5编码来源");
    }
    const auto& f = r.fault;
    const CNF target{{f.at("a1"), f.at("c1")}, {f.at("b1"), f.at("c1")},
                     {f.at("a2"), f.at("c2")}, {f.at("b2"), f.at("c2")}};
    Require(r.compressed == Normalize(target), "例7缩减关系");
    Options noReuse;
    noReuse.reuse = false;
    const auto fresh = Algorithm1(p, obs, noReuse);
    Require(fresh.compressed == r.compressed && CountAction(fresh,Action::Computed) == 8 &&
            CountAction(r,Action::Computed) == 4 && CountAction(r,Action::Reused) == 4,
            "关闭缓存对照");
    log << "表5通过。开启缓存消元 " << CountAction(r,Action::Computed)
        << " 次，关闭缓存消元 " << CountAction(fresh,Action::Computed) << " 次，最终公式一致。\n";

    // 检查全部假设，避免仅比较诊断数量而掩盖误删、误加。
    std::set<Mask> full, compressed;
    cases << "mask\ta1\tb1\tc1\ta2\tb2\tc2\tdirect\tfull\tcompressed\n";
    const Mask count = Mask{1} << f.size();
    for (Mask bits = 0; bits < count; ++bits) {
        const auto fixed = FaultAssignment(r, bits);
        const bool a = Satisfiable(r.full, fixed), b = Satisfiable(r.compressed, fixed);
        const bool ref = Reference(obs, r, fixed);
        Require(a == ref && b == ref, "例7故障掩码 " + std::to_string(bits));
        if (a) full.insert(bits);
        if (b) compressed.insert(bits);
        cases << bits;
        for (const auto& kv : fixed) cases << '\t' << kv.second;
        cases << '\t' << ref << '\t' << a << '\t' << b << '\n';
    }
    const auto diagnoses = Minimal(r, compressed);
    const std::set<std::set<Name>> targetSets{
        {"c1","c2"}, {"a1","b1","c2"}, {"c1","a2","b2"}, {"a1","b1","a2","b2"}};
    Require(full == compressed && compressed.size() == 25 && Minimal(r, full) == diagnoses &&
            diagnoses == targetSets, "例7可行集合或子集极小诊断");
    log << "逐项一致 " << count << "/" << count << "，可行 " << full.size()
        << "，子集极小诊断 " << diagnoses.size() << " 个\n";
    for (const auto& d : diagnoses) log << "  " << FormatSet(d) << '\n';

    // 故意触发第 13 行的两种回退，逐项检查原始编码确实保留下来。
    Options tiny;
    tiny.budget = 0;
    const auto limited = Algorithm1(p, obs, tiny);
    Require(CountAction(limited, Action::BudgetFallback) == 8 && limited.compressed == r.full,
            "消元预算耗尽时没有保留原式");
    Options unknown;
    unknown.maxVariables = 0;
    const auto unchecked = Algorithm1(p, obs, unknown);
    Require(CountAction(unchecked, Action::VerificationFallback) == 8 && unchecked.compressed == r.full,
            "验证超限时没有保留原式");
    log << "附加检查通过。消元预算为零或验证超限时，8 个区域实例均保留原式。\n";
    // 算法1的输出原样交给算法2，按论文表4验证独立分量组合。
    const auto run = CheckPipeline(r, {}, targetSets);
    Require(run.answer.decisions.size() == 2 && run.answer.blockCalls == 2 &&
            run.answer.branches.size() == 2, "例7应产生两个独立分量");
    ExportPipeline("Example7", r, run, log.str(), cases.str());
}
} // namespace mocd
