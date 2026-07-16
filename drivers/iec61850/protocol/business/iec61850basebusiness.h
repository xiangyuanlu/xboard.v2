#pragma once

#include "../iec61850Interface.h"
#include "board.h"
class IEC61850Model;
class IEC61850baseBusiness : public iec61850::IBusiness {
 public:
  std::weak_ptr<IEC61850Model> model;
  virtual bool start() override { return true; }
  virtual bool stop() override { return true; }
  virtual bool restart() override { return true; }
  virtual bool exit() override { return true; }
  virtual bool collect() override { return true; }
  XbrotherStatus getBoardStatus();
  bool IsBoardInMaintenance();
};