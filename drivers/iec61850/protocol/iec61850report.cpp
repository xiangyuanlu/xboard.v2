//
// Created by a on 2022/4/15.
//

#include "iec61850report.h"

#include "iec61850model.h"

ReportController::ReportController(std::string& inref, iec61850model* model) {
  this->model = model;
  this->ref = inref + model->instance;
  this->refwithoutinstance = inref;
  this->rcb = NULL;
  this->connect();
  //   this->SetDataset();
}

// rebuild rcb
IedClientError ReportController::connect() {
  IedClientError error;

  this->rcb = IedConnection_getRCBValues(model->conn->GetRunningConn(), &error,
                                         ref.c_str(), this->rcb);
  if (error != IED_ERROR_OK) {
    printf("获取rcb错误，err = %d\n", error);
  }
  return error;
}

ReportController::~ReportController() {
  ClientReportControlBlock_destroy(this->rcb);
}

IedClientError ReportController::Enable() {
  ClientReportControlBlock_setRptEna(rcb, true);
  return Send(RCB_ELEMENT_RPT_ENA | RCB_ELEMENT_TRG_OPS);
}

IedClientError ReportController::Disable() {
  ClientReportControlBlock_setRptEna(rcb, false);
  return Send(RCB_ELEMENT_RPT_ENA);
}

IedClientError ReportController::GI() {
  ClientReportControlBlock_setGI(rcb, true);
  return Send(RCB_ELEMENT_GI);
}

IedClientError ReportController::Install(ReportCallbackFunction Func,
                                         void* parameter) {
  IedConnection_installReportHandler(
      model->conn->GetRunningConn(), refwithoutinstance.c_str(),
      ClientReportControlBlock_getRptId(rcb), Func, (void*)this);
  // return Send(RCB_ELEMENT_RPT_ENA);
  // SetEntryId("01");
  return IED_ERROR_OK;
}

IedClientError ReportController::Send(uint32_t mask) {
  IedClientError err;
  auto con = model->GetConnection();
  IedConnection_setRCBValues(con, &err, rcb, mask, true);
  return err;
}

void ReportController::SetTrgOps(uint32_t ops) {
  ClientReportControlBlock_setTrgOps(rcb, ops);
  Send(RCB_ELEMENT_TRG_OPS);
}

void ReportController::SetOptFlds(int optflds) {
  ClientReportControlBlock_setOptFlds(rcb, optflds);
  Send(RCB_ELEMENT_OPT_FLDS);
}

IedClientError ReportController::SetEntryId(const char* id) {
  MmsValue* entryid = MmsValue_newOctetString(8, 8);
  MmsValue_setOctetString(entryid, (uint8_t*)id, 8);
  ClientReportControlBlock_setEntryId(rcb, entryid);
  MmsValue_delete(entryid);
  return Send(RCB_MASK_ALL);
}

IedClientError ReportController::SetDataset() {
  datasetRef = ClientReportControlBlock_getDataSetReference(this->rcb);
  std::cout << "dataset reference = " << datasetRef << std::endl;
  IedClientError error;
  bool isdeleteable;
  datasetDirectory = IedConnection_getDataSetDirectory(
      model->GetConnection(), &error, datasetRef.c_str(), &isdeleteable);
  return error;
}

void ReportController::SetCurrentEntryId(uint8_t id[8]) {
  MmsValue* entryid = MmsValue_newOctetString(8, 8);
  MmsValue_setOctetString(entryid, id, 8);
  ClientReportControlBlock_setEntryId(rcb, entryid);
  MmsValue_delete(entryid);
  Send(RCB_MASK_ALL);
}
