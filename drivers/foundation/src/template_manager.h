#pragma once

#include <array>
#include <mutex>

#include "load_template.h"

class TemplateManager {
 public:
  static TemplateManager& Instance();

  std::shared_ptr<BoardTemplate> GetTemplate(const std::string& boardType);
  void RemoveTemmplate(const std::string& boardType);

 private:
  TemplateManager();
  ~TemplateManager();
  TemplateManager(const TemplateManager&) = delete;
  TemplateManager& operator=(const TemplateManager&) = delete;

 private:
  struct TemplateWrapper {
    uint32_t time = 0;      //最近一次访问时间
    std::string boardType;  //模板型号
    std::shared_ptr<BoardTemplate> templ;
  };

  std::mutex mtx_tpl;

  std::array<TemplateWrapper, 10> templArray;
};