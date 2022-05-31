//
// Created by a on 2022/4/17.
//

#include "iec61850model.h"

#include <iostream>

#include "iec61850_model.h"
#include "stdio.h"

// 模型相关
iec61850model::iec61850model(std::string& id, Board* board)
    : conn(),
      reportpool(this),
      filecontrollor(this),
      controller(this),
      board(board) {
  this->instance = id;
}

// 连接相关
IedClientError iec61850model::Connect(std::string& ip1, std::string& ip2,
                                      int port) {
  // std::cout << "connecting" << std::endl;
  return conn.Connect(ip1, ip2, port);
}

IedConnection iec61850model::GetConnection() { return conn.GetRunningConn(); }

void iec61850model::Close() { conn.Close(); }

void printDataDirectory(const char* doRef, IedConnection con) {
  IedClientError error;

  LinkedList dataAttributes =
      IedConnection_getDataDirectory(con, &error, doRef);

  // LinkedList dataAttributes = IedConnection_getDataDirectoryByFC(con, &error,
  // doRef, MX);

  if (dataAttributes != NULL) {
    LinkedList dataAttribute = LinkedList_getNext(dataAttributes);

    while (dataAttribute != NULL) {
      char* daName = (char*)dataAttribute->data;

      printf("DA: %s\n", (char*)dataAttribute->data);

      dataAttribute = LinkedList_getNext(dataAttribute);

      char daRef[130];
      sprintf(daRef, "%s.%s", doRef, daName);
      printDataDirectory(daRef, con);
    }
  }

  LinkedList_destroy(dataAttributes);
}

/*
TODO: 已弃用
    1. 使用libiec61850从server召模型十分便利，但仍有许多功能无法提供
        1.1 无法获取 dataibject 的 desc，即描述信息
        1.2 无法获取 report 的模板，仅能获取其模板+实例，如
            获取的 report 为 rcb_YC_DCOper01，01为实例号
            此函数将 report 的
            后 2 位
            默认为实例号直接删去，将report存为rcb_YC_DCOper，配合用户制定模型的实例号使用
    2. 本函数流程：
        2.1 遍历 server 中所有 dataset，取出测点信息，写入测点表
        2.2 遍历 server 中所有 report， 将 report 注册到模型的
iec61850reportpool。
*/

// std::vector<Spot*> iec61850model::CallModel() {
//     IedClientError error;
//     auto spots = std::vector<Spot*>();

//     auto con = this->GetConnection();

//     printf("Get logical device list...\n");
//     LinkedList deviceList = IedConnection_getLogicalDeviceList(con, &error);
//     if (error != IED_ERROR_OK) {
//         printf("Failed to read device list (error code: %i)\n", error);
//         return spots;
//     }

//     // TODO: 获得一个logical device
//     LinkedList device = LinkedList_getNext(deviceList);
//     while (device != NULL) {
//         printf("LD: %s\n", (char*) device->data);
//         LinkedList logicalNodes =
//         IedConnection_getLogicalDeviceDirectory(con, &error,(char*)
//         device->data);

//         // TODO: 获得一个logical node
//         LinkedList logicalNode = LinkedList_getNext(logicalNodes);
//         while (logicalNode != NULL) {
//             printf("  LN: %s\n", (char*) logicalNode->data);
//             char lnRef[129];
//             sprintf(lnRef, "%s/%s", (char*) device->data, (char*)
//             logicalNode->data); LinkedList dataSets =
//             IedConnection_getLogicalNodeDirectory(con, &error,
//             lnRef,ACSI_CLASS_DATA_SET);

//             // TODO: 获得一个dataset
//             LinkedList dataSet = LinkedList_getNext(dataSets);
//             while (dataSet != NULL) {
//                 char* dataSetName = (char*) dataSet->data;
//                 bool isDeletable;
//                 char dataSetRef[130];
//                 sprintf(dataSetRef, "%s.%s", lnRef, dataSetName);
//                 LinkedList dataSetMembers =
//                 IedConnection_getDataSetDirectory(con, &error,
//                 dataSetRef,&isDeletable);

