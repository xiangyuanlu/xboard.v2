#pragma once
#include <memory>
#include <string>
#include <vector>

#include "104informationObject.h"
#include "iec60870_common.h"

// const int sizeOfTypeId = 1;      /* size of the type id (default = 1 - don't change) */
// const int sizeOfVSQ = 1;         /* don't change */
// const int sizeOfCOT = 2;         /* size of COT (1/2 - default = 2 -> COT includes OA) */
// const int originatorAddress = 0; /* originator address (OA) to use (0-255) */
// const int sizeOfCA = 2;          /* size of common address (CA) of ASDU (1/2 - default = 2) */
// const int sizeOfIOA = 3;         /* size of information object address (IOA) (1/2/3 - default = 3) */
// const int maxSizeOfASDU = 249;

class IEC104ASDU {
 public:
  IEC104ASDU();
  IEC104ASDU(std::shared_ptr<CS101_AppLayerParameters> param, uint8_t* msg, int msgLength);
  IEC104ASDU(std::shared_ptr<CS101_AppLayerParameters> param, bool isSequence, CS101_CauseOfTransmission cot, int oa, int ca,
             bool isTest, bool isNegative);
  std::vector<uint8_t>& getAsdu();
  std::vector<uint8_t>& getPayload();
  int getPayloadSize();
  int getFirstIOA();
  bool addInformationObject(const InformationObject& io);
  void removeAllElements();
  bool isTest();
  void setTest(bool value);
  bool isNegative();
  void setNegative(bool value);
  bool isSequence();
  void setSequence(bool value);
  int getOriginatorAddress();
  CS101_CauseOfTransmission getCOT();
  void setCOT(CS101_CauseOfTransmission value);
  int getCommonAddress();
  void setCommonAddress(int ca);
  IEC60870_5_TypeID getTypeID();
  void setTypeID(IEC60870_5_TypeID typeId);
  int getNumberOfElements();
  void setNumberOfElements(int number);
  std::shared_ptr<InformationObject> getElement(int index);

  std::shared_ptr<IEC104ASDU> static creatFromBuffer(std::shared_ptr<CS101_AppLayerParameters> param, uint8_t* msg, int msgLength);

 private:
  std::vector<uint8_t> asdu;
  int asduHeaderLength;
  std::vector<uint8_t> payload;
  int payloadSize;
  std::shared_ptr<CS101_AppLayerParameters> parameters;
};
std::string TypeIDToString(TypeID self);
