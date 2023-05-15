#pragma once

#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

class SignalContainer : public ISpotContainer {
 public:
  void Load(const SpotResource& spotResource, std::shared_ptr<AbstractIndexer> indexer);
};

}  // namespace xboard
}  // namespace xbrother
