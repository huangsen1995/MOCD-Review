#include "Equivalence.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace mocd {
namespace {
// 独立的小型 SAT 判定器。先传播单位子句，再对未定变量分支。
// 它不调用消元函数，因而可用于检查压缩器给出的结果。
bool Solve(CNF f) {
    while (!f.empty()) {
        auto shortest = std::min_element(f.begin(), f.end(),
            [](const Clause& a, const Clause& b) { return a.size() < b.size(); });
        if (shortest->empty()) return false;
        const int lit = shortest->front();
        const int v = std::abs(lit);
        if (shortest->size() == 1) {
            f = Restrict(f, {{v, lit > 0}});
        } else {
            return Solve(Restrict(f, {{v, true}})) || Solve(Restrict(f, {{v, false}}));
        }
    }
    return true;
}

// 直接按真值表计算式（3）。低位为有序的共享变量，每个共享赋值对应
// 多个私有补全，分别在原式和候选中做存在量化。此处不依赖消元函数。
Check SmallEquivalence(const CNF& left, const CNF& right,
                       const Variables& retained, std::size_t limit) {
    std::array<Var,7> vars{};
    std::size_t size=0;
    for (const auto* f : {&left,&right}) for (const auto& c : *f) for (int lit : c) {
        const Var v=std::abs(lit);
        std::size_t i=0;
        while (i<size && vars[i]!=v) ++i;
        if (i==size) {
            if (size==limit) return {Verdict::Unknown,{}};
            vars[size++]=v;
        }
    }
    // 共享变量按编号升序，保留原先按 bits 递增返回的第一个反例。
    std::size_t shared=0;
    for (std::size_t i=0;i<size;++i)
        if (retained.count(vars[i])) std::swap(vars[shared++],vars[i]);
    std::sort(vars.begin(),vars.begin()+shared);
    using Word=std::uint64_t;
    constexpr Word patterns[] = {
        0xaaaaaaaaaaaaaaaaULL,0xccccccccccccccccULL,0xf0f0f0f0f0f0f0f0ULL,
        0xff00ff00ff00ff00ULL,0xffff0000ffff0000ULL,0xffffffff00000000ULL
    };
    // 每个机器字对应 64 组完整赋值。第七位用两个字表示。
    auto evaluate=[&](const CNF& f, Word high) {
        Word all=~Word{0};
        for (const auto& c : f) {
            Word any=0;
            for (int lit : c) {
                const Var v=std::abs(lit);
                std::size_t j=0;
                while (vars[j]!=v) ++j;
                const Word truth = j<6 ? patterns[j] : high;
                any |= lit>0 ? truth : ~truth;
            }
            all &= any;
            if (!all) break;
        }
        return all;
    };
    auto project=[&](const CNF& f) {
        Word a=evaluate(f,0), b=size==7 ? evaluate(f,~Word{0}) : 0;
        if (shared<7) {
            a|=b; b=0;
            for (std::size_t j=shared;j<6;++j) a|=a>>(1u<<j);
            if (shared<6) a&=(Word{1}<<(1u<<shared))-1;
        }
        return std::array<Word,2>{a,b};
    };
    const auto a=project(left), b=project(right);
    if (a==b) return {Verdict::Equal,{}};
    const unsigned half=a[0]!=b[0] ? 0 : 1;
    const auto diff=a[half]^b[half];
    unsigned index=0;
    while (!(diff & (Word{1}<<index))) ++index;
    const auto bits=64u*half+index;
    Assignment witness;
    for (std::size_t j=0;j<shared;++j) witness.emplace(vars[j],((bits>>j)&1u)!=0);
    return {Verdict::Different,std::move(witness)};
}
} // namespace

bool Satisfiable(const CNF& f, const Assignment& fixed) {
    if (externalModel && f.size()>48) return externalModel(f, fixed).has_value();
    return Solve(Restrict(f, fixed));
}

Check CheckEquivalence(const CNF& original, const CNF& candidate,
                       const Variables& retained, std::size_t maxVariables) {
    if (maxVariables<=7) return SmallEquivalence(original,candidate,retained,maxVariables);
    Variables vars = Support(original);
    const auto right = Support(candidate);
    vars.insert(right.begin(), right.end());
    // 限制的是局部验证规模，不是“抽样验证”。未知绝不当作等价。
    if (vars.size() > maxVariables || vars.size() >= 63) return {Verdict::Unknown, {}};
    std::vector<Var> shared;
    for (int v : vars) if (retained.count(v)) shared.push_back(v);
    // 式（3）：左右两侧仅共享故障与边界赋值，内部变量各自存在量化。
    const auto count = std::uint64_t{1} << shared.size();
    for (std::uint64_t bits = 0; bits < count; ++bits) {
        Assignment fixed;
        for (std::size_t j = 0; j < shared.size(); ++j)
            fixed[shared[j]] = ((bits >> j) & 1) != 0;
        if (Satisfiable(original, fixed) != Satisfiable(candidate, fixed))
            return {Verdict::Different, fixed};
    }
    return {Verdict::Equal, {}};
}
} // namespace mocd
