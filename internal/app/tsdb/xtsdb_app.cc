#include <unordered_map>
#include <thread>
#include <time.h>
#include <iostream>
#include <sstream>
#include <fstream>
#include <ctime>

#include "publisher/push_helper.h"
#include "lib/types/error_code.h"
#include "lib/log/log.h"

#include "Poco/Net/HTTPRequest.h"
#include "Poco/Net/HTTPResponse.h"
#include "Poco/Net/HTTPClientSession.h"
#include "Poco/JSON/Parser.h"
#include "Poco/Dynamic/Struct.h"

#include "xtsdb_app.h"

using namespace std;
namespace xbrother {
    namespace xtsd {
        XtsdApp::XtsdApp() : context_(nullptr) {
            m_InitFlag = false;
        }

        XtsdApp::~XtsdApp() {
            Stop();
        }

        bool XtsdApp::Init(const std::shared_ptr<IAppContext> &context) {
            context_ = context;
            //读取APP配置
            std::unordered_map<std::string, std::string> params;
            context->GetConfig("xtsd_app", params);
            if (params.find("conf") == params.end()) {
                Errorf("xtsd app config file path unknown");
                return false;
            }

            XtsdbInit(params["conf"]);
            xtsdHandle_ = std::make_shared<XtsdHandle>();

            TConfigParam param;
            XtsdbGetConfig(param);
            xtsdHandle_->SetPeriod(param.iSpotMemoryTimeInterval);

            context_->RegisterApi("/offline_sync", std::bind(&XtsdApp::getHistoryData, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));
            context_->RegisterApi("/xtsdb/get", std::bind(&XtsdApp::getStorageConfig, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));
            context_->RegisterApi("/xtsdb/set", std::bind(&XtsdApp::setStorageConfig, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));

            //注册
            if (params.find("flag") == params.end()) {
                context_->RegisterDataSubscriber("xtsdb", xtsdHandle_);
            }
            m_InitFlag = true;
            return true;
        }

        bool XtsdApp::Start() {
            Infof("XtsdApp started");
            return true;
        }

        bool XtsdApp::Stop() {
            Infof("XtsdApp stopped");
            return true;
        }

        std::string XtsdApp::GetName() {
            return "xtsd";
        }

        std::string XtsdApp::GetVersion() {
            return "0.0.1";
        }

        int XtsdApp::getHistoryData(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg) {
            if (!m_InitFlag) {
                return UNKNOW_ERROR;
            }
            std::string resource_id;
            int ret = UNKNOW_ERROR;
            err_msg = "";
            //{域名}/offline_sync?action=get_data&time_begin=2013-07-22 12:00:00&time_end=-1&oid=1.3.6.1.4.1.41475.3.1.4.1.4,1.3.6.1.4.1.41475.3.1.4.1.10
            try {
                if (args.find("action") == args.end()) {
                    err_msg = "Param error";
                    return -1;
                }
                std::string action = args.at("action");
                if (action.compare("get_data") != 0) {
                    err_msg = "Param error";
                    return -1;
                }

                if (args.find("time_begin") == args.end()) {
                    err_msg = "Param error";
                    return -1;
                }
                std::string time_begin = args.at("time_begin");
                auto pos = time_begin.find("%20");
                if (pos != string::npos) {
                    time_begin.replace(pos, 3, " ");
                }

                if (args.find("time_end") == args.end()) {
                    err_msg = "Param error";
                    return -1;
                }
                std::string time_end = args.at("time_end");
                pos = time_end.find("%20");
                if (pos != string::npos) {
                    time_end.replace(pos, 3, " ");
                }
                if (args.find("oid") == args.end()) {
                    err_msg = "Param error";
                    return -1;
                }
                std::string oid = args.at("oid");

                if (oid.size() == 0) {
                    err_msg = "Param error";
                    return -1;
                }

                int tBegin = strTime2unix(time_begin);
                int tEnd = 0;
                if (time_end == "-1") {
                    std::string result;
                    ExecCmdWithResultOriginal("date +%s", result);
                    tEnd = atoi(result.c_str());
                } else {
                    tEnd = strTime2unix(time_end);
                }

                if (tBegin > tEnd) {
                    err_msg = "Param error";
                    return -1;
                }

                if (tEnd - tBegin > 3 * 24 * 60 * 60) {
                    err_msg = "Query duration error";
                    return -31;
                }
                std::vector<Poco::JSON::Object> data_json;
                SearchData(tBegin, tEnd, oid, data_json, err_msg);
                if (err_msg.find("No") != std::string::npos) {
                    return -33;
                }
                if (err_msg.find("Spot") != std::string::npos) {
                    return -32;
                }
                resp_json.set("data", data_json);
            } catch (...) {
                Errorf("getHistoryData catch.");
            }

            return SUCCESS_X;
        }

