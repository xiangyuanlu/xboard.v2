#include "internal/app/event/event_option_db_helper.h"

#include "internal/app/event/event_option_db_sqlite.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

EventOptionDBHelper *EventOptionDBHelper::g_pEventOptionDBHelper =
    new EventOptionDBHelper;

int EventOptionDBHelper::Init(const EventDBConf *dbConf) {
  //目前只支持sqlite
  if (dbConf->name == "sqlite") {
    m_optionDB = std::make_shared<EventOptionDBSqlite>();
  } else {
    return PARAMS_ERROR;
  }

  return m_optionDB->Init(dbConf->conf);
}

}  // namespace xboard
}  // namespace xbrother
