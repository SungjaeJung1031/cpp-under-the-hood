// Sizes, allocation counts, weak_ptr lifetime, cycles, shared_from_this and destructor threads.
#include <functional>
#include <memory>
#include <thread>
#include <utility>

#include "bench.hpp"
#include "check.hpp"
#include "counting_new.hpp"

struct Widget {
  static inline int alive = 0;
  int data[16] = {};
  Widget() { ++alive; }
  Widget(const Widget&) = delete;
  Widget& operator=(const Widget&) = delete;
  ~Widget() { --alive; }
};

void sizes() {
  auto lambda = [](Widget* w) { delete w; };
  static_assert(sizeof(std::unique_ptr<Widget>) == sizeof(Widget*));
  static_assert(sizeof(std::unique_ptr<Widget, decltype(lambda)>) == 8);
  static_assert(sizeof(std::unique_ptr<Widget, void (*)(Widget*)>) == 16);
  static_assert(sizeof(std::shared_ptr<Widget>) == 16);
  std::unique_ptr<Widget, decltype(lambda)> p(new Widget, lambda);
  CHECK(Widget::alive == 1);
}

void allocation_counts() {
  long before = g_heap_allocs;
  auto a = std::make_shared<Widget>();  // control block + Widget together
  keep(a);
  CHECK(g_heap_allocs == before + 1);

  before = g_heap_allocs;
  std::shared_ptr<Widget> b(new Widget);  // Widget, then the control block
  keep(b);
  CHECK(g_heap_allocs == before + 2);
}

void weak_ptr_holds_memory() {
  std::weak_ptr<Widget> w;
  const long frees_before = g_deletes;
  {
    auto a = std::make_shared<Widget>();
    w = a;
  }
  keep(w);
  CHECK(Widget::alive == 0);         // the destructor ran when the last owner left
  CHECK(g_deletes == frees_before);  // ...but no memory was freed
  w.reset();
  CHECK(g_deletes == frees_before + 1);  // freed with the last weak_ptr

  // With shared_ptr(new T) the object's memory goes back right away.
  const long frees_before_new = g_deletes;
  {
    std::shared_ptr<Widget> b(new Widget);
    w = b;
  }
  keep(w);
  CHECK(g_deletes == frees_before_new + 1);  // the Widget; the control block is still there
  w.reset();
  CHECK(g_deletes == frees_before_new + 2);
}

struct Node {
  static inline int alive = 0;
  std::shared_ptr<Node> strong_peer;
  std::weak_ptr<Node> weak_peer;
  Node() { ++alive; }
  ~Node() { --alive; }
};

void cycle_leaks() {
  Node* leaked = nullptr;
  std::weak_ptr<Node> watch_a, watch_b;
  {
    auto b = std::make_shared<Node>();
    {
      auto a = std::make_shared<Node>();
      watch_a = a;
      watch_b = b;
      CHECK(a.use_count() == 1 && b.use_count() == 1);
      a->strong_peer = b;
      b->strong_peer = a;
      CHECK(a.use_count() == 2 && b.use_count() == 2);
      leaked = a.get();
    }  // `a` goes out of scope first, as in the post's table
    CHECK(watch_a.use_count() == 1 && watch_b.use_count() == 2);
  }
  CHECK(watch_a.use_count() == 1 && watch_b.use_count() == 1);
  CHECK(Node::alive == 2);  // both still alive, unreachable

  // Break one edge by hand so the test itself doesn't leak. Move it out first: A must not be
  // destroyed while its own member is still being reset.
  auto edge = std::move(leaked->strong_peer);
  edge.reset();
  CHECK(Node::alive == 0);
}

void weak_back_edge() {
  std::weak_ptr<Node> watch;
  {
    auto a = std::make_shared<Node>();
    auto b = std::make_shared<Node>();
    a->strong_peer = b;
    b->weak_peer = a;
    watch = a;
    CHECK(a.use_count() == 1);
    CHECK(b->weak_peer.lock() == a);
  }
  CHECK(Node::alive == 0);
  CHECK(watch.lock() == nullptr);
}

struct Button {
  static inline int alive = 0;
  std::function<void()> on_click;
  int clicks = 0;
  Button() { ++alive; }
  ~Button() { --alive; }
};

void callback_cycle() {
  Button* leaked = nullptr;
  {
    auto button = std::make_shared<Button>();
    button->on_click = [button] { ++button->clicks; };  // leak: the callback owns its owner
    leaked = button.get();
  }
  CHECK(Button::alive == 1);
  {
    auto callback = std::move(leaked->on_click);  // break the cycle by hand
    leaked->on_click = nullptr;
  }
  CHECK(Button::alive == 0);

  {
    auto button = std::make_shared<Button>();
    std::weak_ptr<Button> weak = button;
    button->on_click = [weak] {
      if (auto b = weak.lock()) ++b->clicks;
    };
    button->on_click();
    CHECK(button->clicks == 1);
  }
  CHECK(Button::alive == 0);
}

struct Session : std::enable_shared_from_this<Session> {
  std::shared_ptr<Session> self() { return shared_from_this(); }
};
struct SelfInConstructor : std::enable_shared_from_this<SelfInConstructor> {
  SelfInConstructor() { shared_from_this(); }
};

template <class F>
bool throws_bad_weak_ptr(F f) {
  try {
    f();
  } catch (const std::bad_weak_ptr&) {
    return true;
  }
  return false;
}

void shared_from_this_rules() {
  auto s = std::make_shared<Session>();
  auto again = s->self();
  CHECK(again == s && s.use_count() == 2);

  Session on_stack;
  CHECK(throws_bad_weak_ptr([&] { on_stack.self(); }));
  CHECK(throws_bad_weak_ptr([] { std::make_shared<SelfInConstructor>(); }));
}

struct RecordsThread {
  std::thread::id* out;
  explicit RecordsThread(std::thread::id* o) : out(o) {}
  ~RecordsThread() { *out = std::this_thread::get_id(); }
};

void destructor_runs_on_last_owners_thread() {
  std::thread::id destroyed_on;
  auto p = std::make_shared<RecordsThread>(&destroyed_on);
  std::thread worker([q = std::move(p)]() mutable { q.reset(); });
  const std::thread::id worker_id = worker.get_id();
  worker.join();
  CHECK(destroyed_on == worker_id);
  CHECK(destroyed_on != std::this_thread::get_id());
}

void arrays() {
  {
    std::shared_ptr<Widget[]> p(new Widget[3]);
    CHECK(Widget::alive == 3);
  }
  CHECK(Widget::alive == 0);  // delete[]: every element destroyed
}

struct ListNode {
  std::shared_ptr<ListNode> next;
};

void long_chain_unlinks_iteratively() {
  std::shared_ptr<ListNode> head;
  for (int i = 0; i < 1'000'000; ++i) {
    auto n = std::make_shared<ListNode>();
    n->next = std::move(head);
    head = std::move(n);
  }
  while (head) head = std::move(head->next);  // each node dies with an empty next
  CHECK(!head);
}

int main() {
  sizes();
  allocation_counts();
  weak_ptr_holds_memory();
  cycle_leaks();
  weak_back_edge();
  callback_cycle();
  shared_from_this_rules();
  destructor_runs_on_last_owners_thread();
  arrays();
  long_chain_unlinks_iteratively();
}
