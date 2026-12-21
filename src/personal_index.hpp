#pragma once
#include <algorithm>
#include <memory>

namespace corerpg::psych::detail {
// Immutable AVL directories. Rebuilding the path also stages rotations, so
// neither an allocation failure nor a retained root can expose half an edit.
template <class K, class V> class Index {
    struct Node;
    using Link = std::shared_ptr<const Node>;
    struct Node {
        K key;
        V value;
        Link left, right;
        unsigned height;
    };
    Link root;
    static unsigned height(const Link &p) noexcept { return p ? p->height : 0; }
    static Link make(K k, const V &v, const Link &l, const Link &r) {
        return std::make_shared<Node>(k, v, l, r, 1 + std::max(height(l), height(r)));
    }
    static Link join(K k, const V &v, Link l, Link r) {
        if (height(l) > height(r) + 1) {
            if (height(l->right) > height(l->left)) {
                const auto &m = l->right;
                return make(m->key, m->value, make(l->key, l->value, l->left, m->left),
                            make(k, v, m->right, r));
            }
            return make(l->key, l->value, l->left, make(k, v, l->right, r));
        }
        if (height(r) > height(l) + 1) {
            if (height(r->left) > height(r->right)) {
                const auto &m = r->left;
                return make(m->key, m->value, make(k, v, l, m->left),
                            make(r->key, r->value, m->right, r->right));
            }
            return make(r->key, r->value, make(k, v, l, r->left), r->right);
        }
        return make(k, v, l, r);
    }
    static Link replace(const Link &p, K k, const V *v) {
        if (!p)
            return v ? make(k, *v, {}, {}) : Link{};
        if (k < p->key)
            return join(p->key, p->value, replace(p->left, k, v), p->right);
        if (k > p->key)
            return join(p->key, p->value, p->left, replace(p->right, k, v));
        if (v)
            return make(k, *v, p->left, p->right);
        if (!p->left)
            return p->right;
        if (!p->right)
            return p->left;
        auto next = p->right.get();
        while (next->left)
            next = next->left.get();
        return join(next->key, next->value, p->left, replace(p->right, next->key, nullptr));
    }
    static Link balanced(std::size_t lo, std::size_t hi, const auto &read) {
        if (lo == hi)
            return {};
        const auto mid = lo + (hi - lo) / 2;
        const auto [key, value] = read(mid);
        return make(key, value, balanced(lo, mid, read), balanced(mid + 1, hi, read));
    }
    static void walk(const Link &p, auto &f) {
        if (!p)
            return;
        walk(p->left, f);
        f(p->key, p->value);
        walk(p->right, f);
    }
    static bool walk_from(const Link &p, const K &lower, auto &f) {
        if (!p) return true;
        if (p->key < lower) return walk_from(p->right, lower, f);
        return walk_from(p->left, lower, f) && f(p->key, p->value) && walk_from(p->right, lower, f);
    }

  public:
    const V *get(K key) const noexcept {
        auto p = root.get();
        while (p) {
            if (p->key == key)
                return &p->value;
            p = (key < p->key ? p->left : p->right).get();
        }
        return nullptr;
    }
    // Caller has verified strict key order and bounded the count.
    void assign_sorted(std::size_t count, const auto &read) { root = balanced(0, count, read); }
    void put(K k, const V &v) { root = replace(root, k, &v); }
    void erase(K k) { root = replace(root, k, nullptr); }
    void each(auto f) const { walk(root, f); }
    void each_from(const K &lower, auto f) const { (void)walk_from(root, lower, f); }
};
} // namespace corerpg::psych::detail
