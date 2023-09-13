#include "iec104_board.h"

int IEC104Board::testIedConnect() {
}

void IEC104Board::addReadSpot(int addr, std::shared_ptr<Spot> spotinfo) {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  readSpots[addr] = spotinfo;
}

void IEC104Board::addWriteSpot(std::string resourceID, std::shared_ptr<Spot> spotinfo) {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  writeSpots[resourceID] = spotinfo;
}

int IEC104Board::getDebugInfo(const std::string& debugId, std::string& result) {
  return -1;
}

void IEC104Board::addConnect(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                             std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  manager->addConnection(board, host, tcpPort, addr, parameters, appLayerParameters);
}

void IEC104Board::setManager(std::shared_ptr<ConnectionManager> iec104manager) {
  manager = iec104manager;
}

std::unordered_map<int, std::shared_ptr<Spot>>& IEC104Board::getReadSpots() {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  return readSpots;
}

std::unordered_map<std::string, std::shared_ptr<Spot>>& IEC104Board::getWriteSpots() {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  return writeSpots;
}

int IEC104Board::controlValue(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  return manager->controlValue(spot_id, value);
}

bool IEC104Board::testConnect() {
  return manager->tesetConnect();
}