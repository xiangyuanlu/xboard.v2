//
// Created by a on 2022/4/15.
//

#include "iec61850report.h"

#include "iec61850model.h"

ReportController::ReportController(std::string& inref,
                                   std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  this->ref = inref + model->instance;
  this->refwithoutinstance = inref;
  this->rcb = nullptr;
  this->entryID = nullptr;
  if (refwithoutinstance.find(".BR.") != std::string::npos) {
    this->bufferd = true;
  }
  //   this->SetDataset();
}

// rebuild rcb
IedClientError ReportController::connect() {
  IedClientError error;
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    this->rcb = IedConnection_getRCBValues(temModel->conn->GetRunningConn(), &error, ref.c_str(),
                                           this->rcb);

    if (error != IED_ERROR_OK) {
      Info("从设备获取rcb错误，err = {}，创建默认rcb", error);
      if (rptID.empty()) {
        return error;
      } else {
        this->rcb = ClientReportControlBlock_create(ref.c_str());
        ClientReportControlBlock_setRptId(rcb, rptID.c_str());
        error = IED_ERROR_OK;
      }
    }
    return error;
  } else {
    return IedClientError::IED_ERROR_UNKNOWN;
  }
}

ReportController::~ReportController() {
  Disable();
  if (this->rcb != nullptr) {
    ClientReportControlBlock_destroy(this->rcb);
    rcb = nullptr;
  }
}

IedClientError ReportController::Enable() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setRptEna(rcb, true);
  IedClientError err = Send(RCB_ELEMENT_RPT_ENA);
  if (err == IED_ERROR_OK)
    enableStatus = true;
  return err;
}

IedClientError ReportController::Disable() {
  enableStatus = false;
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setRptEna(rcb, false);
  return Send(RCB_ELEMENT_RPT_ENA);
}

IedClientError ReportController::GI() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setGI(rcb, true);
  return Send(RCB_ELEMENT_GI);
}

IedClientError ReportController::Install(ReportCallbackFunction Func,
                                         void* parameter) {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    IedConnection_installReportHandler(
        temModel->conn->GetRunningConn(), refwithoutinstance.c_str(),
        ClientReportControlBlock_getRptId(rcb), Func, (void*)this);
    // return Send(RCB_ELEMENT_RPT_ENA);
    // SetEntryId("01");
    return IED_ERROR_OK;
  } else
    return IED_ERROR_UNKNOWN;
}

IedClientError ReportController::Send(uint32_t mask) {
  IedClientError err;
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->GetConnection() != nullptr) {
    auto con = temModel->GetConnection();
    IedConnection_setRCBValues(con, &err, rcb, mask, true);
    return err;
  } else
    return IED_ERROR_UNKNOWN;
}

IedClientError ReportController::SetTrgOps() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setTrgOps(
      rcb, TRG_OPT_DATA_CHANGED | TRG_OPT_QUALITY_CHANGED | TRG_OPT_INTEGRITY | TRG_OPT_GI);
  return Send(RCB_ELEMENT_TRG_OPS);
}

IedClientError ReportController::SetOptFlds() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setOptFlds(
      rcb, RPT_OPT_BUFFER_OVERFLOW | RPT_OPT_CONF_REV | RPT_OPT_DATA_REFERENCE | RPT_OPT_DATA_SET |
               RPT_OPT_ENTRY_ID | RPT_OPT_SEQ_NUM | RPT_OPT_TIME_STAMP);
  return Send(RCB_ELEMENT_OPT_FLDS);
}

IedClientError ReportController::setInterity(uint interity) {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setIntgPd(rcb, interity);
  return Send(RCB_ELEMENT_INTG_PD);
}

IedClientError ReportController::SetEntryId() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setEntryId(rcb, entryID);
  return Send(RCB_ELEMENT_ENTRY_ID);
}

IedClientError ReportController::SetDataset() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  datasetRef = ClientReportControlBlock_getDataSetReference(this->rcb);
  IedClientError error;
  bool isdeleteable;
  auto temModel = model.lock();
  if (temModel != nullptr) {
    datasetDirectory = IedConnection_getDataSetDirectory(
        temModel->GetConnection(), &error, datasetRef.c_str(), &isdeleteable);
    return error;
  } else
    return IED_ERROR_UNKNOWN;
}

IedClientError ReportController::SetCurrentEntryId() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  ClientReportControlBlock_setEntryId(rcb, entryID);
  return Send(RCB_ELEMENT_ENTRY_ID);
}

IedClientError ReportController::StartRCB() {
  Info("start rcb");
  connect();
  IedClientError error;
  error = Disable();
  if (error != IED_ERROR_OK) return error;
  error = SetTrgOps();
  if (error != IED_ERROR_OK) return error;
  error = SetOptFlds();
  if (error != IED_ERROR_OK) return error;
  error = setInterity(10000);
  if (error != IED_ERROR_OK) return error;
  if (bufferd) {
    if (entryID != nullptr) {
      error = SetCurrentEntryId();
    } else {
      if (rcb != nullptr) this->entryID = ClientReportControlBlock_getEntryId(rcb);
    }
  }
  error = Enable();
  return error;
}

bool ReportController::IsBufferd() { return bufferd; }
