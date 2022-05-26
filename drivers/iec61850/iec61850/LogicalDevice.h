//
// Created by a on 2022/4/17.
//

#include <string>
#include <map>
#include "LogicalNode.h"
#include <memory>

#ifndef LIBIEC61850_LOGICALDEVICE_H
#define LIBIEC61850_LOGICALDEVICE_H


class LogicalDevice {
    std::string name;
    std::string ref;

    std::map<std::string, std::shared_ptr<LogicalNode>> LNPool;
};


#endif //LIBIEC61850_LOGICALDEVICE_H
