//
// Created by a on 2022/4/17.
//

#ifndef LIBIEC61850_LOGICALNODE_H
#define LIBIEC61850_LOGICALNODE_H

#include <string>
#include <map>
#include "DataObject.h"
#include <memory>

class LogicalNode {
    std::string name;
    std::string ref;
    std::map<std::string, std::shared_ptr<DataObject>> DOPool;
};


#endif //LIBIEC61850_LOGICALNODE_H
