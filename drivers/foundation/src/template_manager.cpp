#include "template_manager.h"

#include "log/log.h"

TemplateManager::TemplateManager() {}
TemplateManager::~TemplateManager() {}
TemplateManager& TemplateManager::Instance() {
  static TemplateManager mgr;
  return mgr;
}

std::shared_ptr<BoardTemplate> TemplateManager::GetTemplate(const std::string& boardType) {
  {
    std::lock_guard<std::mutex> lock(mtx_tpl);
    for (auto& tpl : templArray) {
      if (tpl.boardType == boardType) {
        tpl.time = std::time(nullptr);
        return tpl.templ;
      }
    }
  }

  // Load template OUTSIDE the lock to avoid blocking other threads
  // when file I/O is slow (e.g. glusterfs mount not ready after reboot)
  std::shared_ptr<BoardTemplate> brdTempl = std::make_shared<BoardTemplate>();
  auto res = LoadManager::Load(boardType, true, brdTempl);
  if (res < 0) {
    Error("Template:{} doesn't exist!", boardType);
    return nullptr;
  }

  {
    std::lock_guard<std::mutex> lock(mtx_tpl);

    // Another thread may have loaded the same template while we were loading
    for (auto& tpl : templArray) {
      if (tpl.boardType == boardType) {
        return tpl.templ;
      }
    }

    for (auto& tpl : templArray) {
      if (tpl.templ == nullptr) {
        tpl.time = std::time(nullptr);
        tpl.boardType = boardType;
        tpl.templ = brdTempl;
        return brdTempl;
      }
    }

    int index = 0;
    uint32_t timeOldest = 0xffffffff;
    for (size_t i = 0; i < templArray.size(); i++) {
      if (templArray[i].time < timeOldest) {
        index = i;
        timeOldest = templArray[i].time;
      }
    }
    templArray[index].boardType = boardType;
    templArray[index].time = std::time(nullptr);
    templArray[index].templ = brdTempl;

    return brdTempl;
  }
}

void TemplateManager::RemoveTemmplate(const std::string& boardType) {
  std::lock_guard<std::mutex> lock(mtx_tpl);
  for (auto& tpl : templArray) {
    if (tpl.boardType == boardType) {
      tpl.time = std::time(nullptr);
      tpl.boardType = "";
      tpl.templ = nullptr;
      break;
    }
  }
}