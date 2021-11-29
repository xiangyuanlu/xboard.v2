#pragma once

#include <memory>
#include <mutex>
#include <deque>

#include "lib/types/app.h"
#include "lib/util/config.h"
#include "lib/types/publisher.h"
#include "xtsdb_handle.h"

namespace xbrother {
    namespace xtsd {
    class XtsdApp : public IApp {
        public:
            XtsdApp();

            ~XtsdApp() override;

            bool Init(const std::shared_ptr<IAppContext> &context) override;

            bool Start() override;

            bool Stop() override;

            std::string GetName() override;

            std::string GetVersion() override;

            int getHistoryData(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);
            int getStorageConfig(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);
            int setStorageConfig(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);
        private:
            bool SearchData(int time_begin, int time_end, std::string &oid, std::vector<Poco::JSON::Object> &data_json, std::string &msg);
            bool ExecCmdWithResultOriginal(const std::string &cmd, std::string &result);
            uint64_t ToUint64_t(std::string &data);
            void unixTime2Str(int iTime, char strTime[]);
            time_t strTime2unix(std::string timeStr);
            std::vector<std::string> SplitString(const std::string &str, const std::string &pattern);
            std::shared_ptr<IAppContext> context_;

            std::shared_ptr<XtsdHandle> xtsdHandle_;
            int m_period;
            int m_storage_time;
            bool m_InitFlag;
        };

    } //namespace xtsd
} //namespace xbrother
