//
// Created by chenjiachuan on 2019/8/1.
//

#ifndef HANDY_SIMPLE_EVENT_BASE_H
#define HANDY_SIMPLE_EVENT_BASE_H

#include "event_base.h"

namespace handy {
    struct SimpleEvents :public EventBase{
    public:
        virtual EventBase* allocBase() { return this; }
        PollerBase *poller_;
        SimpleEvents();
        ~SimpleEvents();
        void loop();
        void loop_once(int waitMs) {
            poller_->loop_once(waitMs);
        }
    };
}
#endif //HANDY_SIMPLE_EVENT_BASE_H

