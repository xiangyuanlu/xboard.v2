//
// Created by QT-20210609 on 2022/4/28.
//

#ifndef LIBIEC61850_IEC61850FILECONTROLLOR_H
#define LIBIEC61850_IEC61850FILECONTROLLOR_H

#include "iec61850_client.h"

#include <stdlib.h>
#include <stdio.h>
#include <memory>
#include <thread>
#include <string>

class iec61850model; //先导入

class iec61850filecontrollor{
public:
    std::string localDirectoryPath;
    std::string destiDirectoryPath;
    uint32_t limit_interval;
    long long maxTimestamp;

    iec61850model* model;
    std::thread trapThread;

    iec61850filecontrollor(iec61850model* model);
    ~iec61850filecontrollor();

    void Connect(std::string localDirectoryPath, std::string destiDirectoryPath);

    void trap();
};


#endif //LIBIEC61850_IEC61850FILECONTROLLOR_H
