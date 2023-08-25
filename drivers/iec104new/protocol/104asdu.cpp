#include "104asdu.h"

#include <memory>

IEC104ASDU::IEC104ASDU(std::shared_ptr<CS101_AppLayerParameters> param, bool isSequence, CS101_CauseOfTransmission cot, int oa, int ca,
                       bool isTest, bool isNegative) {
  //类型标识+限定符+原因+设备公共地址，1+1+2+2
  asduHeaderLength = 2 + param->sizeOfCOT + param->sizeOfCA;

  asdu[0] = (uint8_t)0;

  if (isSequence)
    asdu[1] = 0x80;
  else
    asdu[1] = 0;

  asdu[2] = (uint8_t)(cot & 0x3f);

  if (isTest)
    asdu[2] |= 0x80;

  if (isNegative)
    asdu[2] |= 0x40;

  int caIndex;

  if (param->sizeOfCOT > 1) {
    asdu[3] = (uint8_t)oa;
    caIndex = 4;
  } else
    caIndex = 3;

  asdu[caIndex] = ca % 0x100;

  if (param->sizeOfCA > 1)
    asdu[caIndex + 1] = ca / 0x100;

  payload.assign(asdu.begin() + asduHeaderLength, asdu.end());
  payloadSize = 0;
  parameters = param;
}
IEC104ASDU::IEC104ASDU() {}
IEC104ASDU::IEC104ASDU(std::shared_ptr<CS101_AppLayerParameters> param, uint8_t* msg, int msgLength) {
  asduHeaderLength = 2 + param->sizeOfCOT + param->sizeOfCA;

  asdu = std::vector<uint8_t>(msg, msg + msgLength);

  payload.assign(asdu.begin() + asduHeaderLength, asdu.end());
  payloadSize = msgLength - asduHeaderLength;
  parameters = param;
}

std::vector<uint8_t> IEC104ASDU::getPayload() {
  return payload;
}

int IEC104ASDU::getPayloadSize() {
  return payloadSize;
}

int IEC104ASDU::getFirstIOA() {
  int startIndex = asduHeaderLength;

  int ioa = asdu[startIndex];

  if (parameters->sizeOfIOA > 1)
    ioa += (asdu[startIndex + 1] * 0x100);

  if (parameters->sizeOfIOA > 2)
    ioa += (asdu[startIndex + 2] * 0x10000);

  return ioa;
}

bool IEC104ASDU::addInformationObject(const InformationObject& io) {
  bool encoded = false;
  int numberOfElements = getNumberOfElements();

  // //本asdu没有数据
  // if (numberOfElements == 0) {
  //   asdu[0] = (uint8_t)io.type;
  //   encoded = InformationObject_encode(io, (Frame)&asduFrame, self->parameters, false);
  //   encoded =
  // } else if (numberOfElements < 0x7f) {
  //   /* Check if type of information object is matching ASDU type */

  //   if (self->asdu[0] == (uint8_t)InformationObject_getType(io)) {
  //     if (CS101_ASDU_isSequence(self)) {
  //       /* check that new information object has correct IOA */
  //       if (InformationObject_getObjectAddress(io) == (getFirstIOA(self) + CS101_ASDU_getNumberOfElements(self)))
  //         encoded = InformationObject_encode(io, (Frame)&asduFrame, self->parameters, true);
  //       else
  //         encoded = false;
  //     } else {
  //       encoded = InformationObject_encode(io, (Frame)&asduFrame, self->parameters, false);
  //       ;
  //     }
  //   }
  // }

  // if (encoded)
  //   self->asdu[1]++; /* increase number of elements in VSQ */

  return false;
}

void IEC104ASDU::removeAllElements() {
  asdu.resize(1, 0);
  asdu[1] = (asdu[1] & 0x80);
  payloadSize = 0;
  payload.clear();
}

bool IEC104ASDU::isTest() {
  if ((asdu[2] & 0x80) == 0x80)
    return true;
  else
    return false;
}

void IEC104ASDU::setTest(bool value) {
  if (value)
    asdu[2] |= 0x80;
  else
    asdu[2] &= ~(0x80);
}

bool IEC104ASDU::isNegative() {
  if ((asdu[2] & 0x40) == 0x40)
    return true;
  else
    return false;
}

void IEC104ASDU::setNegative(bool value) {
  if (value)
    asdu[2] |= 0x40;
  else
    asdu[2] &= ~(0x40);
}

bool IEC104ASDU::isSequence() {
  if ((asdu[1] & 0x80) != 0)
    return true;
  else
    return false;
}

void IEC104ASDU::setSequence(bool value) {
  if (value)
    asdu[1] |= 0x80;
  else
    asdu[1] &= 0x7f;
}

int IEC104ASDU::getOriginatorAddress() {
  if (parameters->sizeOfCOT < 2)
    return -1;
  else
    return (int)asdu[3];
}

