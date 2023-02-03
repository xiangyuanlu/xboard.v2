
#include "iec104board.h"

#include "log/log.h"

IEC104board::~IEC104board() {
  Info("~IEC104board Start ...");
  std::lock_guard<std::mutex> lock(mu);
  if (threadPool.size() == 0) {
    return;
  }
  for (auto iter = threadPool.begin(); iter != threadPool.end(); iter++) {
    Info("~IEC104board Thread {} exit ...", iter->first);
    iter->second->model->SetQuit(true);
    if (iter->second->threadId.joinable()) {
      iter->second->threadId.join();
    }
  }

  threadPool.clear();
}

void IEC104board::WorkThread(std::string name) {
  Info("IEC104board::WorkThread Start ... {}", name);

  auto modelThread = this->threadPool.at(name);
  while (true) {
    if (modelThread->model->NeedQuit()) {
      Info("IEC104board::WorkThread {} find exit signal ...", name);
      modelThread->model->UnInit();
      break;
    }
    modelThread->model->DoWork();
  }

  Info("IEC104board::WorkThread {} exited ...");
}

void IEC104board::AddModel(std::string name,
                           std::shared_ptr<IEC104model> model) {
  std::lock_guard<std::mutex> lock(mu);
  auto modelThread = std::make_shared<ModelThreadStruct>();
  modelThread->modelName = name;
  modelThread->model = model;
  modelThread->model->SetQuit(false);
  modelThread->threadId = std::thread(&IEC104board::WorkThread, this, name);
  this->threadPool[name] = modelThread;
}

void IEC104board::DeleteModel(std::string name) {
  std::lock_guard<std::mutex> lock(mu);
  auto modelThread = this->threadPool.at(name);
  modelThread->model->SetQuit(true);
  this->threadPool.erase(name);
}

std::shared_ptr<IEC104model> IEC104board::GetModel(std::string name) {
  std::lock_guard<std::mutex> lock(mu);
  auto modelThread = this->threadPool.at(name);
  return modelThread->model;
}

void IEC104board::StartCollect(std::string name) {
  std::lock_guard<std::mutex> lock(mu);
  auto modelThread = this->threadPool.at(name);
  if (modelThread != nullptr) {
    modelThread->model->SetQuit(false);
    modelThread->threadId = std::thread(&IEC104board::WorkThread, this, name);
    this->threadPool[name] = modelThread;
  }
}

void IEC104board::StopCollect(std::string name) {
  std::lock_guard<std::mutex> lock(mu);
  auto modelThread = this->threadPool.at(name);
  if (modelThread != nullptr) {
    modelThread->model->SetQuit(true);
    if (modelThread->threadId.joinable()) {
      modelThread->threadId.join();
    }
  }
}