//                 //TODO: 获得一个 data object 的 ref
//                 LinkedList dataSetMemberRef =
//                 LinkedList_getNext(dataSetMembers); while (dataSetMemberRef
//                 != NULL) {

//                     auto s = new Spot;

//                     char* memberRef = (char*) dataSetMemberRef->data;
//                     std::string smemberRef = memberRef;
//                     auto findex = smemberRef.find_first_of('[');
//                     auto lindex = smemberRef.find_last_of(']');
//                     auto t = smemberRef.substr(findex+1, lindex-findex-1);
//                     auto doRef = smemberRef.substr(0, findex);
//                     std::cout<<t;
//                     if(t == "MX"){
//                         s->type = "遥测";
//                         s->datatype = "浮点型";
//                     }
//                     if(t == "ST"){
//                         std::string slnRef = lnRef;
//                         // 归为遥测
//                         if(slnRef.find("GAPC") != std::string::npos ||
//                         slnRef.find("ATCC") != std::string::npos ||
//                                     slnRef.find("YLTC") !=
//                                     std::string::npos){
//                             s->type = "遥测";
//                             s->datatype = "浮点型";
//                         }
//                         else {
//                             s->type = "遥信";
//                             s->datatype = "布尔型";
//                         }
//                     }
//                     if(t == "CO"){
//                         s->type = "遥控";
//                         s->datatype = "布尔型";
//                     }
//                     if(t == "CO" || t == "SG"){
//                         s->type = "定值";
//                         s->datatype = "浮点型";
//                     }

//                     s->spotname = smemberRef.substr(0, findex);

//                     std::cout<<smemberRef<<std::endl;

//                     spots.push_back(s);
//                     dataSetMemberRef = LinkedList_getNext(dataSetMemberRef);
//                 }

//                 LinkedList_destroy(dataSetMembers);
//                 dataSet = LinkedList_getNext(dataSet);
//             }

//             LinkedList_destroy(dataSets);
//             LinkedList reports = IedConnection_getLogicalNodeDirectory(con,
//             &error, lnRef,ACSI_CLASS_URCB);

//             // TODO: 获得一个无缓冲report
//             LinkedList report = LinkedList_getNext(reports);
//             while (report != NULL) {
//                 char* reportName = (char*) report->data;
//                 printf("    RP: %s\n", reportName);
//                 // TODO: 注册这个report
//                 char RPRef[200];
//                 sprintf(RPRef, "%s.RP.%s", lnRef, reportName);
//                 std::string sRPRef = RPRef;
//                 sRPRef = sRPRef.substr(0, sRPRef.length()-2);
//                 std::cout<<sRPRef<<std::endl;
//                 this->reportpool.AddReportFromRef(sRPRef);
//                 report = LinkedList_getNext(report);
//             }

//             LinkedList_destroy(reports);
//             reports = IedConnection_getLogicalNodeDirectory(con, &error,
//             lnRef,ACSI_CLASS_BRCB);

//             // TODO: 获得一个有缓存report
//             report = LinkedList_getNext(reports);
//             while (report != NULL) {
//                 char* reportName = (char*) report->data;
//                 printf("    BR: %s\n", reportName);
//                 // TODO: 注册这个report
//                 char RPRef[200];
//                 sprintf(RPRef, "%s.BR.%s", lnRef, reportName);
//                 std::string sRPRef = RPRef;
//                 sRPRef = sRPRef.substr(0, sRPRef.length()-2);
//                 this->reportpool.AddReportFromRef(sRPRef);
//                 report = LinkedList_getNext(report);
//             }

//             LinkedList_destroy(reports);
//             logicalNode = LinkedList_getNext(logicalNode);
//         }

//         LinkedList_destroy(logicalNodes);
//         device = LinkedList_getNext(device);
//     }

//     LinkedList_destroy(deviceList);
//     return spots;
// }
