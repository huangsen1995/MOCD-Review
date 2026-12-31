#include "Elimination.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace mocd {
namespace {
void Unique(CNF& f) {
    if (f.size()<2) return;
    std::sort(f.begin(),f.end());
    f.erase(std::unique(f.begin(),f.end()),f.end());
}
void Absorb(CNF& f) {
    // 只允许使用严格更短的子句吸收，保留空子句语义和规范顺序。
    if (f.size()<2) return;
    std::vector<char> drop(f.size());
    for (std::size_t i=0;i<f.size();++i) {
        const auto& c=f[i];
        for (const auto& d : f) if (d.size()<c.size() &&
                std::includes(c.begin(),c.end(),d.begin(),d.end())) {
            drop[i]=1; break;
        }
    }
    std::size_t keep=0;
    for (std::size_t i=0;i<f.size();++i) if (!drop[i]) {
        if (keep!=i) f[keep]=std::move(f[i]);
        ++keep;
    }
    f.resize(keep);
}
struct Bucket { CNF positive, negative; };
} // namespace

Projection ElimCanonical(const CNF& original, const Variables& internal, std::size_t budget) {
    if (original.empty()) return {{},0,true};
    if (internal.empty()) {
        CNF out=original;
        Absorb(out);
        return {std::move(out),0,true};
    }
    // 将子句分配给它涉及的最早待消变量。无关子句不再每次复制、排序。
    const std::vector<Var> order(internal.begin(),internal.end());
    std::vector<Bucket> buckets(order.size());
    CNF result;
    auto destination = [&](const Clause& c) -> CNF& {
        std::size_t first=order.size();
        bool positive=false;
        for (int l : c) {
            Var v=std::abs(l);
            if (v<order.front() || v>order.back()) continue;
            auto it=std::lower_bound(order.begin(),order.end(),v);
            if (*it==v && static_cast<std::size_t>(it-order.begin())<first) {
                first=it-order.begin();
                positive=(l>0);
                if (!first) break;
            }
        }
        if (first==order.size()) return result;
        return positive ? buckets[first].positive : buckets[first].negative;
    };
    for (const auto& c : original) destination(c).push_back(c);
    std::size_t used=0;
    for (std::size_t i=0;i<order.size();++i) {
        auto& pos=buckets[i].positive;
        auto& neg=buckets[i].negative;
        if (pos.empty() || neg.empty()) continue;
        // 在该变量第一次参与配对前完成去重，与每轮全局去重的配对数相同。
        Unique(pos); Unique(neg);
        if (pos.size()>(budget-used)/neg.size()) return {original,budget,false};
        used+=pos.size()*neg.size();
        const Var x=order[i];
        for (const auto& a : pos) for (const auto& b : neg) {
            Clause r;
            r.reserve(a.size()+b.size()-2);
            auto u=a.begin(), v=b.begin();
            while (u!=a.end() || v!=b.end()) {
                if (u!=a.end() && *u==x) {++u;continue;}
                if (v!=b.end() && *v==-x) {++v;continue;}
                if (v==b.end() || (u!=a.end() && *u<*v)) r.push_back(*u++);
                else if (u==a.end() || *v<*u) r.push_back(*v++);
                else { r.push_back(*u); ++u; ++v; }
            }
            bool tautology=false;
            for (int l : r) {
                if (l>0) break;
                if (std::binary_search(r.begin(),r.end(),-l)) { tautology=true; break; }
            }
            if (!tautology) destination(r).push_back(std::move(r));
        }
    }
    Unique(result);
    Absorb(result);
    return {std::move(result),used,true};
}

Projection ElimB(const CNF& original, const Variables& internal, std::size_t budget) {
    auto projection=ElimCanonical(Normalize(original),internal,budget);
    if (!projection.complete) projection.formula=original;
    return projection;
}
} // namespace mocd
