//
// Created by a on 2022/4/16.
//

#include "hal_thread.h"
#include <iostream>
#include <stdio.h>
#include "iec61850report.h"
#include "iec61850model.h"
#include <map>
#include <memory>
#include "iec61850connection.h"
#include <vector>
#include <string>
#include <fstream>
#include <assert.h>
#include "iec61850board.h"
#include "examples.cpp"
#include "iec61850filecontrollor.h"
#include<pthread.h>
#include "mms_value.h"
#include "thread_pool.h"

static iec61850thread_pool::thread_pool thread_pool_(20); //工作线程池

void
reportCallbackFunction(void* parameter, ClientReport report)
{

    thread_pool_.emplace([parameter, report](){
        auto reportcontroller = (ReportController*) parameter;

        LinkedList dataSetDirectory = (LinkedList) (reportcontroller->datasetDirectory);

        MmsValue* dataSetValues = ClientReport_getDataSetValues(report);

        printf("received report for %s with rptId %s\n", ClientReport_getRcbReference(report), ClientReport_getRptId(report));

        if (ClientReport_hasTimestamp(report)) {
            time_t unixTime = ClientReport_getTimestamp(report) / 1000;

#ifdef WIN32
            char* timeBuf = ctime(&unixTime);
#else
            char timeBuf[30];
		ctime_r(&unixTime, timeBuf);
#endif

            printf("  report contains timestamp (%u): %s", (unsigned int) unixTime, timeBuf);
        }

        if (dataSetDirectory) {
            int i;
            for (i = 0; i < LinkedList_size(dataSetDirectory); i++) {
                ReasonForInclusion reason = ClientReport_getReasonForInclusion(report, i);

                if (reason != IEC61850_REASON_NOT_INCLUDED) {
                    char valBuffer[500];
                    sprintf(valBuffer, "no value");

                    if (dataSetValues) {
                        MmsValue* value = MmsValue_getElement(dataSetValues, i);

                        if (value) {
                            MmsValue_printToBuffer(value, valBuffer, 500);
                        }
                    }

                    LinkedList entry = LinkedList_get(dataSetDirectory, i);

                    char* entryName = (char*) entry->data;

                    printf("  %s (included for reason %i): %s\n", entryName, reason, valBuffer);
                }
            }
        }
    });

}

std::vector<std::string> GetRPFromConfig(std::string path){
    std::ifstream infile;
    infile.open(path.data());   //将文件流对象与文件连接起来
    assert(infile.is_open());   //若失败,则输出错误消息,并终止程序运行
    std::string s;
    std::vector<std::string> data;
    while (getline(infile, s)){
        data.push_back(s.c_str());
    }

    infile.close();             //关闭文件输入流
    return data;
}

int main(int argc,char **argv){


    std::string ip = "192.168.11.1";
    std::string instance = "01";
    if(argc == 3) {
        ip = argv[1];
        instance = argv[2];
    }

    auto board = iec61850board();
    auto model = new iec61850model(instance);
    model->Connect(ip, ip, 102);
    std::cout<<"connected"<<std::endl;

    auto reports = GetRPFromConfig("./config");

    for(auto i=reports.begin(); i!=reports.end(); i++){
        auto ref = *i;
        model->reportpool.AddReportFromRef(ref);
        ReportController& report = model->reportpool.Pool.at(ref);
        // 3.1 判断是否是BR
        if (ref.find("BR")!=std::string::npos){
            std::cout<<"this is a buffered report"<<std::endl;
            char buf[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
            report.SetEntryId(buf);
        }
        report.Install(reportCallbackFunction, (void*)(&report));
        report.SetTrgOps(TRG_OPT_ALL);
        report.Enable();
    }

    model->filecontrollor.limit_interval = 1000;
    std::string localfilepath = "C:/Users/a/Desktop/COMTRADE/";
    model->filecontrollor.Connect(localfilepath, "/COMTRADE/");
//
//    std::string ref = "TEMPLATECTLSUP/LLN0.RP.rcb_YC_DCOper";
//    std::string ref = "simpleIOGenericIO/LLN0.RP.EventsRCB";
//    model->reportpool->AddReportFromRef(ref);
//    std::shared_ptr<ReportController>& report = model->reportpool->Pool[ref];
//    // 3.1 判断是否是BR
//    if (ref.find("BR")!=std::string::npos){
//        std::cout<<"this is a buffered report"<<std::endl;
//        char buf[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
//        report->SetEntryId(buf);
//    }
//    report->Install(reportCallbackFunction, (void*)(report.get()));
//    report->SetTrgOps(TRG_OPT_ALL);
//    report->Enable();
//
//    ref = "simpleIOGenericIO/LLN0.RP.EventsIndexed";
//    model->reportpool->AddReportFromRef(ref);
//    auto report2 = model->reportpool->Pool[ref];
//    // 3.1 判断是否是BR
//    report2->Install(reportCallbackFunction, (void*)(report2.get()));
//    report2->SetTrgOps(TRG_OPT_ALL);
//    report2->Enable();

    board.AddModel(ip, model);
    while(1){
//        model->reportpool.GIALL();
//        report2->GI();
        board.GIALL();
        Thread_sleep(1000);
        std::cout<<"gi"<<std::endl;
    }


//    model->Close();
    delete model;

    return 0;
}
