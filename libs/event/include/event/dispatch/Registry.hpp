#ifndef SB_EVENT_DISPATCH_REGISTRY_HPP
#define SB_EVENT_DISPATCH_REGISTRY_HPP

// Who listens to an event, and safe removal while listeners are being called. The list is intrusive: each listener
// carries its own node, and each call in progress lives on the stack of its caller, so nothing is allocated.
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "event/platform/Concept.hpp"

namespace sb::event::dispatch {

// A listener's place in the list of one event.
struct Node {
  Node* previous = nullptr;
  Node* next = nullptr;
  void* target = nullptr;
  std::uint64_t joined = 0;
  bool linked = false;
};

namespace detail {
struct NoCondition {};
template <typename Platform>
struct ConditionFor {
  using type = NoCondition;
};
template <typename Platform>
  requires(Platform::has_threads)
struct ConditionFor<Platform> {
  using type = typename Platform::Condition;
};
}  // namespace detail

template <typename Event, typename Platform>
class Registry {
  using Lock = typename Platform::Lock;
  using Guard = platform::Guard<Lock>;

  // A callback that is running.
  struct Frame {
    const Node* node;
    std::uintptr_t context;
    Frame* next;
  };

  // A walk over the list that is in progress.
  struct Cursor {
    Node* next;
    Cursor* outer;
  };

 public:
  static void add(Node& node, Event* target) {
    const Guard guard{lock_};
    node.target = target;
    node.joined = ++sequence_;
    node.linked = true;
    node.previous = tail_;
    node.next = nullptr;
    (tail_ != nullptr ? tail_->next : head_) = &node;
    tail_ = &node;
    ++size_;
  }

  // Takes the listener off the list, so that no new call reaches it. False if it was not on it.
  static auto unlink(Node& node) -> bool {
    const Guard guard{lock_};
    if (!node.linked) {
      return false;
    }
    for (Cursor* cursor = cursors_; cursor != nullptr; cursor = cursor->outer) {
      if (cursor->next == &node) {
        cursor->next = node.next;
      }
    }
    (node.previous != nullptr ? node.previous->next : head_) = node.next;
    (node.next != nullptr ? node.next->previous : tail_) = node.previous;
    node.linked = false;
    --size_;
    return true;
  }

  // Returns once no other context is calling the listener. A listener may wait for itself from its own callback.
  // Without threads there is nothing that could be waited for.
  static void await([[maybe_unused]] const Node& node) {
    if constexpr (Platform::has_threads) {
      const std::uintptr_t self = Platform::context_id();
      const Guard guard{lock_};
      while (called_elsewhere(node, self)) {
        idle_.wait(lock_);
      }
    }
  }

  // Listeners that join after this are left out of a visit() up to the returned mark.
  static auto mark() -> std::uint64_t {
    const Guard guard{lock_};
    return sequence_;
  }

  static auto size() -> std::size_t {
    const Guard guard{lock_};
    return size_;
  }

  // Passes each listener that had joined by `upto` to call(), in the order they joined. The lock is not held during
  // the call, so it may add and remove listeners.
  template <typename Call>
  static void visit(std::uint64_t upto, Call&& call) {
    Cursor cursor{nullptr, nullptr};
    {
      const Guard guard{lock_};
      cursor = {head_, cursors_};
      cursors_ = &cursor;
    }
    const Walk walk{cursor};

    while (true) {
      Frame frame{nullptr, Platform::context_id(), nullptr};
      void* target = nullptr;
      {
        const Guard guard{lock_};
        Node* const node = cursor.next;
        if (node == nullptr || node->joined > upto) {
          return;
        }
        cursor.next = node->next;
        target = node->target;
        frame.node = node;
        frame.next = frames_;
        frames_ = &frame;
      }
      const Running running{frame};
      call(*static_cast<Event*>(target));
    }
  }

 private:
  struct Walk {
    Cursor& cursor;
    ~Walk() {
      const Guard guard{lock_};
      for (Cursor** at = &cursors_; *at != nullptr; at = &(*at)->outer) {
        if (*at == &cursor) {
          *at = cursor.outer;
          return;
        }
      }
    }
  };

  struct Running {
    Frame& frame;
    // Does not look at the node: the listener may have destroyed itself.
    ~Running() {
      {
        const Guard guard{lock_};
        for (Frame** at = &frames_; *at != nullptr; at = &(*at)->next) {
          if (*at == &frame) {
            *at = frame.next;
            break;
          }
        }
      }
      if constexpr (Platform::has_threads) {
        idle_.notify_all();
      }
    }
  };

  static auto called_elsewhere(const Node& node, std::uintptr_t self) -> bool {
    for (const Frame* frame = frames_; frame != nullptr; frame = frame->next) {
      if (frame->node == &node && frame->context != self) {
        return true;
      }
    }
    return false;
  }

  static inline Lock lock_;
  static inline typename detail::ConditionFor<Platform>::type idle_;
  static inline Node* head_ = nullptr;
  static inline Node* tail_ = nullptr;
  static inline Frame* frames_ = nullptr;
  static inline Cursor* cursors_ = nullptr;
  static inline std::uint64_t sequence_ = 0;
  static inline std::size_t size_ = 0;
};

}  // namespace sb::event::dispatch

#endif  // SB_EVENT_DISPATCH_REGISTRY_HPP
