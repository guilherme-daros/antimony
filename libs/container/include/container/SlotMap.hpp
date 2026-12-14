#ifndef SB_CONTAINER_SLOTMAP_HPP
#define SB_CONTAINER_SLOTMAP_HPP

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

namespace sb::container {

template <typename T, std::size_t Capacity>
class SlotMap {
 public:
  using Index = std::conditional_t<(Capacity < 65535), uint16_t, uint32_t>;

  // Wider than Index on purpose: a slot is retired when its generation wraps, and 16 bits wear out quickly.
  using Generation = uint32_t;

  struct Ref {
    Index idx = 0;
    Generation gen = 0;

    bool is_null() const { return idx == 0; }

    bool operator==(const Ref& other) const { return idx == other.idx && gen == other.gen; }
    bool operator!=(const Ref& other) const { return !(*this == other); }
  };

 private:
  struct Links {
    Index parent;
    Index firstChild;
    Index nextSibling;
    Index prevSibling;
  };

  struct Thing {
    alignas(T) std::byte storage[sizeof(T)];
    Generation gen = 1;
    bool active = false;
    union {
      Links tree;
      Index nextFree;
    };

    T& data() { return *reinterpret_cast<T*>(storage); }
    const T& data() const { return *reinterpret_cast<const T*>(storage); }
  };

  Thing pool[Capacity + 1];
  Index freeHead;
  Index freeTail;

 public:
  SlotMap() {
    static_assert(std::is_default_constructible_v<T>,
                  "SlotMap requires T to be default constructible for sentinel support");

    std::construct_at(&pool[0].data());
    pool[0].gen = 0;
    pool[0].active = false;
    pool[0].nextFree = 0;

    for (uint32_t i = 1; i <= Capacity; ++i) {
      pool[i].nextFree = (i < Capacity) ? static_cast<Index>(i + 1) : 0;
      pool[i].gen = 1;
      pool[i].active = false;
    }

    freeHead = (Capacity > 0) ? 1 : 0;
    freeTail = (Capacity > 0) ? static_cast<Index>(Capacity) : 0;
  }

  ~SlotMap() {
    for (uint32_t i = 1; i <= Capacity; ++i) {
      if (pool[i].active) {
        if constexpr (!std::is_trivially_destructible_v<T>) {
          std::destroy_at(&pool[i].data());
        }
      }
    }
    if constexpr (!std::is_trivially_destructible_v<T>) {
      std::destroy_at(&pool[0].data());
    }
  }

  SlotMap(const SlotMap&) = delete;
  SlotMap(SlotMap&&) = delete;
  SlotMap& operator=(const SlotMap&) = delete;
  SlotMap& operator=(SlotMap&&) = delete;

  Ref add(const T& value) { return emplace(value); }

  Ref add(T&& value) { return emplace(std::move(value)); }

  template <typename... Args>
  Ref emplace(Args&&... args) {
    if (freeHead == 0) return {0, 0};
    Index index = freeHead;
    // Constructed while the slot is still on the free list, so that a constructor that throws does not lose it.
    std::construct_at(&pool[index].data(), std::forward<Args>(args)...);
    freeHead = pool[index].nextFree;
    if (freeHead == 0) freeTail = 0;
    pool[index].active = true;
    pool[index].tree.parent = 0;
    pool[index].tree.firstChild = 0;
    pool[index].tree.nextSibling = 0;
    pool[index].tree.prevSibling = 0;

    return {index, pool[index].gen};
  }

  void rem(Ref h) {
    if (!is_valid(h)) return;

    detach(h);

    Index child = pool[h.idx].tree.firstChild;
    while (child != 0) {
      const Index next = pool[child].tree.nextSibling;
      pool[child].tree.parent = 0;
      pool[child].tree.nextSibling = 0;
      pool[child].tree.prevSibling = 0;
      child = next;
    }

    return_to_pool(static_cast<Index>(h.idx));
  }

  void remSubtree(Ref h) {
    if (!is_valid(h)) return;

    detach(h);

    // Free leaves first, so that no link is read from a slot after it has gone back to the free list.
    const Index start = static_cast<Index>(h.idx);
    Index current = start;

    while (true) {
      while (pool[current].tree.firstChild != 0) current = pool[current].tree.firstChild;
      if (current == start) break;

      const Index parent = pool[current].tree.parent;
      pool[parent].tree.firstChild = pool[current].tree.nextSibling;
      return_to_pool(current);
      current = parent;
    }

    return_to_pool(start);
  }

  void attach(Ref hparent, Ref hchild) {
    if (!is_valid(hparent) || !is_valid(hchild)) return;
    if (hparent == hchild) return;

    detach(hchild);

    Index p = static_cast<Index>(hparent.idx);
    Index c = static_cast<Index>(hchild.idx);

    pool[c].tree.parent = p;
    Index oldFirst = pool[p].tree.firstChild;
    pool[c].tree.nextSibling = oldFirst;

    if (oldFirst != 0) pool[oldFirst].tree.prevSibling = c;
    pool[p].tree.firstChild = c;
  }

