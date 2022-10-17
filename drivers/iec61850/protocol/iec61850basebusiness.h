#pragma once
#include "board.h"
#include "iec61850Interface.h"
class iec61850model;
class iec61850baseBusiness : public iec61850::IBusiness {
 public:
  iec61850model* model;
  virtual bool start() override { return true; }
  virtual bool stop() override { return true; }
  virtual bool restart() override { return true; }
  virtual bool exit() override { return true; }
  virtual bool collect() override { return true; }
  XbrotherStatus getBoardStatus();
};