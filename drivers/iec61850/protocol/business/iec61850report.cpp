//
// Created by a on 2022/4/15.
//

#include "iec61850report.h"

#include <mutex>

#include "../iec61850model.h"

ReportController::ReportController(std::string& inref, bool isDefaultRCB,
                                   std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  this->ref = inref + model->instance;
  this->refwithoutinstance = inref;
  this->rcb = nullptr;
  this->entryID = nullptr;
  this->defaultRCB = isDefaultRCB;
  if (refwithoutinstance.find(".BR.") != std::string::npos) {
    this->bufferd = true;
  }
}

// build rcb
IedClientError ReportController::connect() {
  IedClientError error;
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    std::lock_guard<std::recursive_mutex> guard(
        temModel->conn->connCallMu_);
    if (!defaultRCB) {
      auto conn = temModel->conn->GetRunningConn();
      this->rcb = IedConnection_getRCBValues(conn, &error, ref.c_str(), this->rcb);
      // 首次探测：拼 instance 的路径若提示对象不存在/不可访问，则回退到不拼实例号的 inref 重试一次
      if (!probed_ && error != IED_ERROR_OK &&
          (error == IED_ERROR_OBJECT_DOES_NOT_EXIST ||
           error == IED_ERROR_OBJECT_ACCESS_UNSUPPORTED) &&
          ref != refwithoutinstance) {
        Info("RCB {} not found, retry without instance suffix: {}", ref, refwithoutinstance);
        IedClientError retryError;
        auto retryRcb =
            IedConnection_getRCBValues(conn, &retryError, refwithoutinstance.c_str(), this->rcb);
        if (retryError == IED_ERROR_OK) {
          this->rcb = retryRcb;
          this->ref = refwithoutinstance;
          this->noInstance_ = true;
          this->probed_ = true;
          error = IED_ERROR_OK;
          Info("RCB fallback success, use ref without instance: {}", this->ref);
        }
      } else if (error == IED_ERROR_OK) {
        this->probed_ = true;
      }
    } else {
      if (rptID.empty()) {
        Info("create default RCB failed,rptID is null");
        return IED_ERROR_OBJECT_DOES_NOT_EXIST;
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
    std::lock_guard<std::recursive_mutex> guard(
        temModel->conn->connCallMu_);
    IedConnection_installReportHandler(temModel->conn->GetRunningConn(), ref.c_str(),
                                       ClientReportControlBlock_getRptId(rcb), Func, (void*)this);
    return IED_ERROR_OK;
  } else
    return IED_ERROR_UNKNOWN;
}

IedClientError ReportController::Send(uint32_t mask) {
  IedClientError err;
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn != nullptr) {
    std::lock_guard<std::recursive_mutex> guard(
        temModel->conn->connCallMu_);
    auto con = temModel->GetConnection();
    if (con == nullptr) return IED_ERROR_NOT_CONNECTED;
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

//检查rcb是否有rptID，无则设置
IedClientError ReportController::setRptID() {
  if (rcb == nullptr) return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  std::string rptID = ClientReportControlBlock_getRptId(rcb);
  if (rptID.empty()) {
    ClientReportControlBlock_setRptId(rcb, ref.c_str());
    return Send(RCB_ELEMENT_RPT_ID);
  } else {
    return IED_ERROR_OK;
  }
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
  if (temModel != nullptr && temModel->conn != nullptr) {
    std::lock_guard<std::recursive_mutex> guard(
        temModel->conn->connCallMu_);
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
  auto temModel = model.lock();
  if (temModel == nullptr || temModel->conn == nullptr) {
    return IED_ERROR_NOT_CONNECTED;
  }
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return IED_ERROR_UNKNOWN;

  Info("board {} start rcb: {}", temBoard->board_info_->resource_id, ref);
  std::lock_guard<std::recursive_mutex> guard(temModel->conn->connCallMu_);
  IedClientError error;
  error = connect();
  if (error != IED_ERROR_OK) {
    Error("get rcb error: {}", IedClientErrToString(error));
    return error;
  }

  error = Disable();
  if (error != IED_ERROR_OK) return error;
  error = SetTrgOps();
  if (error != IED_ERROR_OK) return error;
  error = SetOptFlds();
  if (error != IED_ERROR_OK) return error;
  error = setInterity(RCB_INTERITY);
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
