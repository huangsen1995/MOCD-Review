#pragma once
#include "Algorithm2.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <unordered_map>

namespace mocd {
// 共享投影只用于弱故障的完整诊断。单步演示及不适用的输入继续使用标准流程。
struct SharedStats {
    std::size_t observations=0, queries=0, conflicts=0, passes=0, decisions=0, gates=0;
    long long prepareNs=0, totalNs=0;
};
namespace shared {
using Mask=std::uint32_t;
using Clock=std::chrono::steady_clock;
struct Retry {};
constexpr int pins(int op) { return op<=1 ? 2 : op==5 ? 4 : 3; }
// 端口 0 是输出。每端口两位，0 未定，1 假，2 真。
// 对每个门逐行枚举真值表，保存当前局部赋值的必然结论及可选的分支端口。
struct Rule { unsigned char forced=0, split=0, needed=0; };
inline const auto& Rules() {
    static const auto table=[] {
        std::array<std::array<Rule,256>,6> t{};
        for (int op=0;op<6;++op) for (int state=0;state<256;++state) {
            unsigned possible=0;
            int agree=0, reject=0;
            for (int row=0;row<(1<<pins(op));++row) {
                bool ok=true;
                unsigned code=0;
                for (int k=0;k<pins(op);++k) {
                    int bit=1+((row>>k)&1);
                    int val=(state>>(2*k))&3;
                    if (val && val!=bit) ok=false;
                    code|=bit<<(2*k);
                }
                if (!ok) continue;
                const bool z=row&1, a=row&2, b=row&4, c=row&8;
                bool expected=false;
                switch (static_cast<Op>(op)) {
                    case Op::Copy:expected=a;break;
                    case Op::Not:expected=!a;break;
                    case Op::And:expected=a&&b;break;
                    case Op::Or:expected=a||b;break;
                    case Op::Xor:expected=a!=b;break;
                    case Op::Mux:expected=a?b:c;break;
                }
                if (z==expected) {possible|=code;++agree;} else ++reject;
            }
            auto& r=t[op][state];
            if (!agree) {r.forced=255;continue;}
            for (int k=0;k<pins(op);++k) if (!((state>>(2*k))&3)) {
                int value=(possible>>(2*k))&3;
                if (value!=3) r.forced|=static_cast<unsigned char>(value<<(2*k));
                else if (k && reject && (state&3) && !r.split) r.split=static_cast<unsigned char>(k);
            }
        }
        // 对同一个门，逐个删除仍能推出相同结论的前提，避免把无关
        // 的控制信号并入冲突。真值表只与运算类型相关，不缓存任何样例。
        for (int op=0;op<6;++op) for (int state=0;state<256;++state) {
            auto& r=t[op][state];
            if (!r.forced) continue;
            int kept=state;
            for (int k=0;k<pins(op);++k) {
                const int without=kept&~(3<<(2*k));
                if (without==kept) continue;
                if ((t[op][without].forced&r.forced)==r.forced) kept=without;
                else r.needed|=static_cast<unsigned char>(1<<k);
            }
        }
        return t;
    }();
    return table;
}

struct GateRow {
    int id[4]{};
    Mask owner=0;
    int op=0;
};
struct Cell { Mask why=0; int state=0; };
struct Verdict { bool sat; Mask core; };

class SharedCircuit {
    const std::array<std::array<Rule,256>,6>& rules=Rules();
    std::vector<GateRow> gates;
    std::vector<Cell> cells;
    std::vector<int> trail;
    std::vector<std::vector<int>> tests;
    SharedStats& stats;
    Mask relaxed=0;
    long long remaining=1500000;
    void reset(std::size_t mark) {
        while (trail.size()>mark) { cells[trail.back()]={}; trail.pop_back(); }
    }
    // 返回冲突的充分原因。已经放松的门不参与传播，输入与观测无故障依赖。
    bool update(const GateRow& g, Mask& conflict, int& branch) {
        if (g.owner&relaxed) return true;
        const auto& w=g.id;
        const int code=cells[w[0]].state | cells[w[1]].state<<2
                      | cells[w[2]].state<<4 | cells[w[3]].state<<6;
        const auto r=rules[g.op][code];
        if (!r.forced) {
            if (r.split) branch=w[r.split];
            return true;
        }
        const Mask reason=g.owner | ((r.needed&1)?cells[w[0]].why:0) |
            ((r.needed&2)?cells[w[1]].why:0) | ((r.needed&4)?cells[w[2]].why:0) |
            ((r.needed&8)?cells[w[3]].why:0);
        if (r.forced==255) {conflict=reason;return false;}
        for (int k=0;k<4;++k) {
            const int value=(r.forced>>(2*k))&3;
            if (!value) continue;
            auto& dst=cells[w[k]];
            if (!dst.state) {
                trail.push_back(w[k]);
                dst={reason,value};
            } else if (dst.state!=value) {conflict=reason|dst.why;return false;}
        }
        return true;
    }
    Verdict search(unsigned depth) {
        if (depth>96) throw Retry{};
        bool forward=true;
        int branch=0;
        for (;;) {
            remaining-=static_cast<long long>(gates.size());
            if (remaining<0) throw Retry{};
            const auto mark=trail.size();
            Mask conflict=0;
            branch=0;
            if (forward) {
                for (const auto& g:gates) if (!update(g,conflict,branch)) return {false,conflict};
            } else {
                for (auto i=gates.rbegin();i!=gates.rend();++i)
                    if (!update(*i,conflict,branch)) return {false,conflict};
            }
            // 所有已指定输出都对剩余任意补全成立时，未定输出可按拓扑序求值。
            if (mark==trail.size()) {
                if (!branch) return {true,0};
                break;
            }
            forward=!forward;
        }
        ++stats.decisions;
        const auto mark=trail.size();
        Mask reason=0;
        for (int value : {1,2}) {
            trail.push_back(branch);
            cells[branch]={0,value};
            auto child=search(depth+1);
            if (child.sat) return child;
            reason|=child.core;
            reset(mark);
        }
        // 分支变量取两值均无解，两个条件冲突取并集即可消去分支假设。
        return {false,reason};
    }
public:
    SharedCircuit(const Program& p,const std::vector<Observation>& obs,Result& out,SharedStats& stats_)
        : stats(stats_) {
        if (p.gates.size()>4096 || p.inputs.size()>4096 || obs.empty() || obs.size()>64 ||
            !p.cuts.empty() || !p.exposed.empty()) throw Retry{};
        std::unordered_map<std::string_view,int> wire;
        wire.reserve(p.inputs.size()+p.gates.size());
        auto define=[&](const Name& text) {
            const int v=static_cast<int>(wire.size()+1);
            if (text.empty() || text[0]=='!' || !wire.emplace(text,v).second) throw Retry{};
            return v;
        };
        for (const auto& name:p.inputs) define(name);
        gates.reserve(p.gates.size());
        for (const auto& g:p.gates) {
            GateRow item;
            item.op=static_cast<int>(g.op);
            if (item.op<0 || item.op>5 || int(g.args.size())+1!=pins(item.op)) throw Retry{};
            for (std::size_t i=0;i<g.args.size();++i) {
                auto it=wire.find(g.args[i]);
                if (it==wire.end()) throw Retry{};
                item.id[i+1]=it->second;
            }
            item.id[0]=define(g.out);
            if (!g.component.empty()) {
                if (g.source.empty()) throw Retry{};
                auto it=out.fault.try_emplace(g.component,static_cast<int>(out.fault.size()+1));
                if (out.fault.size()>12) throw Retry{};
                if (it.second) out.meta.emplace(g.component,g.source);
                else if (out.meta.at(g.component)!=g.source) throw Retry{};
                item.owner=Mask{1}<<(it.first->second-1);
            }
            gates.push_back(item);
        }
        stats.gates=gates.size();
        for (const auto& pair:out.fault) out.names.emplace(pair.second,"b_"+pair.first);
        cells.resize(wire.size()+1);
        trail.reserve(wire.size());
        tests.reserve(obs.size());
        for (const auto& o:obs) {
            if (o.input.size()!=p.inputs.size() || !o.external.empty()) throw Retry{};
            auto& facts=tests.emplace_back();
            facts.reserve(o.input.size()+o.expected.size());
            for (auto values:{&o.input,&o.expected}) for (const auto& kv:*values) {
                const auto it=wire.find(kv.first);
                if (it==wire.end() || (std::size_t(it->second)<=p.inputs.size())!=(values==&o.input))
                    throw Retry{};
                facts.push_back(kv.second ? it->second : -it->second);
            }
        }
        stats.observations=tests.size();
    }
    Verdict check(std::size_t i,Mask d) {
        ++stats.queries;
        relaxed=d;
        reset(0);
        for (int fact:tests[i]) {
            const int v=std::abs(fact);
            cells[v]={0,1+(fact>0)};
            trail.push_back(v);
        }
        const auto result=search(0);
        if (result.core&d) throw Retry{};
        return result;
    }
};
} // namespace shared


// 惰性投影。冲突是一条必要条件；所有极小模型通过原门网后，
// 弱故障的向上封闭性保证当前投影对全部故障赋值精确。
inline bool TrySharedProjection(const Program& p,const std::vector<Observation>& obs,
        const Algorithm2Options& opt,Result& projection,Algorithm2Result& answer,SharedStats& stats) {
    using namespace shared;
    using Mask=shared::Mask;
    const auto start=Clock::now();
    try {
        Result data;
        SharedCircuit circuit(p,obs,data,stats);
        std::vector<std::size_t> active;
        std::vector<Mask> conflicts;
        std::vector<std::vector<Mask>> witnesses(obs.size());
        auto learn=[&](Mask core) {
            ++stats.conflicts;
            for (Mask c:conflicts) if ((c&core)==c) return;
            conflicts.erase(std::remove_if(conflicts.begin(),conflicts.end(),
                    [core](Mask c){return (core&c)==core;}),conflicts.end());
            conflicts.push_back(core);
        };
        for (std::size_t i=0;i<obs.size();++i) {
            const auto v=circuit.check(i,0);
            if (!v.sat) {active.push_back(i);learn(v.core);}
        }
        std::vector<char> confirmed(std::size_t{1}<<data.fault.size());
        if (active.empty()) confirmed[0]=1;
        stats.prepareNs=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        double selection=0;
        for (;;) {
            if (++stats.passes>32 || conflicts.size()>128) throw Retry{};
            data.compressed.clear();
            for (auto bits:conflicts) {
                auto& c=data.compressed.emplace_back();
                for (int v=1;bits;++v,bits>>=1) if (bits&1) c.push_back(v);
            }
            std::sort(data.compressed.begin(),data.compressed.end());
            auto round=Algorithm2(data,opt); // 同一算法2、算法3，无候选截断
            selection+=round.selectionSeconds;
            bool refine=false;
            for (const auto& d:round.diagnoses) {
                Mask mask=0;
                for (int v:d) mask|=Mask{1}<<(v-1);
                if (confirmed[mask]) continue;
                // 本轮已学习的冲突也约束尚未处理的候选。
                if (std::any_of(conflicts.begin(),conflicts.end(),
                        [mask](Mask c){return !(mask&c);})) continue;
                bool feasible=true;
                for (auto i:active) {
                    const auto& known=witnesses[i];
                    if (std::any_of(known.begin(),known.end(),
                            [mask](Mask w){return (mask&w)==w;})) continue;
                    const auto v=circuit.check(i,mask);
                    if (!v.sat) {
                        learn(v.core);
                        feasible=false;
                        refine=true;
                        break;
                    }
                    witnesses[i].push_back(mask);
                }
                if (feasible) confirmed[mask]=1;
            }
            if (!refine) {
                round.selectionSeconds=selection;
                projection=std::move(data);
                answer=std::move(round);
                stats.totalNs=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
                return true;
            }
        }
    } catch (const Retry&) {
        // 未知不等同于无解。丢弃临时投影，由调用者从原始观测走完整流程。
        return false;
    }
}
} // namespace mocd
