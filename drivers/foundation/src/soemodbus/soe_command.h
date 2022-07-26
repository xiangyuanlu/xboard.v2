#pragma once

#include <memory>
#include <sol/sol.hpp>
#include <string>
#include <vector>

#include "command.h"
#include "soe_flow.h"

class SoeCommand : public Command {
  friend class SoeAppImpl;

  public:
  SoeCommand(std::string id, const std::string& param);
  SoeCommand(const SoeCommand& cmd, int spotSize);
  virtual ~SoeCommand();
  bool TryPushSpot(std::shared_ptr<Spot> spot, const std::string& cmdId, const std::string& offset, int size);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string>& args) override;

  const std::string& ID() const;

  void AddFlow(const std::vector<std::string>& args);
  const std::vector<std::shared_ptr<SoeFlow>>& Flows();

  bool Writable();

  private:
  std::unordered_map<std::string, std::string> spotCmdMap_;  //测点的resourceID，与【偏移量】这个对应关系
  sol::optional<sol::table> retArgs;
  int spotSize_ = 0;
  std::map<std::string, std::string> args_;
  std::string cmdID_;
  std::string spotVal_;  //要写入的测点的原始数据
  std::vector<std::shared_ptr<SoeFlow>> flows_;
};