CS101_CauseOfTransmission IEC104ASDU::getCOT() {
  return (CS101_CauseOfTransmission)(asdu[2] & 0x3f);
}

void IEC104ASDU::setCOT(CS101_CauseOfTransmission value) {
  uint8_t cot = asdu[2] & 0xc0;
  cot += ((int)value) & 0x3f;

  asdu[2] = cot;
}

int IEC104ASDU::getCommonAddress() {
  int caIndex = 2 + parameters->sizeOfCOT;

  int ca = asdu[caIndex];

  if (parameters->sizeOfCA > 1)
    ca += (asdu[caIndex + 1] * 0x100);

  return ca;
}

void IEC104ASDU::setCommonAddress(int ca) {
  int caIndex = 2 + parameters->sizeOfCOT;

  int setCa = ca;

  /* Check if CA is in range and adjust if not */
  if (ca < 0)
    setCa = 0;
  else {
    if (parameters->sizeOfCA == 1) {
      if (ca > 255)
        setCa = 255;
    } else if (parameters->sizeOfCA > 1) {
      if (ca > 65535)
        setCa = 65535;
    }
  }

  if (parameters->sizeOfCA == 1) {
    asdu[caIndex] = (uint8_t)setCa;
  } else {
    asdu[caIndex] = (uint8_t)(setCa % 0x100);
    asdu[caIndex + 1] = (uint8_t)(setCa / 0x100);
  }
}
IEC60870_5_TypeID IEC104ASDU::getTypeID() {
  return (TypeID)(asdu[0]);
}

void IEC104ASDU::setTypeID(IEC60870_5_TypeID typeId) {
  asdu[0] = (uint8_t)typeId;
}

int IEC104ASDU::getNumberOfElements() {
  return (asdu[1] & 0x7f);
}

void IEC104ASDU::setNumberOfElements(int number) {
  asdu[1] &= 0x80;
  asdu[1] |= ((uint8_t)number) & 0x7f;
}

