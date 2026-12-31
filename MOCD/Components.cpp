#include "Components.h"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <utility>
#include <unordered_map>

namespace mocd {
namespace {
class UnionFind {
    std::vector<std::size_t> parent, size;
public:
    explicit UnionFind(std::size_t n) : parent(n), size(n, 1) {
        std::iota(parent.begin(), parent.end(), std::size_t{0});
    }
    std::size_t Find(std::size_t x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    }
    void Unite(std::size_t a, std::size_t b) {
        a = Find(a);
        b = Find(b);
        if (a == b) return;
        if (size[a] < size[b]) std::swap(a, b);
        parent[b] = a;
        size[a] += size[b];
    }
};
} // namespace

bool HasEmptyClause(const CNF& f) {
    return std::any_of(f.begin(), f.end(), [](const Clause& c) { return c.empty(); });
}

// 算法2 第03、10行。共享任何变量都要连通，正负文字使用同一个变量节点。
std::vector<std::size_t> ComponentIds(const CNF& f, const Variables& ignored) {
    UnionFind sets(f.size());
    // 连续变量只需一次下标访问；稀疏/偏大编号单独索引，避免按最大编号分配。
    const std::size_t unseen = f.size(), skip = unseen + 1;
    std::vector<std::size_t> first(f.size()*2+32, unseen);
    std::unordered_map<Var, std::size_t> sparse;
    for (Var v : ignored)
        if (static_cast<std::size_t>(v) < first.size()) first[v] = skip;
        else sparse.emplace(v, skip);
    for (std::size_t i = 0; i < f.size(); ++i) {
        for (int lit : f[i]) {
            const Var v = std::abs(lit);
            auto& pos = static_cast<std::size_t>(v) < first.size()
                ? first[v] : sparse.try_emplace(v, unseen).first->second;
            if (pos == unseen) pos = i;
            else if (pos != skip) sets.Unite(i, pos);
        }
    }
    std::vector<std::size_t> index(f.size(), unseen), ids(f.size());
    std::size_t next = 0;
    for (std::size_t i=0; i < f.size(); ++i) {
        auto& id = index[sets.Find(i)];
        if (id == unseen) id = next++;
        ids[i] = id;
    }
    return ids;
}

std::vector<CNF> ConnectedComponents(const CNF& f, const Variables& ignored) {
    std::vector<CNF> result;
    const auto ids = ComponentIds(f, ignored);
    for (std::size_t i = 0; i < f.size(); ++i) {
        if (ids[i] == result.size()) result.emplace_back();
        result[ids[i]].push_back(f[i]);
    }
    return result;
}
} // namespace mocd
