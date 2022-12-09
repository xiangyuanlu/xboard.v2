#pragma once
#include <deque>
#include <string>
#include <vector>

#include "internal/app/event/event_struct.h"
#include "internal/pkg/proto/event/event.pb.h"
using internal::pkg::proto::event::EventConfirmReq;
namespace xbrother {
namespace xboard {

class IEventOptionDB {
 public:
  IEventOptionDB() {}

  virtual ~IEventOptionDB() {}

  virtual int Init(const std::string &conf) = 0;

  virtual int AddEvent(const EventInfo &event) = 0;

  virtual int GetAllEvent(
      /*std::map<std::string, EventInfo> &events*/ std::deque<EventInfo>
          &events) = 0;

  virtual int UpdateEvent(const std::string &id, const EventInfo &event) = 0;

  virtual int DeleteEvent(const std::string &id) = 0;

  virtual int BatchOperation() = 0;

  virtual int EventConfirm(const EventConfirmReq *request) = 0;

  virtual int AutoConfirm(const std::string &ruleID) = 0;

  virtual int SetMaxStorage(int maxCount) = 0;
};

}  // namespace xboard
}  // namespace xbrother
