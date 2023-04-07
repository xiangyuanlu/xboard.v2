#include "iec61850_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <cstring>
#include <iostream>
#include <memory>
#include <string_view>

#include "log/log.h"
#include "protocol/iec61850_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

IEC61850CommandBuilder::IEC61850CommandBuilder() {
  typeMap["bool"] = 1;
  typeMap["int"] = 2;
  typeMap["int64"] = 3;
  typeMap["float"] = 4;
  typeMap["float64"] = 5;
  typeMap["string"] = 6;
  typeMap["vstring"] = 7;
  typeMap["bstring"] = 8;
  typeMap["bit_string"] = 8;
};

IEC61850CommandBuilder::~IEC61850CommandBuilder() {
  typeMap.clear();
}

// 被下面那个调用
bool IEC61850CommandBuilder::buildBoardBaseInfo(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;

  return true;
}

ValueType IEC61850CommandBuilder::getValueTypeFromStr(const std::string& valueType) {
  switch (typeMap[valueType]) {
    case 0:
      return ValueType::unKnownType;
      break;
    case 1:
      return ValueType::boolType;
      break;
    case 2:
      return ValueType::intType;
      break;
    case 3:
      return ValueType::int64Type;
      break;
    case 4:
      return ValueType::floatType;
      break;
    case 5:
      return ValueType::float64Type;
      break;
    case 6:
      return ValueType::stringType;
      break;
    case 7:
      return ValueType::vstringType;
      break;
    case 8:
      return ValueType::bstringType;
      break;

    default:
      return ValueType::unKnownType;
      break;
  }
}

