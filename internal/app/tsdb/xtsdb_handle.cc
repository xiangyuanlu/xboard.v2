#include <sstream>
#include "Poco/JSON/Parser.h"
#include "lib/log/log.h"
#include "xtsdb_handle.h"

namespace xbrother {
    namespace xtsd {
        XtsdHandle::XtsdHandle() {
            m_period = 60;
        }

        XtsdHandle::~XtsdHandle() {
        }

        bool XtsdHandle::PublishData(const publisher::IBoardInfo *board, const std::vector <std::shared_ptr<publisher::ISpotInfo>> &spots) {
            std::list<TDataUnit> dataList;
            std::map<std::string, uint64_t>::iterator iter;
            for (auto &item : spots) {
                TDataUnit data;
                data.sPointId = item->GetResource();
                data.iTstamp = (uint64_t)item->GetTimestamp();
                iter = m_spotMap.find(data.sPointId);
                if (iter != m_spotMap.end() && data.iTstamp - iter->second < m_period) {
                    continue;
                }
                std::string valueStr = item->GetValue();
                data.val_.floatVal = ToFloat(valueStr);
                dataList.push_back(data);
                m_spotMap[data.sPointId] = data.iTstamp;
            }
            if (dataList.size() > 0) {
                XtsdbAddData(dataList);
            }
            return true;
        }

        float XtsdHandle::ToFloat(std::string &data) {
            float f;
            std::istringstream iss(data);
            iss >> f;
            return f;
        }

        int XtsdHandle::GetSpotCount() {
            return m_spotMap.size();
        }

        void XtsdHandle::SetPeriod(int period) {
            m_period = period;
        }
    } //xtsd
} //xbrother