        bool XtsdApp::SearchData(int time_begin, int time_end, std::string &oid, std::vector<Poco::JSON::Object> &data_json, std::string &msg) {
            cout << "XtsdApp search" << endl;
            if (!m_InitFlag) {
                return UNKNOW_ERROR;
            }
            TWebParam tWebParam;
            tWebParam.iTsStart = time_begin;//ToUint64_t(resultStr);
            tWebParam.iTsEnd = time_end;

            //计算测点数量
            size_t pos, pre = 0, count = 0;
            while ((pos = oid.find(",", pre)) != std::string::npos) {
                ++count;
                pre = pos + 1;
            }
            if (count > 50) {
                msg = "Spot number out limit";
                return false;
            }
            int dataCount = 0;
            auto getDataFromXtsdb = [&](const std::string &oidStr) {
                std::vector<TDataUnit> dataVct;
                tWebParam.SpotId = oidStr;
                XtsdbGetData(tWebParam, dataVct);
                char tempC[30];
                Poco::JSON::Object spotObj;
                std::vector<Poco::JSON::Object> jsonVct;
                for (int i = 0; i < dataVct.size(); i++) {
                    Poco::JSON::Object jsonObj;
                    memset(tempC, 0, 30);
                    unixTime2Str(dataVct[i].iTstamp, tempC);
                    std::string time = tempC;
                    jsonObj.set("time", time);
                    jsonObj.set("val_snap", std::to_string(dataVct[i].val_.floatVal));
                    jsonVct.push_back(jsonObj);
                }
                dataCount += jsonVct.size();
                spotObj.set(oidStr, jsonVct);
                data_json.push_back(spotObj);
                return true;
            };

            //方便截取最后一段数据
            std::string strs = oid;
            std::string pattern = ",";
            size_t offset = strs.find(pattern);
            cout << "XtsdApp getDataFromXtsdb 1" << endl;
            if (offset == std::string::npos) {
                getDataFromXtsdb(oid);
                if (dataCount == 0) {
                    msg = "No data";
                    cout << "no 1" << endl;
                }
                return true;
            }
            while (offset != std::string::npos) {
                if (offset != 0) {
                    getDataFromXtsdb(strs.substr(0, offset));
                    //去掉拿掉的数据 以及 匹配到字段，继续寻找剩余数据
                    strs = strs.substr(offset, strs.size());
                    offset = strs.find(pattern);
                } else {
                    //src头就被匹配到，则去掉匹配头
                    strs = strs.substr(pattern.size(), strs.size());

                    //继续寻找剩余数据是否会被匹配到
                    offset = strs.find(pattern);
                    //若找不到，则将剩余数据推入数组
                    if (offset == std::string::npos && strs.size() > 0) {
                        getDataFromXtsdb(strs);
                    }
                }
            }
            if (dataCount == 0) {
                msg = "No data";
                cout << "no 2" << endl;
            }
            return true;
        }

        int XtsdApp::getStorageConfig(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg) {
            if (!m_InitFlag) {
                return UNKNOW_ERROR;
            }
            std::string resource_id;
            int ret = UNKNOW_ERROR;
            try {
                TConfigParam param;
                XtsdbGetConfig(param);
                resp_json.set("period", (int) param.iSpotMemoryTimeInterval / 60);
                resp_json.set("storage_time", (int) param.iMaxPersistenceTime / 30);
                m_period = (int)param.iSpotMemoryTimeInterval / 60;
                m_storage_time = param.iMaxPersistenceTime;
                std::string result = "";
                if (!ExecCmdWithResultOriginal("df", result)) {
                    resp_json.set("tf_volume", 0);
                    resp_json.set("use_volume", 0);
                    return SUCCESS_X;
                }
                std::vector<std::string> lineVtc;
                lineVtc = SplitString(result, "\n");
                for (std::string &lineStr : lineVtc) {
                    if (lineStr.find("/dev/mmcblk0p1") != std::string::npos) {
                        std::vector<std::string> strVtc;
                        strVtc = SplitString(lineStr, " ");
                        if (strVtc.size() >= 3) {
                            float tf_volume = atoi(strVtc[1].c_str());
                            tf_volume /= 1024;
                            uint64_t perDay = (m_storage_time * 24 * 60) / m_period;
                            uint64_t oneLen = xtsdHandle_->GetSpotCount() * 12;
                            uint64_t allLen = perDay * oneLen / (1024 * 1024);
                            float use_volume = allLen * 0.1f;//已压缩率为10%计算
                            resp_json.set("tf_volume", tf_volume);
                            resp_json.set("use_volume", use_volume);
                            resp_json.set("storage_switch", (int) param.bStorage);
                        } else {
                            resp_json.set("tf_volume", 0);
                            resp_json.set("use_volume", 0);
                            resp_json.set("storage_switch", 0);
                        }
                        return SUCCESS_X;
                    }
                }
                resp_json.set("tf_volume", 0);
                resp_json.set("use_volume", 0);
                return SUCCESS_X;
            } catch (...) {
                Errorf("getStorageConfig catch.");
            }
            return SUCCESS_X;
        }

