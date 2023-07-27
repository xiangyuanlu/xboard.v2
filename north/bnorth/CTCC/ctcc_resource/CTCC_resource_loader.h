#pragma once

#include "CTCC_define.h"
#include "CTCC_message.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

bool LoadTSemaphore(const SpotProxy<SpotResource<SpotAttr>>& spotSource, TSemaphore& result);

}
}  // namespace xbrother