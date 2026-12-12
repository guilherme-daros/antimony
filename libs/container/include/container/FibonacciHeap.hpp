#ifndef SB_CONTAINER_FIBONACCIHEAP_HPP
#define SB_CONTAINER_FIBONACCIHEAP_HPP

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

#include "SlotMap.hpp"

namespace sb::container {

template <typename T, std::size_t Capacity>
class FibonacciHeap {
 public:
  struct NodeData {
    T key{};
    int degree = 0;
    bool marked = false;
  };

  using SM = SlotMap<NodeData, Capacity + 1>;
  using Ref = typename SM::Ref;

  FibonacciHeap() { root = nodes.emplace(); }

  bool empty() const { return minRef.is_null(); }

  const T& top() const { return nodes[minRef].key; }

  size_t size() const { return count; }

  Ref insert(const T& value) {
    Ref ref = nodes.emplace(value);
    if (ref.is_null()) return ref;  // full
    nodes.attach(root, ref);
    if (minRef.is_null() || nodes[ref].key < nodes[minRef].key)
      minRef = ref;
    ++count;
    return ref;
  }

  void pop() {
    if (minRef.is_null()) return;
    Ref z = minRef;

    nodes.move_children(z, root);
    nodes.rem(z);
    --count;

    if (count == 0) {
      minRef = {0, 0};
    } else {
      consolidate();
    }
  }

  void decrease_key(Ref x, const T& newKey) {
    if (!nodes.is_valid(x)) return;
    if (newKey > nodes[x].key) return;
    nodes[x].key = newKey;
    Ref y = nodes.get_parent(x);
    if (!y.is_null() && y != root && nodes[x].key < nodes[y].key) {
      cut(x, y);
      cascading_cut(y);
    }
    if (nodes[x].key < nodes[minRef].key) minRef = x;
  }

  void remove(Ref x) {
    if (!nodes.is_valid(x)) return;
    Ref y = nodes.get_parent(x);
    if (!y.is_null() && y != root) {
      cut(x, y);
      cascading_cut(y);
    }
    minRef = x;
    pop();
  }

  // O(1) merge is not supported: each heap owns its own SlotMap,
  // so nodes cannot be moved between heaps without copying.

  void clear() {
    Ref child = nodes.first_child_ref(root);
    while (!child.is_null()) {
      Ref next = nodes.next_sibling_ref(child);
      clearRec(child);
      child = next;
    }
    minRef = {0, 0};
    count = 0;
  }

  void print(std::ostream& os = std::cout) const {
    if (minRef.is_null()) {
      os << "(empty)\n";
      return;
    }
    os << ".\n";
    Ref curr = nodes.first_child_ref(root);
    while (!curr.is_null()) {
      Ref next = nodes.next_sibling_ref(curr);
      printNode(os, curr, "", next.is_null());
      curr = next;
    }
  }

