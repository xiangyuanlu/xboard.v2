// B接口服务端
#pragma once

namespace xbrother {
namespace xboard {
class BServer {
 public:
  BServer();
  ~BServer();
  int Init();
  int Start();
  int Stop();

 private:
};

}  // namespace xboard
}  // namespace xbrother