  void detach(Ref hchild) {
    if (!is_valid(hchild)) return;
    Index c = static_cast<Index>(hchild.idx);
    Index p = pool[c].tree.parent;

    if (p == 0) return;

    Index prev = pool[c].tree.prevSibling;
    Index next = pool[c].tree.nextSibling;

    if (prev != 0) pool[prev].tree.nextSibling = next;
    else pool[p].tree.firstChild = next;

    if (next != 0) pool[next].tree.prevSibling = prev;
    pool[c].tree.parent = 0;
    pool[c].tree.nextSibling = 0;
    pool[c].tree.prevSibling = 0;
  }

  void move_children(Ref hsource, Ref htarget) {
    if (!is_valid(hsource) || !is_valid(htarget)) return;
    if (hsource == htarget) return;

    Index s = static_cast<Index>(hsource.idx);
    Index t = static_cast<Index>(htarget.idx);

    Index first = pool[s].tree.firstChild;
    if (first == 0) return;

    Index current = first;
    Index last = 0;
    while (current != 0) {
      pool[current].tree.parent = t;
      last = current;
      current = pool[current].tree.nextSibling;
    }

    Index target_old_first = pool[t].tree.firstChild;
    pool[last].tree.nextSibling = target_old_first;
    if (target_old_first != 0) pool[target_old_first].tree.prevSibling = last;

    pool[t].tree.firstChild = first;
    pool[first].tree.prevSibling = 0;
    pool[s].tree.firstChild = 0;
  }

  bool is_valid(Ref h) const {
    return h.idx > 0 && h.idx <= Capacity && pool[h.idx].gen == h.gen && pool[h.idx].active;
  };

  T& operator[](Ref h) { return pool[h.idx].data(); }

  const T& operator[](Ref h) const { return pool[h.idx].data(); };

  T& at(Ref h) {
    if (!is_valid(h)) return pool[0].data();
    else return pool[h.idx].data();
  }

  const T& at(Ref h) const {
    if (!is_valid(h)) return pool[0].data();
    else return pool[h.idx].data();
  }

  Ref get_parent(Ref h) const {
    if (!is_valid(h)) return {0, 0};

    Index p = pool[h.idx].tree.parent;
    return {p, pool[p].gen};
  }

  Ref first_child_ref(Ref h) const {
    if (!is_valid(h)) return {0, 0};
    Index fc = pool[h.idx].tree.firstChild;
    if (fc == 0) return {0, 0};
    return {fc, pool[fc].gen};
  }

  Ref next_sibling_ref(Ref h) const {
    if (!is_valid(h)) return {0, 0};
    Index ns = pool[h.idx].tree.nextSibling;
    if (ns == 0) return {0, 0};
    return {ns, pool[ns].gen};
  }

  template <bool IsConst>
  struct child_iterator_impl {
    using PointerType = std::conditional_t<IsConst, const Thing*, Thing*>;
    using ReferenceType = std::conditional_t<IsConst, const T&, T&>;
    using ValuePointerType = std::conditional_t<IsConst, const T*, T*>;

    Index current;
    PointerType nodes;

    child_iterator_impl(Index start, PointerType n) : current(start), nodes(n) {}

    ReferenceType operator*() const { return nodes[current].data(); }
    ValuePointerType operator->() const { return &nodes[current].data(); }

    child_iterator_impl& operator++() {
      if (current == 0) return *this;
      current = nodes[current].tree.nextSibling;
      return *this;
    }

    bool operator==(const child_iterator_impl& other) const { return current == other.current; }
    bool operator!=(const child_iterator_impl& other) const { return current != other.current; }
  };

  using child_iterator = child_iterator_impl<false>;
  using const_child_iterator = child_iterator_impl<true>;

  struct child_range {
    Index firstChild;
    Thing* nodes;
    child_iterator begin() { return child_iterator{firstChild, nodes}; }
    child_iterator end() { return child_iterator{0, nodes}; }
  };

  struct const_child_range {
    Index firstChild;
    const Thing* nodes;
    const_child_iterator begin() const { return const_child_iterator{firstChild, nodes}; }
    const_child_iterator end() const { return const_child_iterator{0, nodes}; }
  };

  child_range childrenOf(Ref h) {
    if (!is_valid(h) || pool[h.idx].tree.firstChild == 0) return child_range{0, pool};
    return child_range{pool[h.idx].tree.firstChild, pool};
  }

  const_child_range childrenOf(Ref h) const {
    if (!is_valid(h) || pool[h.idx].tree.firstChild == 0) return const_child_range{0, pool};
    return const_child_range{pool[h.idx].tree.firstChild, pool};
  }

 private:
  void return_to_pool(Index index) {
    if (pool[index].active) {
      if constexpr (!std::is_trivially_destructible_v<T>) {
        std::destroy_at(&pool[index].data());
      }
    }

    pool[index].active = false;
    pool[index].gen++;

    if (pool[index].gen == 0) return;

    pool[index].nextFree = 0;

    if (freeTail != 0) pool[freeTail].nextFree = index;
    else freeHead = index;

    freeTail = index;
  }
};

}  // namespace sb::container

#endif  // SB_CONTAINER_SLOTMAP_HPP
