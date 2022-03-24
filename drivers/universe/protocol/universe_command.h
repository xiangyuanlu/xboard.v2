#pragma once

#include <command.h>

#include <memory>
#include <string>
#include <vector>

#include "universe_flow.h"

class UniverseCommand : public Command {
 public:
  UniverseCommand(std::string id);
  virtual ~UniverseCommand();
  bool TryPushSpot(std::shared_ptr<Spot> spot, const std::string& cmdId, int offset, int size);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string>& args) override;

  const std::string& ID() const;

  void AddFlow(const std::vector<std::string>& args);

 private:
  std::string id_;
  std::vector<std::shared_ptr<UniverseFlow>> flows_;
};