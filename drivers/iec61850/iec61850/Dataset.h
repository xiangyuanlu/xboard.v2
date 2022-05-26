//
// Created by a on 2022/4/17.
//

#ifndef LIBIEC61850_DATASET_H
#define LIBIEC61850_DATASET_H

#include <string>
#include <map>
#include "Report.h"
#include <memory>

class Dataset {
    std::string name;
    std::string ref;

    std::map<std::string, std::shared_ptr<ReportController>> RPPool;
};


#endif //LIBIEC61850_DATASET_H
