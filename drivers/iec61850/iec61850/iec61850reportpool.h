//
// Created by QT-20210609 on 2022/4/19.
//

#ifndef LIBIEC61850_IEC61850REPORTPOOL_H
#define LIBIEC61850_IEC61850REPORTPOOL_H

#include <string>
#include <memory>
#include "iec61850report.h"
#include <unordered_map>
#include <thread>
class iec61850model; //先导入

class iec61850reportpool {
public:
    std::unordered_map<std::string, ReportController> Pool;
    std::string instance;
    iec61850model* model;

    std::thread ReportProtector;

    iec61850reportpool(iec61850model* model);
    ~iec61850reportpool();

    IedClientError AddReportFromRef(std::string& ref);
    IedClientError EnableAll();
    IedClientError GIALL();
    IedClientError InstallAll(ReportCallbackFunction Func, void* parameter);

    // 监听model->conn的状态量，及时使能B网
    void Protect();
};




#endif //LIBIEC61850_IEC61850REPORTPOOL_H
