#include "iec104board.h"

int IEC104Board::testIedConnect() {
}

void IEC104Board::addReadSpot(int addr, std::shared_ptr<Spot> spotinfo) {
  readSpots[addr] = spotinfo;
}

void IEC104Board::addWriteSpot(int addr, std::shared_ptr<Spot> spotinfo) {
  writeSpots[addr] = spotinfo;
}

int IEC104Board::getDebugInfo(const std::string& debugId, std::string& result) {
}

void IEC104Board::addConnect(std::shared_ptr<Board> board, const std::string& host, int tcpPort,
                             std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  manager->addConnection(board, host, tcpPort, parameters, appLayerParameters);
}

void IEC104Board::setManager(std::shared_ptr<ConnectionManager> iec104manager) {
  manager = iec104manager;
}

std::unordered_map<int, std::shared_ptr<Spot>>& IEC104Board::getReadSpots() {
  return readSpots;
}

std::unordered_map<int, std::shared_ptr<Spot>>& IEC104Board::getWriteSpots() {
  return writeSpots;
}