        int XtsdApp::setStorageConfig(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
            if (!m_InitFlag) {
                return UNKNOW_ERROR;
            }
            int ret = UNKNOW_ERROR;
            try {
                if (req_json.get("period").isEmpty()) {
                    return PARAMS_ERROR;
                }
                std::string period = req_json.get("period").toString();

                if (req_json.get("storage_time").isEmpty()) {
                    return PARAMS_ERROR;
                }
                std::string storage_time = req_json.get("storage_time").toString();

                if (req_json.get("storage_switch").isEmpty()) {
                    return PARAMS_ERROR;
                }
                std::string storage_switch = req_json.get("storage_switch").toString();

                //判断是否插有TF卡
                std::string result = "";
                if (!ExecCmdWithResultOriginal("df", result)) {
                    return PARAMS_ERROR;
                }
                bool isTFCard = false;
                std::vector<std::string> lineVtc;
                lineVtc = SplitString(result, "\n");
                for (std::string &lineStr : lineVtc) {
                    if (lineStr.find("/dev/mmcblk0p1") != std::string::npos) {
                        isTFCard = true;
                    }
                }
                if (!isTFCard) {
                    Errorf("XtsdApp::setStorageConfig No TFCard");
                    return PARAMS_ERROR;
                }

                TConfigParam param;
                XtsdbGetConfig(param);
                param.sPersistenceDir = "/media/mmcblk0p1/xtsdb/";
                param.bStorage = atoi(storage_switch.c_str());
                param.iSpotMemoryTimeInterval = atoi(period.c_str()) * 60; // 60s
                param.iMaxSpotMemoryCount = 10;//10
                param.iMaxSearchTimeLength = 3;//3 day
                param.iMaxSearchPointCount = 50;//50测点
                param.iMaxPersistenceTime = atoi(storage_time.c_str()) * 30;//30天

                xtsdHandle_->SetPeriod(param.iSpotMemoryTimeInterval);
                if (!XtsdbSetConfig(param)) {
                    err_msg = "set_data error";
                    Errorf("setStorageConfig XtsdbSetConfig");
                    return PARAMS_ERROR;
                }
            } catch (...) {}
            return SUCCESS_X;
        }

        std::vector<std::string> XtsdApp::SplitString(const std::string &str, const std::string &pattern) {
            std::vector<std::string> resultVec;
            if (str.size() == 0) {
                return resultVec;
            }

            if (str.size() == 0) {
                return resultVec;
            }
            //方便截取最后一段数据
            std::string strs = str;

            size_t offset = strs.find(pattern);
            if (offset == string::npos) {
                return resultVec;
            }
            while (offset != string::npos) {
                //匹配到，则将位置之前的数据全部推入数组，如：src:123abc123，patten:abc，则将123推入数组
                if (offset != 0) {
                    std::string x = strs.substr(0, offset);
                    resultVec.push_back(x);

                    //去掉拿掉的数据 以及 匹配到字段，继续寻找剩余数据
                    strs = strs.substr(offset, strs.size());
                    offset = strs.find(pattern);
                } else {
                    //src头就被匹配到，则去掉匹配头
                    strs = strs.substr(pattern.size(), strs.size());

                    //继续寻找剩余数据是否会被匹配到
                    offset = strs.find(pattern);
                    //若找不到，则将剩余数据推入数组
                    if (offset == string::npos && strs.size() > 0) {
                        resultVec.push_back(strs);
                    }
                }
            }
            return resultVec;
        }

        //时间戳 转 标准时间格式
        void XtsdApp::unixTime2Str(int iTime, char strTime[]) {
            struct tm tm = *localtime((time_t *) &iTime);
            strftime(strTime, 29, "%Y-%m-%d %H:%M:%S", &tm);
        }

        //标准时间格式 转 时间戳
        time_t XtsdApp::strTime2unix(std::string timeStr) {
            struct tm tm;
            memset(&tm, 0, sizeof(tm));
            sscanf(timeStr.c_str(), "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
            tm.tm_year -= 1900;
            tm.tm_mon--;
            return mktime(&tm);
        }

        bool XtsdApp::ExecCmdWithResultOriginal(const std::string &cmd, std::string &result) {
            FILE *stream = NULL;
            stream = popen(cmd.c_str(), "r"); //以只读方式打开
            if (stream == NULL) { //判断是否打开失败
                return false;
            }

            char buffer[1024];
            memset(buffer, 0, sizeof(buffer));
            while (fgets(buffer, sizeof(buffer), stream) != NULL) { //循环读取
                result += buffer;
                memset(buffer, 0, sizeof(buffer));
            }

            pclose(stream);
            return true;
        }

        uint64_t XtsdApp::ToUint64_t(std::string &data) {
            uint64_t u64;
            std::istringstream iss(data);
            iss >> u64;
            return u64;
        }
    } //namespace xtsd
} //namespace xbrother