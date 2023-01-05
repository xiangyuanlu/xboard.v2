//
// Created by a on 2022/4/15.
//

#ifndef LIBIEC61850_IEC61850REPORT_H
#define LIBIEC61850_IEC61850REPORT_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "libiec61850/iec61850_client.h"
#include "libiec61850/mms_value.h"

class IEC61850model;

typedef void (*ClientReportControlBlock_set)(ClientReportControlBlock, bool);
typedef void (*ClientReportControlBlock_send)(IedConnection, IedClientError*,
                                              ClientReportControlBlock,
                                              uint32_t, bool);

#define RCB_MASK_ALL                                               \
  RCB_ELEMENT_DATSET | RCB_ELEMENT_TRG_OPS | RCB_ELEMENT_RPT_ENA | \
      RCB_ELEMENT_GI  //对每个都不mask
#define TRG_OPT_ALL                                       \
  TRG_OPT_DATA_CHANGED | TRG_OPT_GI | TRG_OPT_INTEGRITY | \
      TRG_OPT_DATA_UPDATE  //全部变化都拉上来

// TODO: 提供功能
//  1.从 ref 生成 rcb
//  2.使能rcb
//  3.设置rcb参数
//  4.注册函数
//  5.发送
class ReportController {
 public:
  sClientReportControlBlock* rcb;
  MmsValue* entryID;
  std::string ref;
  std::string refwithoutinstance;
  IEC61850model* model;  // 向上指的裸指针
  std::string datasetRef;
  LinkedList datasetDirectory;
  uint8_t mms_entryid[8];  //条目标识符，断开连接后换网使用最后接收的entryID
  bool bufferd = false;       //是否缓存报告
  bool enableStatus = false;  //使能状态
  int64_t lastRecieve = 0;  //上一次收到报文的时间，通信中断推此时间

  void InheritHandlers();
  ReportController() {}
  IedClientError connect();
  ReportController(std::string& ref, IEC61850model* model);
  ~ReportController();

  IedClientError SetDataset();

  IedClientError Enable();
  IedClientError Disable();
  IedClientError GI();
  IedClientError Install(ReportCallbackFunction Func, void* parameter);
  IedClientError SetEntryId();
  IedClientError SetCurrentEntryId();
  IedClientError SetTrgOps();
  IedClientError SetOptFlds();
  IedClientError StartRCB();

  bool IsBufferd();

  IedClientError Send(uint32_t mask);
};

#endif  // LIBIEC61850_IEC61850REPORT_H
