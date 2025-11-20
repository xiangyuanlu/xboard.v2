//
// Created by chenjiachuan on 2019/8/1.
//
#include "simple_event_base.h"

namespace  handy{
    SimpleEvents::SimpleEvents():
            poller_(createPoller()){
    }
    void SimpleEvents::loop() {
       loop_once(10000);
    }
    SimpleEvents::~SimpleEvents() {
        delete poller_;
    }
}

