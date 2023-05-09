#pragma once
#include "CTC_client.h"

namespace xbrother {
namespace xboard {
class CTCVipClient : CTCClient {
 public:
  CTCVipClient(const nlohmann::json& cfg);

  virtual void Start();

  virtual void Stop();
};

}  // namespace xboard
}  // namespace xbrother
