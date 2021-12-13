#pragma once

#include <unordered_map>
#include <thread>

#include "pkg/publisher/publisher.h"
#include "xtsdb_api.h"

namespace xbrother {
    namespace xboard {

        class XtsdHandle : public xbrother::publisher::IPublisher {
        public:
            XtsdHandle();

            ~XtsdHandle() override;

            bool PublishData(const publisher::IBoardInfo *board, const std::vector<std::shared_ptr<publisher::ISpotInfo>> &spots) override;

            int GetSpotCount();
            void SetPeriod(int period);
        private:
            float ToFloat(std::string &data);

            std::string confPath_;
            std::map<std::string, uint64_t> m_spotMap;
            int m_period;

        };

    } //xtsd
} //xbrother
