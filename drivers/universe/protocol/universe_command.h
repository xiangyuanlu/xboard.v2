#pragma once

#include <command.h>

#include <memory>
#include <string>
#include <vector>

#include "universe_flow.h"

class UniverseCommand : public Command {
 public:
  UniverseCommand(std::string id, const std::string& param);
  virtual ~UniverseCommand();
  bool TryPushSpot(std::shared_ptr<Spot> spot, const std::string& cmdId, int offset, int size);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string>& args) override;

  const std::string& ID() const;

  void AddFlow(const std::vector<std::string>& args);
  const std::vector<std::shared_ptr<UniverseFlow>>& Flows();

  bool Writable();

 private:
  std::map<std::string, std::string> args_;
  std::string cmdID_;
  std::vector<std::shared_ptr<UniverseFlow>> flows_;
};