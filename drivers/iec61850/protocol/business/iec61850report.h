//
// Created by a on 2022/4/15.
//
#pragma once

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "iec61850_client.h"
#include "mms_value.h"

//完整性周期上送的间隔时间
#define RCB_INTERITY 60000

class IEC61850Model;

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
  std::string rptID;
  std::string refwithoutinstance;
  std::weak_ptr<IEC61850Model> model;  // 向上的指针
  std::string datasetRef;
  LinkedList datasetDirectory;
  uint8_t mms_entryid[8] = {};  //条目标识符，断开连接后换网使用最后接收的entryID
  bool bufferd = false;         //是否缓存报告
  bool enableStatus = false;    //使能状态
  int64_t lastRecieve = 0;      //上一次收到报文的时间，通信中断推此时间
  // 本地单调时钟(steady_clock)的最近收报时间(ms)，用于无报告超时检测；
  // 不依赖报告内时间戳，设备时钟错误不影响判断。报告回调线程写、采集线程读
  std::atomic<int64_t> lastRecieveSteadyMs{0};
  bool defaultRCB = false;
  // 运行时探测：首次 connect() 拼 instance 失败后回退到 inref，
  // 探测成功一次后即固化结果，避免周期性自检反复多打一次失败请求
  bool probed_ = false;
  bool noInstance_ = false;

  void InheritHandlers();
  ReportController() {}
  IedClientError connect();
  ReportController(std::string& ref, bool isDefaultRCB, std::shared_ptr<IEC61850Model> model);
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
  IedClientError setRptID();
  IedClientError setInterity(uint interity);
  IedClientError StartRCB();

  bool IsBufferd();

  IedClientError Send(uint32_t mask);
};
