////
//// Created by QT-20210609 on 2022/4/20.
////
//
//#include "hal_thread.h"
//#include <iostream>
//#include <stdio.h>
//#include "Report.h"
//#include "Model.h"
//#include <map>
//#include <memory>
//#include "Connection.h"
//#include <vector>
//#include <string>
//#include <fstream>
//#include <assert.h>
//#include "Board.h"
//
//
//void
//reportCallbackFunction(void* parameter, ClientReport report)
//{
//
//    auto reportcontroller = (ReportController*) parameter;
//
//    LinkedList dataSetDirectory = (LinkedList) (reportcontroller->datasetDirectory);
//
//    MmsValue* dataSetValues = ClientReport_getDataSetValues(report);
//
//    printf("received report for %s with rptId %s\n", ClientReport_getRcbReference(report), ClientReport_getRptId(report));
//
//    if(reportcontroller->datasetRef.find("YX")!=std::string::npos){
//        auto entryid = ClientReport_getEntryId(report);
//        reportcontroller->mms_entryid = std::shared_ptr<MmsValue>( MmsValue_clone(entryid));
//        uint8_t *id = MmsValue_getOctetStringBuffer(entryid);
//        printf("entry id = %02x, %02x, %02x, %02x, %02x, %02x, %02x, %02x \n", id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7]);
//    }
//
//    if (ClientReport_hasTimestamp(report)) {
//        time_t unixTime = ClientReport_getTimestamp(report) / 1000;
//
//#ifdef WIN32
//        char* timeBuf = ctime(&unixTime);
//#else
//        char timeBuf[30];
//		ctime_r(&unixTime, timeBuf);
//#endif
//
//        printf("  report contains timestamp (%u): %s", (unsigned int) unixTime, timeBuf);
//    }
//
//    if (dataSetDirectory) {
//        int i;
//        for (i = 0; i < LinkedList_size(dataSetDirectory); i++) {
//            ReasonForInclusion reason = ClientReport_getReasonForInclusion(report, i);
//
//            if (reason != IEC61850_REASON_NOT_INCLUDED) {
//
//                char valBuffer[500];
//                sprintf(valBuffer, "no value");
//
//                if (dataSetValues) {
//                    MmsValue* value = MmsValue_getElement(dataSetValues, i);
//
//                    if (value) {
//                        MmsValue_printToBuffer(value, valBuffer, 500);
//                    }
//                }
//
//                LinkedList entry = LinkedList_get(dataSetDirectory, i);
//
//                char* entryName = (char*) entry->data;
//
//                printf("  %s (included for reason %i): %s\n", entryName, reason, valBuffer);
//            }
//        }
//    }
//
//}
//
//class ModelConfig{
//public:
//    char* ip1;
//    char* ip2;
//    int instance;
//    std::vector<std::string> reports;
//};
//
////ModelConfig* GetConfigFromJSON(std::string path){
////
////}
//
//std::vector<std::string> GetRPFromConfig(std::string path){
//    std::ifstream infile;
//    infile.open(path.data());   //将文件流对象与文件连接起来
//    assert(infile.is_open());   //若失败,则输出错误消息,并终止程序运行
//    std::string s;
//    std::vector<std::string> data;
//    while (getline(infile, s)){
//        data.push_back(s.c_str());
//    }
//
//    infile.close();             //关闭文件输入流
//    return data;
//}
//
//int example_GI(){
//
//    auto reports = GetRPFromConfig("./config");
//    auto ips = GetRPFromConfig("./ip");
//
//    auto board = Board();
//    Model* model;
//    int port;
//
//    std::vector<std::thread> threads;
//
//
//    for(auto ip=ips.begin(); ip!=ips.end(); ip++){
//        std::cout<<"ip: "<<ip->c_str()<<std::endl;
////    const char* ip1 = "192.168.248.1";
////    const char* ip2 = "192.168.23.1";
//        port = 102;
//
//        // 1. 创建模型并连接
//        model = new Model("01");
//        model->conn = new Connection;
//        model->Connect(ip->c_str(), ip->c_str(), port);
//
//        std::cout<<"connected"<<std::endl;
//
//        // 2.创建report pool 和 守护进程
//        model->reportpool = new ReportPool(model);
//
//        // 3.添加report
//        for(auto i=reports.begin(); i!=reports.end(); i++){
//            auto ref = *i;
//            model->reportpool->AddReportFromRef(ref);
//            auto report = model->reportpool->Pool[ref];
//            // 3.1 判断是否是BR
//            if (ref.find("BR")!=std::string::npos){
//                std::cout<<"this is a buffered report"<<std::endl;
//                char buf[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
//                report->SetEntryId(buf);
//            }
//            report->Install(reportCallbackFunction, (void*)(report.get()));
//            report->SetTrgOps(TRG_OPT_ALL);
//            report->Enable();
//        }
//
//        // 4.把model添加进板卡
//        std::cout<<"add model to board"<<std::endl;
//        board.AddModel(ip->c_str(), model);
//    }
//
//
//    while(1){
//        Thread_sleep(1000);
//        board.GIALL();
//    }
//    return 0;
//
//}
//
