#include "spot_build.h"

#include <absl/strings/numbers.h>

#include <tuple>

using namespace std;
using namespace xbrother;

int SpotBuilderHelper::BuildSpot(const Board &board,
                                 std::vector<std::string> &property,
                                 std::unordered_map<std::string, int> &readH,
                                 std::shared_ptr<Spot> spot) {
  auto getValue = [&](const string &labelName, string &value) {
    try {
      auto index = readH.at(labelName);
      if (index < property.size()) {
        value = property[index];
        return true;
      }
      return false;
    } catch (std::out_of_range) {
      return false;
    }
  };

  std::string idTxt = "";
  auto result = getValue(label::Label_ID, idTxt);
  int idVal = 0;
  if (absl::SimpleAtoi(idTxt, &idVal) == false) {
    idVal = 0;
  }
  spot->id = idVal;  //  测点序号

  std::string resourceID;
  getValue(label::Label_StandardID, resourceID);
  getValue(label::Label_SPointName, spot->name);
  // spot->resource_id = board.board_info_->resource_id + "_" + resourceID;
  spot->resource_id = board.board_info_->resource_id + "_" + idTxt;
  std::string valueType = "";
  result = getValue(label::Label_DataType, valueType);
  if (valueType == "int") {
    spot->spot_type = XbrotherSpotType::SDigit;
  } else if (valueType == "float") {
    spot->spot_type = XbrotherSpotType::SAnalog;
  } else {
    spot->spot_type = XbrotherSpotType::SAnalog;
  }
  std::string spotType = "";
  result = getValue(label::Label_SpotType, spotType);
  if (spotType == "设置点") {
    spot->spot_type = XbrotherSpotType::SConfig;
  }

  if (valueType == "int") {
    spot->value_type = XbrotherValueType::VInt;
  } else if (valueType == "float") {
    spot->value_type = XbrotherValueType::VFloat;
  } else {
    spot->value_type = XbrotherValueType::VString;
  }

  spot->isDisplay = true;
  string isDisplay = "";
  getValue(label::Label_IsShow, isDisplay);
  if (isDisplay != "") {
    spot->isDisplay = atoi(isDisplay.c_str());
  }

  return 0;
}