std::shared_ptr<InformationObject> IEC104ASDU::getElement(int index) {
  std::shared_ptr<InformationObject> result = nullptr;
  int valueSize = 0;
  switch (getTypeID()) {
    case M_SP_NA_1: {
      valueSize = 1;
      if (isSequence()) {
        result = SinglePoint::creatSinglePoint(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = SinglePoint::creatSinglePoint(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_DP_NA_1: {
      valueSize = 1;
      if (isSequence()) {
        result = DoublePoint::creatDoublePoint(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = DoublePoint::creatDoublePoint(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ST_NA_1: {
      valueSize = 2;
      if (isSequence()) {
        result = StepPositionInformation::creatStepPosition(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = StepPositionInformation::creatStepPosition(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_BO_NA_1: {
      valueSize = 5;
      if (isSequence()) {
        result = StepPositionInformation::creatStepPosition(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = StepPositionInformation::creatStepPosition(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_PS_NA_1: {
      valueSize = 5;
      if (isSequence()) {
        result = PackedSinglePointWithSCD::creatPackedSinglePointWithSCD(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = PackedSinglePointWithSCD::creatPackedSinglePointWithSCD(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_SP_TB_1: {
      valueSize = 8;
      if (isSequence()) {
        result = SinglePointWithCP56Time2a::creatSinglePointWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = SinglePointWithCP56Time2a::creatSinglePointWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_DP_TB_1: {
      valueSize = 8;
      if (isSequence()) {
        result = DoublePointWithCP56Time2a::creatDoublePointWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = DoublePointWithCP56Time2a::creatDoublePointWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_NA_1: {
      valueSize = 3;
      if (isSequence()) {
        result = MeasuredValueNormailized::creatMeasuredValueNormailized(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueNormailized::creatMeasuredValueNormailized(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_NB_1: {
      valueSize = 3;
      if (isSequence()) {
        result = MeasuredValueScaled::creatMeasuredValueScaled(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueScaled::creatMeasuredValueScaled(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_NC_1: {
      valueSize = 5;
      if (isSequence()) {
        result = MeasuredValueShort::creatMeasuredValueShort(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueShort::creatMeasuredValueShort(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_ND_1: {
      valueSize = 2;
      if (isSequence()) {
        result = MeasuredValueNormailizedWithoutQuality::creatMeasuredValueNormailizedWithoutQuality(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueNormailizedWithoutQuality::creatMeasuredValueNormailizedWithoutQuality(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ST_TB_1: {
      valueSize = 9;
      if (isSequence()) {
        result = StepPositionWithCP56Time2a::creatStepPositionWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = StepPositionWithCP56Time2a::creatStepPositionWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_BO_TB_1: {
      valueSize = 12;
      if (isSequence()) {
        result = BitString32WithCP56Time2a::creatBitString32WithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = BitString32WithCP56Time2a::creatBitString32WithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_TD_1: {
      valueSize = 10;
      if (isSequence()) {
        result = MeasuredValueNormailizedWithCP56Time2a::creatMeasuredValueNormailizedWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueNormailizedWithCP56Time2a::creatMeasuredValueNormailizedWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_TE_1: {
      valueSize = 10;
      if (isSequence()) {
        result = MeasuredValueScaledWithCP56Time2a::creatMeasuredValueScaledWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueScaledWithCP56Time2a::creatMeasuredValueScaledWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_ME_TF_1: {
      valueSize = 12;
      if (isSequence()) {
        result = MeasuredValueShortWithCP52Time2a::creatMeasuredValueShortWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = MeasuredValueShortWithCP52Time2a::creatMeasuredValueShortWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_EP_TD_1: {
      valueSize = 10;
      if (isSequence()) {
        result = EventOfProtectionEquipmentWithCP52Time2a::creatEventOfProtectionEquipmentWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = EventOfProtectionEquipmentWithCP52Time2a::creatEventOfProtectionEquipmentWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_EP_TE_1: {
      valueSize = 11;
      if (isSequence()) {
        result = PackedEventOfProtectionEquipmentWithCP52Time2a::creatPackedEventOfProtectionEquipmentWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = PackedEventOfProtectionEquipmentWithCP52Time2a::creatPackedEventOfProtectionEquipmentWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_EP_TF_1: {
      valueSize = 11;
      if (isSequence()) {
        result = PackedOutputCircuitInfoWithCP52Time2a::creatPackedOutputCircuitInfoWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = PackedOutputCircuitInfoWithCP52Time2a::creatPackedOutputCircuitInfoWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_IT_NA_1: {
      valueSize = 5;
      if (isSequence()) {
        result = IntegratedTotals::creatIntegratedTotals(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = IntegratedTotals::creatIntegratedTotals(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case M_IT_TB_1: {
      valueSize = 12;
      if (isSequence()) {
        result = IntegratedTotalsWithCP56Time2a::creatIntegratedTotalsWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), true);
        //连续数据在构造外部设置数据地址
        result->addr = getFirstIOA() + index;
      } else {
        result = IntegratedTotalsWithCP56Time2a::creatIntegratedTotalsWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize), false);
      }
    } break;

    case C_SC_NA_1: {
      valueSize = parameters->sizeOfIOA + 1;

      result = SingleCommand::creatSingleCommand(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;
    case C_DC_NA_1: {
      valueSize = parameters->sizeOfIOA + 1;

      result = DoubleCommand::creatDoubleCommand(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SC_TA_1: {
      valueSize = parameters->sizeOfIOA + 8;

      result = SingleCommandWithCP52Time2a::creatSingleCommandWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_DC_TA_1: {
      valueSize = parameters->sizeOfIOA + 8;

      result = DoubleCommandWithCP52Time2a::creatDoubleCommandWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_RC_NA_1: {
      valueSize = parameters->sizeOfIOA + 1;

      result = StepCommand::creatStepCommand(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_RC_TA_1: {
      valueSize = parameters->sizeOfIOA + 8;

      result = StepCommandWithCP52Time2a::creatStepCommandWithCP52Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_NA_1: {
      valueSize = parameters->sizeOfIOA + 3;

      result = SetpointCommandNormalized::creatSetpointCommandNormalized(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_NB_1: {
      valueSize = parameters->sizeOfIOA + 3;

      result = SetpointCommandScaled::creatSetpointCommandScaled(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_NC_1: {
      valueSize = parameters->sizeOfIOA + 5;

      result = SetpointCommandShort::creatSetpointCommandShort(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_BO_NA_1: {
      valueSize = parameters->sizeOfIOA + 4;

      result = Bitstring32Command::creatBitstring32Command(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_TA_1: {
      valueSize = parameters->sizeOfIOA + 10;

      result = SetpointCommandNormalizedWithCP56Time2a::creatSetpointCommandNormalizedWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_TB_1: {
      valueSize = parameters->sizeOfIOA + 10;

      result = SetpointCommandScaledWithCP56Time2a::creatSetpointCommandScaledWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_SE_TC_1: {
      valueSize = parameters->sizeOfIOA + 12;

      result = SetpointCommandShortWithCP56Time2a::creatSetpointCommandShortWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    case C_BO_TA_1: {
      valueSize = parameters->sizeOfIOA + 11;

      result = Bitstring32CommandWithCP56Time2a::creatBitstring32CommandWithCP56Time2a(*parameters, payload, payloadSize, parameters->sizeOfIOA + (index * valueSize));

    } break;

    default:
      break;
  }
  return result;
}

std::shared_ptr<IEC104ASDU> IEC104ASDU::creatFromBuffer(std::shared_ptr<CS101_AppLayerParameters> param, uint8_t* msg, int msgLength) {
  int asduHeaderLength = 2 + param->sizeOfCOT + param->sizeOfCA;

  if (msgLength < asduHeaderLength)
    return nullptr;
  auto ptr = std::make_shared<IEC104ASDU>(param, msg, msgLength);
  return ptr;
}