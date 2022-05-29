//
// Created by QT-20210609 on 2022/4/19.
//

#include <map>
#include <memory>
#include <string>

#include "iec61850model.h"

#ifndef LIBIEC61850_BOARD_H
#define LIBIEC61850_BOARD_H

class iec61850board {
  public:
  std::map<std::string, std::shared_ptr<iec61850model>> modelPool;

  ~iec61850board();

  void AddModel(std::string& name, iec61850model* model);
  void DeleteModel(std::string& name);

  void GIALL();
};

#endif  // LIBIEC61850_BOARD_H
