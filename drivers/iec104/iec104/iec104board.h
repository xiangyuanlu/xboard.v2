
#ifndef IEC104_IEC104BOARD_H
#define IEC104_IEC104BOARD_H

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "iec104model.h"

class IEC104board {
  struct ModelThreadStruct {
    std::string modelName;
    std::shared_ptr<IEC104model> model;
    std::thread threadId;
  };

 private:
  IEC104board() {}
  ~IEC104board();

  std::mutex mu;
  std::map<std::string, std::shared_ptr<ModelThreadStruct>> threadPool;

 public:
  static IEC104board* Instance() {
    static IEC104board iec104board;
    return &iec104board;
  }

  void AddModel(std::string name, std::shared_ptr<IEC104model> model);
  std::shared_ptr<IEC104model> GetModel(std::string name);
  void DeleteModel(std::string model);
  void StartCollect(std::string name);
  void StopCollect(std::string name);

  void WorkThread(std::string name);
};

#endif  // IEC104_IEC104BOARD_H