// 从文件读取测点表
int IEC61850CommandBuilder::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);

  //读测点
  for (uint i = 0; i < templateinfo->readSpot_.size(); i++) {
    const char* Label_da = "DA";
    std::string da_flag =
        templateinfo->GetReadSpotPropertyValue(i, Label_da);  // 取出da判断标志
    //判断遥测量是否到DA
    if (!da_flag.empty() && da_flag == "1") {
      loadDA(i, templateinfo, board, iec61850_board);
    } else {
      std::shared_ptr<Spot> spot(new iec61850ReadSpot);
      SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i],
                                   templateinfo->readH_,
                                   spot);  //这里取出spot id

      std::string valueType = templateinfo->GetReadSpotPropertyValue(
          i, label::Lable_ValueType);  // 值类型

      const char* Label_REF = "reference";  //
      std::string ref =
          templateinfo->GetReadSpotPropertyValue(i, Label_REF);  // 取出ref
      if (ref.empty()) {
        continue;
      }

      //取出name
      const char* Label_NAME = "标准测点名称";  //
      std::string spotName =
          templateinfo->GetReadSpotPropertyValue(i, Label_NAME);  // 取出ref

      constexpr static const char* Label_VALUE_INDEX = "解析层次";
      std::string value_index_str = templateinfo->GetReadSpotPropertyValue(
          i, Label_VALUE_INDEX);  // 取出ref
      std::vector<std::string> value_index;
      if (value_index_str != "") {
        value_index = absl::StrSplit(value_index_str, '_');  //按_分割
      }
      auto spotinfo = std::static_pointer_cast<iec61850ReadSpot>(spot);
      spotinfo->valueType = getValueTypeFromStr(valueType);
      spotinfo->valueIndex.insert(spotinfo->valueIndex.end(),
                                  value_index.begin(), value_index.end());

      constexpr static const char* Label_TIME_INDEX = "时间解析层次";
      std::string value_index_timestr = templateinfo->GetReadSpotPropertyValue(
          i, Label_TIME_INDEX);  // 取出ref
      std::vector<std::string> value_time_index;
      if (value_index_timestr != "") {
        value_time_index = absl::StrSplit(value_index_timestr, '_');  //按_分割
      }
      spotinfo->timestampIndex.insert(spotinfo->timestampIndex.end(),
                                      value_time_index.begin(),
                                      value_time_index.end());

      constexpr static const char* Label_QUALITY_INDEX = "品质解析层次";
      std::string value_index_quality_str =
          templateinfo->GetReadSpotPropertyValue(
              i, Label_QUALITY_INDEX);  // 取出ref
      std::vector<std::string> value_quality_index;
      if (value_index_quality_str != "") {
        value_quality_index =
            absl::StrSplit(value_index_quality_str, '_');  //按_分割
      }
      //取出rptID
      std::string rptID = templateinfo->GetReadSpotPropertyValue(i, "rptID");

      spotinfo->qualityIndex.insert(spotinfo->qualityIndex.end(),
                                    value_quality_index.begin(),
                                    value_quality_index.end());

      spotinfo->ref = ref;
      spotinfo->name = spotName;
      spotinfo->rptID = rptID;

      iec61850_board->installReportMap(ref, spotinfo);
      // iec61850_board->installSpotInfoMap(spot->resource_id, spotinfo);

      board->spotByIdx_[spot->id] = spot;
    }
  }

  for (uint i = 0; i < templateinfo->writeSpot_.size(); i++) {
    const char* control_spot_type = "控点类型";
    std::string controlSpotType =
        templateinfo->GetWriteSpotPropertyValue(i, control_spot_type);
    if (controlSpotType.empty()) {
      continue;
    }

    auto writeCmd =
        std::make_shared<IEC61850Command>(CommandType::WriteCommand);
    writeCmd->board_ = board;

    std::shared_ptr<Spot> spot(new iec61850WriteSpot);
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i],
                                 templateinfo->writeH_,
                                 spot);  //这里取出spot id

    std::string valueType = templateinfo->GetWriteSpotPropertyValue(
        i, label::Lable_ValueType);  // 值类型

    const char* Label_REF = "reference";
    std::string ref =
        templateinfo->GetWriteSpotPropertyValue(i, Label_REF);  // 取出ref

    if (controlSpotType == "select") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是select" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->select(ref, invalue);
      };
    } else if (controlSpotType == "operater") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是operater" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->operate(ref, invalue);
      };
    } else if (controlSpotType == "cancel") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是cancel" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->cancel(ref);
      };
    } else if (controlSpotType == "writer") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是writer" << std::endl;
        auto business = model->businessPool.at("writecontroller");
        auto writecontroller =
            std::dynamic_pointer_cast<IEC61850WriteController>(business);
        return writecontroller->writeOperate(ref, invalue);
      };
    }
    const char* FC_type = "FC";
    std::string FCType = templateinfo->GetWriteSpotPropertyValue(i, FC_type);

    auto spotinfo = std::static_pointer_cast<iec61850WriteSpot>(spot);
    spotinfo->ref = ref;
    spotinfo->valueType = getValueTypeFromStr(valueType);
    spotinfo->ControlStream = controlSpotType;
    spotinfo->fc_str = FCType;
    iec61850_board->installWriteSpotMap(ref, spotinfo);

    spot->command_id = writeCmd->id_;
    writeCmd->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = writeCmd;
  }

  board->CompileFunc();
  std::cout << "---read file success---" << std::endl;
  return 0;
}

bool IEC61850CommandBuilder::loadDA(
    int i, std::shared_ptr<BoardTemplate> templateinfo,
    std::shared_ptr<Board> board,
    std::shared_ptr<IEC61850Board> iec61850_board) {
  std::shared_ptr<Spot> spot(new iec61850ReadSpot);
  SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i],
                               templateinfo->readH_, spot);  //这里取出spot id

  std::string valueType = templateinfo->GetReadSpotPropertyValue(
      i, label::Lable_ValueType);  // 值类型

  const char* Label_REF = "reference";  //
  std::string ref =
      templateinfo->GetReadSpotPropertyValue(i, Label_REF);  // 取出ref
  if (ref.empty()) {
    return false;
  }
  const char* Label_FC = "FC";
  std::string fc_str = templateinfo->GetReadSpotPropertyValue(i, Label_FC);

  //取出name
  const char* Label_NAME = "标准测点名称";  //
  std::string spotName =
      templateinfo->GetReadSpotPropertyValue(i, Label_NAME);  // 取出ref

  auto spotinfo = std::static_pointer_cast<iec61850ReadSpot>(spot);
  spotinfo->valueType = getValueTypeFromStr(valueType);

  spotinfo->ref = ref;
  spotinfo->name = spotName;

  iec61850_board->installReadSpotMap(spotinfo, fc_str);
  // iec61850_board->installSpotInfoMap(spot->resource_id, spotinfo);

  board->spotByIdx_[spot->id] = spot;
  return true;
}
