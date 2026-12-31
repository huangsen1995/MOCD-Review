#include "Algorithm1.h"
#include "Elimination.h"
#include "Encoder.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace mocd {
namespace {
// BuildRegions 的局部编号依次为故障、输入和门输出。代入全部输入后，
// 只需平移门输出区间。此映射严格保序，规范子句和规范公式无须重新排序。
struct Instance {
    Var faults, offset;
    Var id(Var v) const { return v<=faults ? v : v+offset; }
    void append(CNF& to, const CNF& from) const {
        for (const auto& c : from) {
            auto& d=to.emplace_back(c);
            for (auto& lit : d) lit = lit>0 ? id(lit) : -id(-lit);
        }
    }
};

// 同一观测的门编号集中。大批子句按首文字分桶，仅在桶内做字典序比较。
// 空子句单列在最前；稀疏或过大的编号退回通用排序。
void SortTail(CNF& f,std::size_t prefix) {
    const auto n=f.size()-prefix;
    auto mid=f.begin()+prefix;
    if (n<192) { std::sort(mid,f.end()); return; }
    int lo=0, hi=0;
    for (auto i=mid; i!=f.end(); ++i) if (!i->empty()) {
        lo=std::min(lo,i->front());
        hi=std::max(hi,i->front());
    }
    const auto width=static_cast<std::size_t>(static_cast<long long>(hi)-lo+2);
    if (width>3*n || width>2000000) {std::sort(mid,f.end());return;}
    std::vector<std::size_t> start(width);
    auto key=[lo](const Clause& c){return c.empty()?0:c.front()-lo+1;};
    for (auto i=mid; i!=f.end(); ++i) ++start[key(*i)];
    for (std::size_t i=1;i<width;++i) start[i]+=start[i-1];
    CNF tmp(n);
    for (auto i=mid; i!=f.end(); ++i) tmp[--start[key(*i)]]=std::move(*i);
    start.push_back(n);
    for (std::size_t i=0;i<width;++i)
        if (start[i+1]-start[i]>1) std::sort(tmp.begin()+start[i],tmp.begin()+start[i+1]);
    if (!prefix) f.swap(tmp);
    else std::move(tmp.begin(),tmp.end(),mid);
}

// 前缀和新增区间分别是规范子句的集合，仅排序新到的后缀。
void MergeClauses(CNF& f, std::size_t prefix) {
    if (prefix == f.size()) return;
    SortTail(f,prefix);
    if (prefix) std::inplace_merge(f.begin(),f.begin()+prefix,f.end());
    f.erase(std::unique(f.begin(),f.end()),f.end());
}

CNF RestrictBoundary(const CNF& raw, const Assignment& boundary) {
    CNF reduced;
    reduced.reserve(raw.size());
    // 只能代入入边，即使当前区域内部硬门的值已知也不能提前删除。
    for (const auto& c : raw) {
        auto& d = reduced.emplace_back();
        d.reserve(c.size());
        for (int lit : c) {
            const auto it=boundary.find(std::abs(lit));
            if (it==boundary.end()) d.push_back(lit);
            else if (it->second==(lit>0)) { reduced.pop_back(); break; }
        }
    }
    MergeClauses(reduced,0);
    return reduced;
}
} // namespace

