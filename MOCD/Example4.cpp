#include "Example4.h"
#include "Verify2.h"
#include "Samples.h"
#include <sstream>

namespace mocd {
namespace {
Observation Inputs(bool left, bool right) {
    // 表2的 z 是正常执行结果，不是观测断言。保持 z 自由，才能检验故障时的行为。
    return {{{"inL",left},{"inR",right}}, {}, {}};
}
void CheckRelaxedInput(Program p, const std::vector<Observation>& obs) {
    // 论文例4末尾的反例。若 p 可诊断，放松它后不允许再代入 p=0。
    p.gates[0].component = "a";
    const auto r = Algorithm1(p, obs);
    const auto& third = r.states.at(2);
    const Assignment fixed{{r.fault.at("a"),true}, {r.fault.at("m"),false},
                           {third.at("p"),true}, {third.at("q"),true}, {third.at("z"),false}};
    Require(Satisfiable(r.full, fixed) && Satisfiable(r.compressed, fixed),
            "可诊断前驱被错误固定成正常值");
    auto impossible = fixed;
    impossible[third.at("z")] = true;
    Require(!Satisfiable(r.full, impossible) && !Satisfiable(r.compressed, impossible),
            "健康 XOR 未约束输出");
}
} // namespace

Sample Input4() {
    const Program p{
        {"inL", "inR"},
        {{"p", Op::Copy, {"inL"}, "", "bool p = inL;"},
         {"q", Op::Copy, {"inR"}, "", "bool q = inR;"},
         {"z", Op::Xor, {"p","q"}, "m", "bool z = p ^ q;"}},
        {"p","q"}, {"z"}};
    const std::vector<Observation> obs{Inputs(0,0), Inputs(1,1), Inputs(0,1)};
    return {p, obs, {}};
}

void RunExample4() {
    const auto& [p, obs, defaults] = Input4();
    const auto r = Algorithm1(p, obs);
    std::ostringstream log, cases;
    log << "例4  数据流汇合与新输入组合\n" << Trace(r, obs);
    Require(r.rounds.size() == 3 && r.fault.size() == 1, "例4观测或故障标识");
    const Var m = r.fault.at("m");
    const Var z1 = r.states.at(0).at("z"), z2 = r.states.at(1).at("z"), z3 = r.states.at(2).at("z");
    Require(z1 != z2 && z1 != z3 && z2 != z3, "输出必须逐次实例化");
    const auto& step = r.rounds.at(2).steps.at(2);
    Require(step.predecessors == std::vector<Sources>{{1},{2}} && step.match.mixed,
            "例4第三次观测的前驱来源");
    Require(step.match.rejected != 0 && step.action == Action::Computed &&
            step.installed == Normalize({{m,z3}}), "第三次观测沿用了错误的历史关系");
    Require(step.counterexample == Assignment{{m,false},{z3,false}}, "未找到历史关系的反例");
    Require(r.rounds.at(0).steps.at(2).installed == Normalize({{m,-z1}}) &&
            r.rounds.at(1).steps.at(2).installed == Normalize({{m,-z2}}), "前两次关系");
    log << "第三次汇合通过。共同来源为空，拒绝 (b_m OR !z@3)，生成 (b_m OR z@3)。\n";

    // 在同一故障标识下独立枚举三个输出。直接异或、原式与压缩式三方对照。
    std::size_t checked = 0, allowed[2]{};
    cases << "b_m\tz1\tz2\tz3\tdirect\tfull\tcompressed\n";
    for (int fault = 0; fault < 2; ++fault) for (int bits = 0; bits < 8; ++bits) {
        Assignment fixed{{m, fault != 0}};
        bool direct = true;
        cases << fault;
        for (std::size_t i = 0; i < obs.size(); ++i) {
            const bool z = ((bits >> (2-i)) & 1) != 0;
            fixed[r.states.at(i).at("z")] = z;
            const bool normal = obs[i].input.at("inL") != obs[i].input.at("inR");
            if (!fault && z != normal) direct = false;
            cases << '\t' << z;
        }
        const bool a = Satisfiable(r.full, fixed), b = Satisfiable(r.compressed, fixed);
        Require(a == direct && b == direct, "例4三次联合输出与直接异或不一致");
        cases << '\t' << direct << '\t' << a << '\t' << b << '\n';
        if (b) ++allowed[fault];
        ++checked;
    }
    Require(checked == 16 && allowed[0] == 1 && allowed[1] == 8, "例4联合可行赋值数量");
    log << "逐项一致 " << checked << "/16。m 健康时仅允许 (0,0,1)，故障时允许 "
        << allowed[1] << " 组输出。\n";
    CheckRelaxedInput(p, obs);
    log << "附加检查通过。放松 p 且 m 健康时，第三次 p=q=1、z=0 可行，z=1 不可行。\n"
        << "表2核验通过。\n";
    // z 是自由输出。三项正常执行可以同时满足，故唯一的极小诊断是空集。
    const auto run = CheckPipeline(r, {}, NamedFamily{std::set<Name>{}});
    Require(run.answer.diagnoses == DiagnosisFamily{Diagnosis{}}, "例4空诊断");
    ExportPipeline("Example4", r, run, log.str(), cases.str());
}
} // namespace mocd
