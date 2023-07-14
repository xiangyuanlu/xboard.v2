#pragma once
#include <deque>
#include <string>
#include <vector>

#include "internal/app/event/event_struct.h"
#include "internal/pkg/proto/event/event.pb.h"
using internal::pkg::proto::event::EventConfirmReq;
using internal::pkg::proto::event::EventExportReq;
using internal::pkg::proto::event::EventInfoReq;
using internal::pkg::proto::event::EventInfoResp;
namespace xbrother {
namespace xboard {

class IEventOptionDB {
 public:
  IEventOptionDB() {}

  virtual ~IEventOptionDB() {}

  virtual int Init(const std::string &conf) = 0;

  virtual int AddEvent(const EventInfo &event) = 0;

  virtual int BatchAddEvent(const std::vector<EventInfo> &events) = 0;

  virtual int RecoverEvent(const EventInfo &event) = 0;

  virtual int UpdateEvent(const std::string &id, const EventInfo &event) = 0;

  virtual int DeleteEvent(const std::string &id) = 0;

  virtual int BatchRecoveEvent(const std::vector<EventInfo> &events) = 0;

  virtual int EventConfirm(const EventConfirmReq *request) = 0;

  virtual int AutoConfirm(const std::string &ruleID) = 0;

  virtual int SetMaxStorage(int maxCount) = 0;

  virtual int ExportEvent(const EventExportReq *request, std::vector<EventInfo> &events) = 0;

  virtual int GetEvent(const EventInfoReq *request, EventInfoResp *response) = 0;

  virtual int GetEventCount() = 0;
};

}  // namespace xboard
}  // namespace xbrother
