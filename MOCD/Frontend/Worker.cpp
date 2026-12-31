#include "Source.h"
#include "Verify2.h"
#include "Components.h"
#include "SharedProjection.h"
#include <sstream>
#include <iostream>
#include <chrono>
#include <algorithm>
#include <iomanip>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#pragma warning(push,0)
#include <z3++.h>
#pragma warning(pop)

namespace source {
namespace {
using Clock=std::chrono::steady_clock;
long long Ms(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
}
// Z3 只回答给定 CNF 的 SAT 查询。缩减、阻塞与集合合并仍由原算法2完成。
std::optional<Assignment> Query(const CNF& f,const Assignment& fixed) {
    static thread_local z3::context ctx;
    z3::solver sat=z3::tactic(ctx,"sat").mk_solver();
    std::map<int,z3::expr> variables;
    auto atom=[&](int id) {
        auto pos=variables.find(id);
        if (pos==variables.end()) pos=variables.emplace(id,ctx.bool_const(("v"+std::to_string(id)).c_str())).first;
        return pos->second;
    };
    for (auto& clause:f) {
        z3::expr_vector args(ctx);
        for (auto lit:clause) {
            auto x=atom(std::abs(lit));
            args.push_back(lit>0 ? x : !x);
        }
        sat.add(z3::mk_or(args));
    }
    for (auto& kv:fixed) sat.add(kv.second ? atom(kv.first) : !atom(kv.first));
    auto answer=sat.check();
    if (answer==z3::unsat) return {};
    if (answer!=z3::sat) throw std::runtime_error("SAT 求解结果未知，未输出不完整诊断");
    auto model=sat.get_model();
    Assignment result;
    for (auto& kv:variables) result.emplace(kv.first,model.eval(kv.second,true).is_true());
    return result;
}
// 与 Verify2.cpp 的 Certify 检查相同的三项性质。独立的未压缩原式
// 仅装入一次；每个精确赋值和每个真子集检验均为临时假设，不跨请求复用。
void CertifyIncremental(const Result& input,const Algorithm2Result& answer) {
    z3::context ctx;
    z3::solver solver(ctx,"QF_FD");
    Var maxId=0;
    for (const auto& f:answer.faults) maxId=std::max(maxId,f.first);
    for (const auto& c:input.full) for (int v:c) maxId=std::max(maxId,std::abs(v));
    std::vector<z3::expr> pos,neg;
    pos.reserve(maxId+1);neg.reserve(maxId+1);
    for (int v=0;v<=maxId;++v) {
        pos.emplace_back(ctx.bool_const(("v"+std::to_string(v)).c_str()));
        neg.push_back(!pos.back());
    }
    for (const auto& c:input.full) {
        if (c.empty()) {solver.add(ctx.bool_val(false));continue;}
        z3::expr_vector clause(ctx);
        for (int lit:c) clause.push_back(lit>0?pos[lit]:neg[-lit]);
        solver.add(z3::mk_or(clause));
    }
    auto feasible=[&](const z3::expr_vector& assumptions) {
        auto status=solver.check(assumptions);
        if (status==z3::unknown) throw std::runtime_error("未压缩公式的复核未完成");
        return status==z3::sat;
    };
    z3::expr_vector allBlocks(ctx);
    for (const auto& d:answer.diagnoses) {
        z3::expr_vector exact(ctx), strict(ctx), cancel(ctx);
        for (Var v:d) Require(answer.faults.count(v)>0,"诊断含未知组件");
        for (const auto& kv:answer.faults) {
            const Var v=kv.first;
            if (d.count(v)) {exact.push_back(pos[v]);cancel.push_back(neg[v]);}
            else {exact.push_back(neg[v]);strict.push_back(neg[v]);}
        }
        Require(feasible(exact),"输出诊断在原始公式中不可行");
        auto block=d.empty()?ctx.bool_val(false):z3::mk_or(cancel);
        // QF_FD 的假设接口仅接受文字。使用独立开关控制每条阻塞约束。
        const auto enable=ctx.bool_const(("block_"+std::to_string(allBlocks.size())).c_str());
        solver.add(z3::implies(enable,block));
        strict.push_back(enable);
        Require(!feasible(strict),"输出诊断存在可行真子集");
        allBlocks.push_back(enable);
    }
    Require(!feasible(allBlocks),"按式（8）阻塞全部输出后仍有遗漏");
}
std::string Q(const Name& s) {
    std::ostringstream out;
    out<<'"';
    for (unsigned char c:s) {
        if (c=='"' || c=='\\') out<<'\\'<<c;
        else if (c<32 || c=='<') out<<"\\u00"<<std::hex<<std::setfill('0')<<std::setw(2)<<int(c);
        else out<<c;
    }
    out<<'"';
    return out.str();
}
std::string Line(std::istream& in) {
    Name s;
    if (!std::getline(in,s)) throw std::invalid_argument("诊断请求不完整");
    return s;
}
std::string Limited(Name s) {
    if (s.size()<=500000) return s;
    std::size_t pos=500000;
    while ((s[pos]&192)==128) --pos;
    return s.substr(0,pos)+"\n……仅展示前 500 KB 记录";
}
} // namespace

std::string Process(const std::string& request) {
    auto start=Clock::now();
    std::istringstream in(request);
    std::istringstream head(Line(in));
    Name mode,lang;
    int width=32, adaptive=1;
    Options opt;
    Algorithm2Options choose;
    if (!(head>>mode>>lang>>width>>choose.smax>>choose.epsilon>>choose.tau
              >>opt.compress>>opt.reuse>>choose.decompose>>adaptive) ||
        (lang!="c" && lang!="cpp") || (mode!="inspect" && mode!="run" && mode!="alg1" && mode!="alg2" && mode!="alg3" && mode!="mocd") || choose.smax>6)
        throw std::invalid_argument("无效的诊断配置");
    // 精简页固定论文演示参数。兼容完整工作台原有的可配置 run 请求。
    const bool simple = mode!="inspect" && mode!="run";
    if (simple) {
        opt.compress = opt.reuse = choose.decompose = true;
        adaptive = mode=="alg3" || mode=="mocd";
    }
    std::istringstream hard(Line(in));
    std::set<Name> trusted;
    Name id;
    while (hard>>id) if (id!="-") trusted.insert(id);
    auto count=std::stoi(Line(in));
    if (count<0 || count>64 || (mode!="inspect" && !count)) throw std::invalid_argument("请选择 1 至 64 组测试");
    std::vector<Name> rows;
    while (count-->0) rows.push_back(Line(in));
    Name code((std::istreambuf_iterator<char>(in)),{});
    auto m=Lower(Parse(code,lang=="cpp"),width,trusted);
    std::ostringstream out;
    out<<"{\"sourceJob\":true,\"fn\":"<<Q(m.function)<<",\"mode\":"<<Q(mode)<<",\"params\":[";
    bool comma=false;
    for (auto& p:m.params) {
        if (comma) out<<',';
        comma=true;
        out<<Q(p.name);
    }
    out<<"],\"locations\":[";
    comma=false;
    for (auto& loc:m.locations) {
        if (comma) out<<',';
        comma=true;
        out<<"{\"id\":"<<Q(loc.id)<<",\"kind\":"<<Q(loc.kind)<<",\"text\":"<<Q(loc.statement)
           <<",\"line\":"<<loc.line<<",\"begin\":"<<loc.begin<<",\"end\":"<<loc.end
           <<",\"trusted\":"<<loc.trusted<<"}";
    }
    out<<"],\"gates\":"<<m.program.gates.size();
    if (!simple) out<<",\"ssa\":"<<Q(Limited(m.ssa));
    if (mode=="inspect") return out.str()+"}";
    if (m.program.gates.size()*rows.size()>120000)
        throw std::invalid_argument("公式过大，请减少测试数量、缩短函数或调低位宽");
    out<<",\"actual\":[";
    std::vector<Observation> tests;
    for (auto& row:rows) {
        try {
            std::istringstream r(row);
            std::vector<std::int64_t> values;
            while (r>>std::ws && !r.eof()) {
                std::int64_t x;
                if (!(r>>x)) throw std::invalid_argument("请输入十进制整数");
                values.push_back(x);
            }
            auto obs=MakeTest(m,values);
            auto actual=Actual(m,obs);
            if (!tests.empty()) out<<',';
            out<<Q(actual);
            tests.push_back(std::move(obs));
        } catch (const std::exception& e) {
            throw std::invalid_argument("测试 "+std::to_string(tests.size()+1)+"，"+e.what());
        }
    }
    // 算法1 第01–16行。上限控制的是等价检查，超限的区域继续保留原约束。
    out<<']';
    opt.maxVariables=7;
    opt.budget=512;
    // 共享投影仅用于完整 MOCD 命令。单步演示和工作台保持原接口及区域记录。
    if (mode=="mocd") {
        externalModel=&Query;
        (void)LocalTiming();
        choose.mode=SplitMode::TwoStage;
    }
    auto begin1=Clock::now();
    Algorithm2Result answer;
    Result input;
    SharedStats stats;
    const bool compact=mode=="mocd" && TrySharedProjection(m.program,tests,choose,input,answer,stats);
    if (!compact) input=Algorithm1(m.program,tests,opt);
    const double elapsed=std::chrono::duration<double>(Clock::now()-begin1).count();
    const double seconds1=compact ? stats.prepareNs*1e-9 : elapsed;
    if (mode=="mocd") out<<",\"engine\":\""<<(compact?"shared_projection":"regional")<<"\"";
    if (compact) {
        out<<",\"sharedChecks\":"<<stats.queries<<",\"conflictCount\":"<<stats.conflicts
           <<",\"iterations\":"<<stats.passes<<",\"conflictClauses\":[";
        for (std::size_t j=0;j<input.compressed.size();++j) {
            if (j) out<<',';
            out<<'[';
            for (std::size_t k=0;k<input.compressed[j].size();++k) {
                if (k) out<<',';
                out<<input.compressed[j][k];
            }
            out<<']';
        }
        out<<']';
        // 求解已经完成。专为独立复核从源模型再次建立未压缩原式。
        Options proof=opt;
        proof.compress=proof.reuse=false;
        auto audit=Algorithm1(m.program,tests,proof);
        if (input.fault!=audit.fault || input.meta!=audit.meta)
            throw std::runtime_error("共享模型与原始组件映射不一致");
        input.full=std::move(audit.full);
    }
    auto ms1=Ms(begin1);
    std::size_t reused=0,fallback=0;
    std::ostringstream trace;
    trace<<"算法1  第01–16行  "<<(opt.compress ? "多观测压缩" : "保留原始公式")<<"\n";
    for (std::size_t i=0;i<input.rounds.size();++i) {
        auto& round=input.rounds[i];
        std::size_t hit=0,raw=0;
        for (auto& step:round.steps) {
            hit+=step.action==Action::Reused;
            raw+=step.action==Action::VerificationFallback || step.action==Action::BudgetFallback;
        }
        reused+=hit; fallback+=raw;
        trace<<"  测试 "<<i+1<<"   区域 "<<round.steps.size()<<"   [07–09] 复用 "<<hit
             <<"   [10–13] 回退 "<<raw<<"   [14] 子句累计 "<<round.total<<"\n";
    }
    out<<",\"full\":"<<input.full.size()<<",\"compressed\":"<<input.compressed.size()
       <<",\"reused\":"<<reused<<",\"fallback\":"<<fallback;
    if (simple) out<<std::setprecision(12)<<",\"seconds1\":"<<seconds1;
    // 算法1单独运行到第16行结束。不进入分解、计时标定或诊断枚举。
    if (mode=="alg1") return out.str()+"}";
    // 算法2 第03–04行，自然分解后按分量调用算法3第01–12行判定是否分割。
    choose.mode=adaptive ? SplitMode::TwoStage : SplitMode::NaturalOnly;
    externalModel=&Query;
    if (adaptive) (void)LocalTiming();
    const bool planOnly = mode=="alg3";
    const auto begin2=Clock::now();
    if (planOnly) {
        // 算法3单独运行。与算法2第03行相同的分量、相同的故障映射。
        // 只测量各分量的连接变量选择，不枚举分支，也不把空的候选列表当成无解。
        for (const auto& [name,v]:input.fault) answer.faults.emplace(v,name);
        if (!HasEmptyClause(input.compressed)) {
            for (const auto& component:ConnectedComponents(input.compressed))
                answer.decisions.push_back(answer.TimedSelection(component,choose));
        }
    } else if (!compact) {
        // alg2 用自然分解独立枚举。mocd 由算法2第04行按分量调用算法3。
        answer=Algorithm2(input,choose);
    }
    const double inclusive2=compact ? elapsed-seconds1 : std::chrono::duration<double>(Clock::now()-begin2).count();
    auto ms2=Ms(begin2);
    const auto split=std::count_if(answer.decisions.begin(),answer.decisions.end(),
        [](const auto& d){return !d.chosen.empty();});
    out<<",\"parts\":"<<answer.decisions.size()<<",\"split\":"<<split;
    if (simple) {
        // 每个框都是互斥的实测秒数。读文件、前端、计时标定、结果核验均在计时区间外。
        if (!planOnly) out<<",\"seconds2\":"<<std::max(0.0,inclusive2-answer.selectionSeconds);
        if (adaptive) out<<",\"seconds3\":"<<answer.selectionSeconds;
        if (mode=="mocd") out<<",\"secondsMOCD\":"<<(seconds1+inclusive2);
        if (adaptive) {
            out<<",\"plans\":[";
            bool first=true;
            for (const auto& d:answer.decisions) {
                if (!first) out<<',';
                first=false;
                out<<"{\"exit\":"<<d.exitLine<<",\"reason\":"<<Q(d.reason)
                   <<",\"mandatory\":"<<d.mandatory.size()<<",\"chosen\":[";
                bool more=false;
                for (const auto v:d.chosen) {
                    if (more) out<<',';
                    more=true;
                    out<<Q(answer.faults.at(v));
                }
                out<<"]}";
            }
            out<<']';
        }
    }
    if (planOnly) return out.str()+"}";
    // 算法2 第06–17行得到候选后，用未压缩公式验证可行性、子集极小性和完备性。
    auto begin3=Clock::now();
    if (compact) CertifyIncremental(input,answer);
    else Certify(input,answer);
    auto ms3=Ms(begin3);
    trace<<"\n"<<answer.trace<<"\n原始公式复核通过（可行性、极小性、完备性）\n";
    out<<",\"results\":[";
    comma=false;
    for (auto& d:answer.diagnoses) {
        if (comma) out<<',';
        comma=true;
        out<<'[';
        bool more=false;
        for (auto v:d) {
            if (more) out<<',';
            more=true;
            out<<Q(answer.faults.at(v));
        }
        out<<']';
    }
    out<<"],\"branches\":"<<answer.branches.size();
    if (simple) return out.str()+"}";
    out<<",\"ms1\":"<<ms1
        <<",\"ms2\":"<<ms2<<",\"ms3\":"<<ms3<<",\"elapsed\":"<<Ms(start)
        <<",\"trace\":"<<Q(Limited(trace.str()))<<",\"formula\":"<<Q(Limited(FormatCNF(input.compressed,input.names)))<<"}";
    return out.str();
}
int Worker() {
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    try {
        Name request((std::istreambuf_iterator<char>(std::cin)),{});
        std::cout<<Process(request);
    } catch(const std::exception& e) {
        std::cout<<"{\"sourceJob\":true,\"error\":"<<Q(e.what())<<"}";
    }
    return 0;
}
} // namespace source
