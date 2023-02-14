#pragma once

#include <functional>
#include <vector>

struct Defer {
  Defer& operator+=(std::function<void()> block) {
    defers.emplace_back(std::move(block));
    return *this;
  }
  ~Defer() {
    while (!defers.empty()) {
      /* code */
      if (defers.back())
        defers.back()();
      defers.pop_back();
    }
  }

 private:
  std::vector<std::function<void()>> defers;
};
