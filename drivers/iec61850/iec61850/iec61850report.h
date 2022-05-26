//
// Created by a on 2022/4/15.
//

#ifndef LIBIEC61850_IEC61850REPORT_H
#define LIBIEC61850_IEC61850REPORT_H

#include "iec61850_client.h"
#include <string>
#include <map>
#include <vector>
#include <memory>
#include "mms_value.h"

class iec61850model;


typedef void(*ClientReportControlBlock_set)(ClientReportControlBlock, bool);
typedef void (*ClientReportControlBlock_send)(IedConnection , IedClientError* , ClientReportControlBlock , uint32_t , bool );

#define RCB_MASK_ALL  RCB_ELEMENT_DATSET | RCB_ELEMENT_TRG_OPS | RCB_ELEMENT_RPT_ENA | RCB_ELEMENT_GI //对每个都不mask
#define TRG_OPT_ALL TRG_OPT_DATA_CHANGED | TRG_OPT_QUALITY_CHANGED | TRG_OPT_DATA_UPDATE | TRG_OPT_INTEGRITY | TRG_OPT_GI //全部变化都拉上来

// TODO: 提供功能
//  1.从 ref 生成 rcb
//  2.使能rcb
//  3.设置rcb参数
//  4.注册函数
//  5.发送
class ReportController{
public:

    sClientReportControlBlock* rcbA; // 堆上内存
    sClientReportControlBlock* rcbB;
    std::string ref;
    std::string refwithoutinstance;
    iec61850model* model; // 向上指的裸指针
    std::string datasetRef;
    LinkedList datasetDirectory;
    uint8_t mms_entryid[8]; //用vector


    void InheritHandlers();
    ReportController(){}
    ReportController(ClientReportControlBlock rcbA, ClientReportControlBlock rcbB, std::string ref, iec61850model* model);
    ReportController(std::string& ref, iec61850model* model);
    ~ReportController();

    IedClientError SetDataset();

    IedClientError Enable();
    IedClientError Disable();
    IedClientError GI();
    IedClientError Install(ReportCallbackFunction Func, void* parameter);
    IedClientError SetEntryId(const char* id);
    void SetCurrentEntryId(uint8_t id[8]);
    void SetTrgOps(int ops);
    IedClientError Send(uint32_t mask);


};


#endif //LIBIEC61850_IEC61850REPORT_H
