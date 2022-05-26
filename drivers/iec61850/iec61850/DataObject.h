//
// Created by a on 2022/4/17.
//

#include <string>
#include <map>
#include <memory>
#include "Dataset.h"

#ifndef LIBIEC61850_DATAOBJECT_H
#define LIBIEC61850_DATAOBJECT_H


class DataObject {
    std::string name;
    std::string ref;

    std::map<std::string, std::shared_ptr<Dataset>> DSPool;


    std::map<std::string, Dataset*>* Get_ALL_DS();
};


#endif //LIBIEC61850_DATAOBJECT_H
