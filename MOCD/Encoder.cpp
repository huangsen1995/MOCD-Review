#include "Encoder.h"
#include <stdexcept>
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace mocd {
namespace {
bool Evaluate(Op op, const std::array<bool,3>& a) {
    switch (op) {
    case Op::Copy: return a[0];
    case Op::Not: return !a[0];
    case Op::And: return a[0] && a[1];
    case Op::Or: return a[0] || a[1];
    case Op::Xor: return a[0] != a[1];
    case Op::Mux: return a[0] ? a[1] : a[2];
    }
    throw std::invalid_argument("未知布尔运算");
}
} // namespace

Facts PrepareFacts(const Program& p, const Layout& l, const Observation& obs) {
    Facts ctx;
    if (p.inputs.size() != obs.input.size()) throw std::invalid_argument("观测输入数量有误");
    ctx.lastInput = static_cast<Var>(l.fault.size() + p.inputs.size());
    ctx.hard.assign(1 + ctx.lastInput + p.gates.size(), -1);
    ctx.targets.assign(ctx.hard.size(), -1);
    Var v = static_cast<Var>(l.fault.size());
    for (const auto& a : p.inputs) {
        const auto it = obs.input.find(a);
        if (it == obs.input.end()) throw std::invalid_argument("观测缺少输入 " + a);
        ctx.hard[++v] = it->second;
    }
    // 只沿无故障标识的硬门传播，不使用可诊断门的正常值。
    for (std::size_t i=0; i<p.gates.size(); ++i) {
        const auto& g = p.gates[i];
        const auto& ids = l.ids[i];
        if (ids.fault) continue;
        std::array<bool,3> args{};
        std::size_t j=0;
        for (; j<g.args.size(); ++j) {
            auto value=ctx.hard[ids.args[j]];
            if (value < 0) break;
            args[j] = value != 0;
        }
        if (j == g.args.size()) ctx.hard[ids.out] = Evaluate(g.op,args);
    }
    for (const auto& item : obs.expected) {
        const auto it = l.wire.find(item.first);
        if (it == l.wire.end() || it->second <= ctx.lastInput)
            throw std::invalid_argument("断言没有指定有效的门输出 " + item.first);
        ctx.targets[it->second] = item.second;
    }
    for (const auto& terms : obs.external) {
        Clause c;
        for (const auto& a : terms) {
            const bool neg = !a.empty() && a.front() == '!';
            const auto s = neg ? a.substr(1) : a;
            if (!p.exposed.count(s)) throw std::invalid_argument("外部引用必须列在 exposed 中 " + s);
            c.push_back(neg ? -l.wire.at(s) : l.wire.at(s));
        }
        ctx.external.push_back(std::move(c));
    }
    return ctx;
}

Context MakeContext(const Program& p, const Layout& l, const Observation& obs) {
    auto facts = PrepareFacts(p,l,obs);
    Context ctx;
    for (Var v=1; static_cast<std::size_t>(v)<facts.hard.size(); ++v) {
        if (facts.hard[v] >= 0) {
            ctx.hard.emplace_hint(ctx.hard.end(),v,facts.hard[v]!=0);
            if (v <= facts.lastInput) ctx.inputs.emplace_hint(ctx.inputs.end(),v,facts.hard[v]!=0);
        }
        if (facts.targets[v]>=0) ctx.targets.emplace_hint(ctx.targets.end(),v,facts.targets[v]!=0);
    }
    ctx.external = std::move(facts.external);
    return ctx;
}

// 通用模板已按文字排序且无重言式。代入输入只会删去文字或整个子句。
// 硬前驱的值在随后构造 local 时才代入，raw 必须保留原边界。
CNF LocalOriginal(const Layout& l, const Region& r, const CNF& general, const Facts& ctx) {
    CNF raw;
    raw.reserve(general.size()+r.gates.size());
    bool changed=false;
    for (const auto& c : general) {
        bool sat=false, shortened=false;
        for (int lit : c) {
            const Var v = std::abs(lit);
            if (v>ctx.lastInput || ctx.hard[v]<0) continue;
            if (ctx.hard[v] == (lit>0)) { sat=true; break; }
            shortened=true;
        }
        if (sat) continue;
        if (!shortened) { raw.push_back(c); continue; }
        auto& dest=raw.emplace_back();
        dest.reserve(c.size());
        for (int lit : c) {
            const Var v=std::abs(lit);
            if (v>ctx.lastInput || ctx.hard[v]<0) dest.push_back(lit);
        }
        changed=true;
    }
    for (auto i : r.gates) {
        const Var v=l.ids[i].out;
        if (ctx.targets[v]>=0) {
            raw.push_back({ctx.targets[v] ? v : -v});
            changed=true;
        }
    }
    if (changed) {
        std::sort(raw.begin(),raw.end());
        raw.erase(std::unique(raw.begin(),raw.end()),raw.end());
    }
    return raw;
}

CNF EncodeRegion(const Program& p, const Layout& l, const Region& r) {
    CNF out;
    out.reserve(r.gates.size()*3);
    for (auto i : r.gates) {
        const auto& ids = l.ids[i];
        const Var z=ids.out, a=ids.args[0], b=ids.args[1], other=ids.args[2];
        auto add = [&](std::initializer_list<int> lits) {
            auto& c=out.emplace_back();
            c.reserve(lits.size() + (ids.fault ? 1 : 0));
            c.insert(c.end(),lits);
            if (ids.fault) c.push_back(ids.fault);
        };
        switch (p.gates[i].op) {
        case Op::Copy: add({-a,z}); add({a,-z}); break;
        case Op::Not:  add({a,z}); add({-a,-z}); break;
        case Op::And:  add({-a,-b,z}); add({a,-z}); add({b,-z}); break;
        case Op::Or:   add({a,b,-z}); add({-a,z}); add({-b,z}); break;
        case Op::Xor:  add({a,b,-z}); add({a,-b,z}); add({-a,b,z}); add({-a,-b,-z}); break;
        case Op::Mux:  add({-a,-b,z}); add({-a,b,-z}); add({a,-other,z}); add({a,other,-z}); break;
        }
    }
    return Normalize(std::move(out));
}

CNF Original(const Program& p, const Layout& l, const Region& r,
             const CNF& general, const Context& ctx) {
    CNF raw = general;
    for (auto i : r.gates) {
        const Var id = l.wire.at(p.gates[i].out);
        const auto it = ctx.targets.find(id);
        if (it != ctx.targets.end()) raw.push_back({it->second ? id : -id});
    }
    return Restrict(raw, ctx.inputs);
}

Assignment FixedBoundary(const Region& r, const Context& ctx) {
    Assignment fixed;
    for (const auto v : r.inbound)
        if (ctx.hard.count(v)) fixed.emplace(v, ctx.hard.at(v));
    return fixed;
}
} // namespace mocd
