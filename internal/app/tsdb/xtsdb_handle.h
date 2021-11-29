//
// Created by wuzhixi on 2020/6/8.
//

#ifndef INTEGRATOR_XSTD_HANDLE_H
#define INTEGRATOR_XSTD_HANDLE_H
#include <unordered_map>
#include <thread>

#include "Poco/JSON/Object.h"
#include "lib/types/publisher.h"
#include "xtsdb_api.h"

namespace xbrother {
    namespace xtsd {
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
#endif //INTEGRATOR_XSTD_HANDLE_H
