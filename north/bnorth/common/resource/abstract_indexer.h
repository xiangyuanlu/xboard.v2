// 索引器
#pragma once

namespace xbrother {
namespace xboard {
class AbstractIndexer {
 public:
  virtual bool Load() = 0;
};
}  // namespace xboard
}  // namespace xbrother