Result Algorithm1(const Program& p, const std::vector<Observation>& observations, Options opt) {
    // 01–02 所有模板和缓存均属于本次调用。
    const auto layout = BuildRegions(p, opt.mergeLocalFanout);
    Result out;
    out.fault=layout.fault;
    out.meta=layout.meta;
    const Var faults=static_cast<Var>(layout.fault.size());
    for (const auto& kv : out.fault) out.names[kv.second]="b_"+kv.first;
    const auto count=layout.regions.size();
    std::vector<RegionCache> cache(count);
    std::vector<CNF> templates;
    templates.reserve(count);
    Variables retained;
    for (Var v=1; v<=faults+static_cast<Var>(layout.wire.size()); ++v)
        retained.emplace_hint(retained.end(),v);
    std::size_t templateSize=0;
    for (const auto& r : layout.regions) {
        templates.push_back(EncodeRegion(p,layout,r));
        templateSize+=templates.back().size();
        for (auto v : r.internal) retained.erase(v);
    }
    out.rounds.reserve(observations.size());
    out.states.reserve(observations.size());
    out.full.reserve(templateSize*observations.size());
    out.compressed.reserve(templateSize*observations.size());
    // 03 每次执行私有的门输出仍按门顺序编号，故障编号跨观测共享。
    for (const auto& obs : observations) {
        const auto number=out.rounds.size()+1;
        const auto ctx=PrepareFacts(p,layout,obs);
        const auto before=out.compressed.size();
        const Var first=faults+1+static_cast<Var>((number-1)*p.gates.size());
        const Instance inst{faults, first-ctx.lastInput-1};
        Round round;
        if (opt.compress) round.steps.reserve(count);
        auto& states=out.states.emplace_back();
        const auto suffix="@"+std::to_string(number);
        for (std::size_t i=0; i<p.gates.size(); ++i) {
            const auto v=first+static_cast<Var>(i);
            const auto& name=p.gates[i].out;
            states.emplace(name,v);
            out.names.emplace_hint(out.names.end(),v,name+suffix);
        }
        // 04 外部子句可以未经排序，须先规范化。
        if (!ctx.external.empty()) {
            auto outside=Normalize(ctx.external);
            inst.append(out.full,outside);
            inst.append(out.compressed,outside);
        }
        std::vector<Sources> sources(count);

        // 05 出口拓扑序。full 保留全部原始门和内部断言供独立复核。
        for (std::size_t k=0; k<count; ++k) {
            const auto& r=layout.regions[k];
            auto raw=LocalOriginal(layout,r,templates[k],ctx);
            inst.append(out.full,raw);
            if (!opt.compress) { inst.append(out.compressed,raw); continue; }
            Assignment boundary;
            for (Var v : r.inbound) if (ctx.hard[v]>=0)
                boundary.emplace_hint(boundary.end(),v,ctx.hard[v]!=0);
            CNF reduced;
            if (!boundary.empty()) reduced=RestrictBoundary(raw,boundary);
            const CNF& local=boundary.empty() ? raw : reduced;
            auto& step=round.steps.emplace_back();
            step.region=r.name;
            step.predecessors.reserve(r.predecessors.size());
            for (auto pred : r.predecessors) step.predecessors.push_back(sources[pred]);
            // 06–07 保持混合来源联合检查及反例映射，历史为空时无需查表。
            if (opt.reuse && number>1) step.match=cache[k].Find(raw,boundary,local,retained,
                                                                step.predecessors,opt.maxVariables);
            for (const auto& kv : step.match.witness)
                step.counterexample.emplace(inst.id(kv.first),kv.second);
            sources[k]=step.match.sources;
            const CNF* q=&raw;
            Projection projected;
            bool verified=false;
            if (!step.match.sources.empty()) {
                // 08–09 复用已通过验证的关系，直接引用本步记录。
                q=&step.match.relation;
                step.action=Action::Reused;
                verified=true;
            } else {
                // 10–13 预算、变量上限及未知回退规则不变。
                projected=ElimCanonical(local,r.internal,opt.budget);
                step.pairs=projected.pairs;
                if (!projected.complete) step.action=Action::BudgetFallback;
                else if (CheckEquivalence(local,projected.formula,retained,opt.maxVariables)
                         .verdict==Verdict::Equal) {
                    q=&projected.formula;
                    verified=true;
                } else step.action=Action::VerificationFallback;
            }
            // 14–15 保留每步完整的安装记录，仅在还有后继观测时写缓存。
            step.installed.reserve(q->size());
            inst.append(step.installed,*q);
            Append(out.compressed,step.installed);
            if (verified && opt.reuse && number<observations.size())
                cache[k].Record(raw,boundary,*q,number);
        }
        MergeClauses(out.compressed,before);
        round.total=out.compressed.size();
        round.added=round.total-before;
        out.rounds.push_back(std::move(round));
    }
    MergeClauses(out.full,0);
    return out;
}
} // namespace mocd
