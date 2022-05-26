//
// Created by a on 2022/4/17.
//

#ifndef LIBIEC61850_IEC61850MODEL_H
#define LIBIEC61850_IEC61850MODEL_H


#include "iec61850_client.h"
#include "iec61850reportpool.h"
#include "hal_thread.h"
#include <map>
#include <string>
#include <memory>
#include "iec61850connection.h"
#include "iec61850filecontrollor.h"
#include "../iec61850_agent.h"
#include "iec61850controllor.h"


class iec61850model{
public:
    std::shared_ptr<Board> board;
    std::string instance;
    iec61850reportpool reportpool; // 报告业务
    iec61850filecontrollor filecontrollor; // 文件业务
    iec61850controller controller; // 控制业务
    iec61850connection conn; // 这个conn放在最下面，应最先被析构

    // 模型构建
    iec61850model(std::string& id, std::shared_ptr<Board>& board);

    // 连接
    IedClientError Connect(std::string& ip1, std::string& ip2, int port);
    IedConnection GetConnection();
    void Close();

    // 在线召模型（被弃用！）
    // std::vector<Spot*> CallModel();

};





#endif //LIBIEC61850_IEC61850MODEL_H
