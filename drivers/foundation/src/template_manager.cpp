#include "template_manager.h"

#include "log/log.h"

TemplateManager::TemplateManager() {}
TemplateManager::~TemplateManager() {}
TemplateManager& TemplateManager::Instance() {
  static TemplateManager mgr;
  return mgr;
}

std::shared_ptr<BoardTemplate> TemplateManager::GetTemplate(const std::string& boardType) {
  std::lock_guard<std::mutex> lock(mtx_tpl);
  for (auto& tpl : templArray) {
    if (tpl.boardType == boardType) {
      tpl.time = std::time(nullptr);
      return tpl.templ;
    }
  }

  //没找到，去Excel加载
  std::shared_ptr<BoardTemplate> brdTempl = std::make_shared<BoardTemplate>();

  auto res = LoadManager::Load(boardType, true, brdTempl);
  if (res < 0) {
    Error("Template:{} dosen't exist!", boardType);
    return nullptr;
  }

  for (auto& tpl : templArray) {
    if (tpl.templ == nullptr) {
      tpl.time = std::time(nullptr);
      tpl.boardType = boardType;
      tpl.templ = brdTempl;
      return brdTempl;
    }
  }

  //淘汰最老的
  int index = 0;
  uint32_t timeOldest = 0xffffffff;
  for (int i = 0; i < templArray.size(); i++) {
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