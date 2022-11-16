//
// Created by a on 2022/4/15.
//

#include "iec61850report.h"

#include "iec61850model.h"

ReportController::ReportController(std::string& inref, IEC61850model* model) {
  this->model = model;
  this->ref = inref + model->instance;
  this->refwithoutinstance = inref;
  this->rcb = NULL;
  this->connect();
  if (refwithoutinstance.find(".BR.") != std::string::npos) {
    if (rcb != NULL) this->entryID = ClientReportControlBlock_getEntryId(rcb);
    this->bufferd = true;
  }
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
  Disable();
  ClientReportControlBlock_destroy(this->rcb);
}

IedClientError ReportController::Enable() {
  enableStatus = true;
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  // Disable();
  ClientReportControlBlock_setRptEna(rcb, true);
  return Send(RCB_ELEMENT_RPT_ENA);
}

IedClientError ReportController::Disable() {
  enableStatus = false;
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setRptEna(rcb, false);
  return Send(RCB_ELEMENT_RPT_ENA);
}

IedClientError ReportController::GI() {
  // std::cout << "reportcontroller GI" << std::endl;
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setGI(rcb, true);
  // std::cout << "reportcontroller GI over" << std::endl;
  return Send(RCB_ELEMENT_GI);
}

IedClientError ReportController::Install(ReportCallbackFunction Func,
                                         void* parameter) {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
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

IedClientError ReportController::SetTrgOps() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  int trg = ClientReportControlBlock_getTrgOps(rcb);
  ClientReportControlBlock_setTrgOps(rcb, trg);
  return Send(RCB_ELEMENT_TRG_OPS);
}

IedClientError ReportController::SetOptFlds() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  int flds = ClientReportControlBlock_getOptFlds(rcb);
  ClientReportControlBlock_setOptFlds(rcb, flds);
  return Send(RCB_ELEMENT_OPT_FLDS);
}

IedClientError ReportController::SetEntryId() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  // MmsValue* entryid = MmsValue_newOctetString(8, 8);
  // MmsValue_setOctetString(entryid, (uint8_t*)id, 8);
  ClientReportControlBlock_setEntryId(rcb, entryID);
  // entryID = entryid;
  Info("rcb  reset:  {}  entryID:  {}", ref,
       MmsValue_getOctetStringOctet(entryID, 0));
  return Send(RCB_ELEMENT_ENTRY_ID);
}

IedClientError ReportController::SetDataset() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  datasetRef = ClientReportControlBlock_getDataSetReference(this->rcb);
  std::cout << "dataset reference = " << datasetRef << std::endl;
  IedClientError error;
  bool isdeleteable;
  datasetDirectory = IedConnection_getDataSetDirectory(
      model->GetConnection(), &error, datasetRef.c_str(), &isdeleteable);
  return error;
}

IedClientError ReportController::SetCurrentEntryId() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setEntryId(rcb, entryID);
  Info(" rcb:  {}  set current entryID:  {}", ref, mms_entryid);
  return Send(RCB_ELEMENT_ENTRY_ID);
}

IedClientError ReportController::StartRCB() {
  // connect();
  IedClientError error;
  error = Disable();
  if (error != IED_ERROR_OK) return error;
  error = SetTrgOps();
  if (error != IED_ERROR_OK) return error;
  error = SetOptFlds();
  if (error != IED_ERROR_OK) return error;
  if (bufferd) {
    if (entryID == NULL) {
      error = SetEntryId();
      Info("rcb  reset:  {}  entryID:  {}", ref,
           MmsValue_getOctetStringOctet(entryID, 0));
    } else {
      error = SetCurrentEntryId();
      Info("rcb:  {}  entryID:  {}", ref,
           MmsValue_getOctetStringOctet(entryID, 0));
    }
    Info("rcb:  {}  entryID:  {}", ref,
         MmsValue_getOctetStringOctet(entryID, 0));
  }
  error = Enable();
  if (error == IED_ERROR_OK) enableStatus = true;
  return error;
}

bool ReportController::IsBufferd() { return bufferd; }
