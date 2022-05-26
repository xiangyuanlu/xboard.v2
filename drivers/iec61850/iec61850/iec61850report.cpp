//
// Created by a on 2022/4/15.
//

#include "iec61850report.h"
#include "iec61850model.h"


ReportController::ReportController(ClientReportControlBlock rcbA, ClientReportControlBlock rcbB, std::string ref, iec61850model* model) {
    this->rcbA = rcbA;
    this->rcbB = rcbB;
    this->ref = ref;
    this->model = model;

    this->SetDataset();
}

ReportController::ReportController(std::string& inref, iec61850model* model) {
    this->model = model;
    this->ref = inref+model->instance;
    this->refwithoutinstance = inref;
    std::cout<<this->ref.c_str()<<std::endl;
    IedClientError error;
    this->rcbA = IedConnection_getRCBValues(model->conn.ConnA, &error, ref.c_str(), NULL);
    if(error != IED_ERROR_OK){
        printf("A网获取rcb错误，err = %d\n", error);
        throw "error";
    }
    this->rcbB = IedConnection_getRCBValues(model->conn.ConnB, &error, ref.c_str(), NULL);
    if(error != IED_ERROR_OK){
        printf("B网获取rcb错误，err = %d\n", error);
        throw "error";
    }

    this->SetDataset();

}

ReportController::~ReportController() {
    ClientReportControlBlock_destroy(this->rcbA);
    ClientReportControlBlock_destroy(this->rcbB);
}

IedClientError ReportController::Enable() {
    ClientReportControlBlock_setRptEna(rcbA, true);
    ClientReportControlBlock_setRptEna(rcbB, true);
    return Send(RCB_MASK_ALL);
}

IedClientError ReportController::Disable() {
    ClientReportControlBlock_setRptEna(rcbA, false);
    ClientReportControlBlock_setRptEna(rcbB, false);
    return Send(RCB_MASK_ALL);
}


IedClientError ReportController::GI() {
    ClientReportControlBlock_setGI(rcbA, true);
    ClientReportControlBlock_setGI(rcbB, true);
    return Send(RCB_MASK_ALL);
}


IedClientError ReportController::Install(ReportCallbackFunction Func, void *parameter) {
    IedConnection_installReportHandler(model->conn.ConnA, ref.data(), ClientReportControlBlock_getRptId(rcbA), Func,
                                       (void*) parameter);
    IedConnection_installReportHandler(model->conn.ConnB, ref.data(), ClientReportControlBlock_getRptId(rcbB), Func,
                                       (void*) parameter);
    return Send(RCB_MASK_ALL);
}

IedClientError ReportController::Send(uint32_t mask) {
    IedClientError err;
    auto con = model->GetConnection();
    if(model->conn.GetRunningIP() == model->conn.IPA) {
        IedConnection_setRCBValues(con, &err, rcbA, mask,
                                   true);
    } else{
        IedConnection_setRCBValues(con, &err, rcbB, mask,
                                   true);
    }
    return err;
}


void ReportController::SetTrgOps(int ops) {
    auto con = model->GetConnection();
    ClientReportControlBlock_setTrgOps(rcbA, ops);
    ClientReportControlBlock_setTrgOps(rcbB, ops);
}

IedClientError ReportController::SetEntryId(const char* id) {
    MmsValue *entryid = MmsValue_newOctetString(8,8);
    MmsValue_setOctetString(entryid, (uint8_t*)id, 8);
    ClientReportControlBlock_setEntryId(rcbA, entryid);
    ClientReportControlBlock_setEntryId(rcbB, entryid);
    MmsValue_delete(entryid);
    return Send(RCB_MASK_ALL);
}

IedClientError ReportController::SetDataset() {
    datasetRef = ClientReportControlBlock_getDataSetReference(this->rcbA);
    std::cout<<"dataset reference = "<<datasetRef<<std::endl;
    IedClientError error;
    bool isdeleteable;
    datasetDirectory = IedConnection_getDataSetDirectory(model->GetConnection(), &error, datasetRef.c_str(), &isdeleteable);
    return error;
}

void ReportController::SetCurrentEntryId(uint8_t id[8]) {
    MmsValue *entryid = MmsValue_newOctetString(8,8);
    MmsValue_setOctetString(entryid, (uint8_t*)id, 8);
    if(model->conn.GetRunningIP() == model->conn.IPA){
        ClientReportControlBlock_setEntryId(rcbA, entryid);
    }else{
        ClientReportControlBlock_setEntryId(rcbB, entryid);
    }
    MmsValue_delete(entryid);
    Send(RCB_MASK_ALL);
}





