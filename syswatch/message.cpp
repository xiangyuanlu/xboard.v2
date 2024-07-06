//
// Created by chenjiachuan on 2019/8/16.
//
#include "message.h"

#include <iostream>
#include <memory>

#include "handy/codec.h"
#include "process.h"
#include <spdlog/spdlog.h>

using namespace handy;
using namespace std;

const string STATUS = "status";    //进程状态
const string STOP = "stop";        //进程停止
const string RESTART = "restart";  //重启
const string START = "start";
const string RELOAD = "reload";
const string SETLEVEL = "setlevel";  // 设置日志级别，便于调试

TimerId message::addTask(int64_t milli, const Task &task, int64_t interval) {
  return base_.runAt(milli, task, interval);
}

void message::startServer() {
  server_ = TcpServer::startServer(&base_, "127.0.0.1", 4800);
  if (!server_) return;
  static LengthCodec code;
  server_->onConnMsg(&code, [this](const TcpConnPtr &conn, Slice msg) {
    serverProMessage(conn, msg);
  });
  base_.loop();
}

bool message::startClient() {
  client_ = TcpConn::createConnection(&base_, "127.0.0.1", 4800);
  switch (client_->getState()) {
    case handy::TcpConn::Invalid:
    case handy::TcpConn::Closed:
    case handy::TcpConn::Failed:
      return false;
  }
  static LengthCodec code;
  client_->onMsg(&code, [this](const TcpConnPtr &conn, Slice msg) {
    clientProMessage(conn, msg);
  });
  return true;
}

void message::serverProMessage(const handy::TcpConnPtr &conn, Slice msg) {
  // step1解析命令
  // stop消息格式：stop [all xboard]
  // restart消息格式：restart [all xborad]
  // status消息格式:status [all xborad]
  string resutMsg;
  auto params = msg.split(' ');
  SPDLOG_INFO("service recv message:%s",msg.toString().c_str());
  auto smsg = msg.toString();
  if (smsg.find(STATUS) != string::npos) {
    resutMsg = processes::status(params[1].toString());
  } else if (smsg.find(STOP) != string::npos) {
    resutMsg = processes::stopStore(params[1].toString());
  } else if (smsg.find(RESTART) != string::npos) {
    resutMsg = processes::stopStore(params[1].toString());
    LengthCodec codec1;
    codec1.encode(Slice(resutMsg), conn->getOutput());
    conn->sendOutput();
    vector<string> procNames;
    processes::waitAll(procNames);
    resutMsg = processes::start(params[1].toString());
  } else if (smsg.find(START) != string::npos) {
    resutMsg = processes::start(params[1].toString());
  } else if (smsg.find(RELOAD) != string::npos) {  //重新加载配置文件
    resutMsg = processes::reload();
  } else if (smsg.find(SETLEVEL) != string::npos) {  //设置日志级别
    resutMsg = processes::setLevel(params[1].toString());
  }
  LengthCodec codec;
  codec.encode(Slice(resutMsg), conn->getOutput());
  conn->sendOutput();
}
void message::clientProMessage(const handy::TcpConnPtr &conn,
                               handy::Slice msg) {
  //直接把获取输出到终端
  std::cout << std::endl;
  std::cout << std::endl;
  std::cout << "################################### PROCESS INFO "
               "#################################"
            << std::endl;
  std::cout << std::endl;
  std::cout << msg.toString();
}
