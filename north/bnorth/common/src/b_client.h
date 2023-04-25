// 一个webservice的客户端，具体业务交由运营商处理器执行
#pragma once

#include <memory>
#include <mutex>

namespace xbrother {
namespace xboard {
class BClient {
 public:
  BClient();
  ~BClient();
  void Start();
  void Stop();

 private:
  std::mutex m_funFlag;
};
}  // namespace xboard
}  // namespace xbrother
