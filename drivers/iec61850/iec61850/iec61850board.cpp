//
// Created by QT-20210609 on 2022/4/19.
//

#include "iec61850board.h"

iec61850board::~iec61850board() {
    modelPool.clear();
}

void iec61850board::AddModel(std::string& name, iec61850model *model) {
    this->modelPool[name] = std::unique_ptr<iec61850model>(model); // 移动过去
}

void iec61850board::DeleteModel(std::string& name) {
    this->modelPool.erase(name);
}

void iec61850board::GIALL() {
    std::cout<<"board GI all"<<std::endl;
    for(auto iter = modelPool.begin(); iter != modelPool.end(); iter++){
        iter->second->reportpool.GIALL();
    }
}
