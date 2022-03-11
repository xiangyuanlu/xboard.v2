//
// Created by chenjiachuan on 2019/8/16.
//

#ifndef XBOARD_EVENT_H
#define XBOARD_EVENT_H

#include "handy/conn.h"
#include "handy/event_base.h"
#include "handy/slice.h"
#include "handy/threads.h"
#include "handy/slice.h"
struct message{
    handy::TimerId addTask(int64_t milli,const handy::Task& task,int64_t interval=0);
    void startServer();
    void stopServer();
    bool startClient();
    void stop(){
        if(!base_.exited()) base_.exit();
        if(client_) client_->close();
    }
    void sendRequest(std::string name){
        client_->sendMsg(handy::Slice(name));
    }
    handy::EventBase &getBase(){return base_;}
private:
    //处理收到的请求
    void serverProMessage(const handy::TcpConnPtr& conn,handy::Slice msg);
    void clientProMessage(const handy::TcpConnPtr &conn,handy::Slice msg);
    handy::EventBase base_;
    handy::TcpServerPtr server_;
    handy::TcpConnPtr client_;
};
extern  message * msgPtr;
#endif //XBOARD_EVENT_H