  void printLevels(std::ostream& os = std::cout) const {
    if (minRef.is_null()) {
      os << "(empty)\n";
      return;
    }

    struct LN {
      Ref ref;
      int parentIdx;
      std::string label;
      int width;
      int center;
    };

    constexpr int gap = 3;
    std::vector<std::vector<LN>> lvls;

    lvls.emplace_back();
    Ref r = nodes.first_child_ref(root);
    while (!r.is_null()) {
      std::string lbl = std::to_string(nodes[r].key);
      if (r == minRef) lbl += "*";
      if (nodes[r].marked) lbl += "(m)";
      lvls[0].push_back({r, -1, lbl, 0, 0});
      r = nodes.next_sibling_ref(r);
    }

    while (true) {
      auto& prev = lvls.back();
      std::vector<LN> next;
      for (int pi = 0; pi < (int)prev.size(); ++pi) {
        Ref c = nodes.first_child_ref(prev[pi].ref);
        while (!c.is_null()) {
          std::string lbl = std::to_string(nodes[c].key);
          if (c == minRef) lbl += "*";
          if (nodes[c].marked) lbl += "(m)";
          next.push_back({c, pi, lbl, 0, 0});
          c = nodes.next_sibling_ref(c);
        }
      }
      if (next.empty()) break;
      lvls.push_back(std::move(next));
    }

    for (int l = (int)lvls.size() - 1; l >= 0; --l) {
      for (int i = 0; i < (int)lvls[l].size(); ++i) {
        int cw = 0;
        if (l + 1 < (int)lvls.size()) {
          bool first = true;
          for (auto& ch : lvls[l + 1])
            if (ch.parentIdx == i) {
              if (!first) cw += gap;
              cw += ch.width;
              first = false;
            }
        }
        lvls[l][i].width =
            std::max((int)lvls[l][i].label.size(), cw);
      }
    }

    {
      int x = 0;
      for (auto& n : lvls[0]) {
        n.center = x + n.width / 2;
        x += n.width + gap;
      }
    }
    for (int l = 1; l < (int)lvls.size(); ++l) {
      int nextAvail = 0;
      int gs = 0;
      while (gs < (int)lvls[l].size()) {
        int pi = lvls[l][gs].parentIdx;
        int ge = gs;
        while (ge < (int)lvls[l].size() && lvls[l][ge].parentIdx == pi) ++ge;

        int tw = 0;
        for (int j = gs; j < ge; ++j) {
          if (j > gs) tw += gap;
          tw += lvls[l][j].width;
        }
        int sx = lvls[l - 1][pi].center - tw / 2;
        if (sx < nextAvail) sx = nextAvail;

        int cx = sx;
        for (int j = gs; j < ge; ++j) {
          lvls[l][j].center = cx + lvls[l][j].width / 2;
          cx += lvls[l][j].width + gap;
        }
        nextAvail = cx;
        gs = ge;
      }
    }

    int maxX = 0;
    for (auto& level : lvls)
      for (auto& n : level)
        maxX = std::max(maxX, n.center + (int)n.label.size() / 2 + 1);

    for (int l = 0; l < (int)lvls.size(); ++l) {
      std::string line(maxX, ' ');
      for (auto& n : lvls[l]) {
        int s = n.center - (int)n.label.size() / 2;
        for (int j = 0; j < (int)n.label.size(); ++j)
          if (s + j >= 0 && s + j < maxX) line[s + j] = n.label[j];
      }
      while (!line.empty() && line.back() == ' ') line.pop_back();
      os << line << "\n";

      if (l + 1 >= (int)lvls.size()) continue;

      std::string conn(maxX, ' ');
      for (int i = 0; i < (int)lvls[l].size(); ++i) {
        int fc = -1, lc = -1;
        for (int j = 0; j < (int)lvls[l + 1].size(); ++j)
          if (lvls[l + 1][j].parentIdx == i) {
            if (fc < 0) fc = j;
            lc = j;
          }
        if (fc < 0) continue;

        int pc = lvls[l][i].center;
        int fcc = lvls[l + 1][fc].center;
        int lcc = lvls[l + 1][lc].center;

        int lo = std::min(pc, fcc);
        int hi = std::max(pc, lcc);

        if (lo == hi) {
          if (lo >= 0 && lo < maxX) conn[lo] = '|';
        } else {
          for (int x = lo; x <= hi && x < maxX; ++x)
            if (x >= 0) conn[x] = '-';
          if (pc >= 0 && pc < maxX) conn[pc] = '+';
          for (int j = fc; j <= lc; ++j)
            if (lvls[l + 1][j].parentIdx == i) {
              int cc = lvls[l + 1][j].center;
              if (cc >= 0 && cc < maxX) conn[cc] = '+';
            }
        }
      }
      while (!conn.empty() && conn.back() == ' ') conn.pop_back();
      os << conn << "\n";
    }
  }

 private:
  SM nodes;
  Ref root;
  Ref minRef = {0, 0};
  size_t count = 0;

  void consolidate() {
    constexpr size_t D = 64;
    Ref A[D] = {};

    Ref child = nodes.first_child_ref(root);
    while (!child.is_null()) {
      Ref next = nodes.next_sibling_ref(child);
      nodes.detach(child);

      Ref xRef = child;
      int d = nodes[xRef].degree;
      while (!A[d].is_null()) {
        Ref yRef = A[d];
        if (nodes[xRef].key > nodes[yRef].key) std::swap(xRef, yRef);
        heap_link(yRef, xRef);
        A[d] = {0, 0};
        ++d;
      }
      A[d] = xRef;
      child = next;
    }

    minRef = {0, 0};
    for (size_t i = 0; i < D; ++i) {
      if (!A[i].is_null()) {
        nodes.attach(root, A[i]);
        if (minRef.is_null() || nodes[A[i]].key < nodes[minRef].key)
          minRef = A[i];
      }
    }
  }

  void heap_link(Ref y, Ref x) {
    nodes.detach(y);
    nodes.attach(x, y);
    nodes[x].degree++;
    nodes[y].marked = false;
  }

  void cut(Ref x, Ref y) {
    nodes.detach(x);
    nodes[y].degree--;
    nodes.attach(root, x);
    nodes[x].marked = false;
  }

  void cascading_cut(Ref y) {
    Ref z = nodes.get_parent(y);
    if (!z.is_null() && z != root) {
      if (!nodes[y].marked) {
        nodes[y].marked = true;
      } else {
        cut(y, z);
        cascading_cut(z);
      }
    }
  }

  void clearRec(Ref ref) {
    Ref child = nodes.first_child_ref(ref);
    while (!child.is_null()) {
      Ref next = nodes.next_sibling_ref(child);
      clearRec(child);
      child = next;
    }
    nodes.rem(ref);
  }

  void printNode(std::ostream& os, Ref ref, const std::string& prefix,
                 bool isLast) const {
    os << prefix << (isLast ? "└── " : "├── ") << nodes[ref].key;
    if (ref == minRef) os << " *";
    if (nodes[ref].marked) os << " (m)";
    os << "\n";

    Ref child = nodes.first_child_ref(ref);
    if (child.is_null()) return;

    std::string childPrefix = prefix + (isLast ? "    " : "│   ");
    while (!child.is_null()) {
      Ref next = nodes.next_sibling_ref(child);
      printNode(os, child, childPrefix, next.is_null());
      child = next;
    }
  }
};

}  // namespace sb::container

#endif  // SB_CONTAINER_FIBONACCIHEAP_HPP
