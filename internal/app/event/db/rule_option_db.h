#pragma once
#include <deque>
#include <string>
#include <vector>

#include "internal/app/event/event_struct.h"
namespace xbrother {
namespace xboard {

class IRuleOptionDB {
 public:
  IRuleOptionDB() {}

  virtual ~IRuleOptionDB() {}

  virtual int Init(const std::string &conf) = 0;

  virtual int AddRule(const string &reid, const std::string &rule, const std::string &type) = 0;

  virtual int DelRule(const string &reid, const std::string &type) = 0;

  virtual int UpdateRule(const string &reid, const std::string &rule, const std::string &type) = 0;

  virtual int GetRule(const string &reid, std::string &rules, const std::string &type) = 0;

  virtual int GetAllRule(std::map<std::string, SrtRule> &allRule) = 0;
};

}  // namespace xboard
}  // namespace xbrother
