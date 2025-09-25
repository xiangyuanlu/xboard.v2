#include "iec61850_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <cstring>
#include <iostream>
#include <memory>
#include <string_view>

#include "pkg/util/strings/x_split.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

IEC61850CommandBuilder::IEC61850CommandBuilder() {
  typeMap = {{"bool", ValueType::boolType},
             {"int", ValueType::intType},
             {"int64", ValueType::int64Type},
             {"float", ValueType::floatType},
             {"float64", ValueType::float64Type},
             {"string", ValueType::stringType},
             {"vstring", ValueType::vstringType},
             {"bstring", ValueType::bstringType},
             {"bit_string", ValueType::bstringType}};
  readSpotFCMap = {{"FC_DC", IEC61850_FC_DC},
                   {"FC_MX", IEC61850_FC_MX},
                   {"FC_ST", IEC61850_FC_ST},
                   {"FC_SG", IEC61850_FC_SG},
                   {"FC_SE", IEC61850_FC_SE},
                   {"FC_CO", IEC61850_FC_CO},
                   {"FC_SV", IEC61850_FC_SV},
                   {"FC_BL", IEC61850_FC_BL},
                   {"FC_EX", IEC61850_FC_EX},
                   {"FC_SP", IEC61850_FC_SP},
                   {"FC_LG", IEC61850_FC_LG}};
};

IEC61850CommandBuilder::~IEC61850CommandBuilder() {
  typeMap.clear();
}

// 被下面那个调用
bool IEC61850CommandBuilder::buildBoardBaseInfo(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(board->board_info_->transfer_param, ";", "=", maps);
  int retryCntParm = 1;
  if (maps.find("retry_times") == maps.end()) {
    retryCntParm = 0;
  } else {
    if (!absl::SimpleAtoi(maps["retry_times"], &retryCntParm)) {
      retryCntParm = 0;
    }
  }
  if (retryCntParm != 0) {
    board->retry_times_ = retryCntParm;
  }
  if (maps.find("product_id") != maps.end()) {
     board->board_info_->product_id = maps["product_id"];
  }
  board->is_capture_packet_ = false;

  return true;
}

ValueType IEC61850CommandBuilder::getValueTypeFromStr(const std::string& valueType) {
  if (typeMap.count(valueType))
    return typeMap[valueType];
  else
    return ValueType::unKnownType;
}

eFunctionalConstraint IEC61850CommandBuilder::getReadSpotFC(const std::string& fcStr) {
  if (readSpotFCMap.count(fcStr))
    return readSpotFCMap[fcStr];
  else
    return IEC61850_FC_NONE;
}

// 从文件读取测点表
int IEC61850CommandBuilder::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);

  //读测点
  for (uint i = 0; i < templateinfo->readSpot_.size(); i++) {
    const char* Label_da = "DA";
    std::string da_flag =
        templateinfo->GetReadSpotPropertyValue(i, Label_da);  // 取出da判断标志
    // 0: 判断遥测量是否到DA
    if (!da_flag.empty() && da_flag == "1") {
      loadDA(i, templateinfo, board, iec61850_board);
    } else {
      std::shared_ptr<Spot> spot(new iec61850ReadSpot);
      SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);  //这里取出spot id
      // 1:取出值类型
      std::string valueType = templateinfo->GetReadSpotPropertyValue(i, label::Lable_ValueType);

      // 2:取出ref
      const char* Label_REF = "reference";
      std::string ref = templateinfo->GetReadSpotPropertyValue(i, "reference");
      if (ref.empty()) {
        continue;
      }

      // 3:取出name
      std::string spotName = templateinfo->GetReadSpotPropertyValue(i, "标准测点名称");

      // 4:取出值解析层次
      std::string value_index_str = templateinfo->GetReadSpotPropertyValue(i, "解析层次");
      std::vector<std::string> value_index;
      if (value_index_str != "") {
        value_index = absl::StrSplit(value_index_str, '_');  //按_分割
      }

      // 5:取出时间解析层次
      std::string value_index_timestr = templateinfo->GetReadSpotPropertyValue(i, "时间解析层次");
      std::vector<std::string> value_time_index;
      if (value_index_timestr != "") {
        value_time_index = absl::StrSplit(value_index_timestr, '_');  //按_分割
      }

      // 6:取出品质解析层次
      std::string value_index_quality_str = templateinfo->GetReadSpotPropertyValue(i, "品质解析层次");  // 取出ref
      std::vector<std::string> value_quality_index;
      if (value_index_quality_str != "") {
        value_quality_index =
            absl::StrSplit(value_index_quality_str, '_');  //按_分割
      }

      std::string unitStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Units);

      // 7:取出rptID
      std::string rptID = templateinfo->GetReadSpotPropertyValue(i, "rptID");

      //取出变比
      std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
      double rate = 1;
      if (absl::SimpleAtod(rateTxt, &rate) == false) {
        rate = 1;
      }
      //转换函数
      std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);
      auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);

      //最后，把大象装进冰箱
      auto spotinfo = std::dynamic_pointer_cast<iec61850ReadSpot>(spot);
      spotinfo->mode = mode;
      spotinfo->transformFunc = funcTransTxt;
      spotinfo->valueType = getValueTypeFromStr(valueType);
      spotinfo->valueIndex.insert(spotinfo->valueIndex.end(), value_index.begin(), value_index.end());
      spotinfo->timestampIndex.insert(spotinfo->timestampIndex.end(), value_time_index.begin(), value_time_index.end());

      spotinfo->qualityIndex.insert(spotinfo->qualityIndex.end(), value_quality_index.begin(), value_quality_index.end());

      spotinfo->ref = ref;
      spotinfo->name = spotName;
      spotinfo->rptID = rptID;
      spotinfo->rate = rate;
      spotinfo->unit = unitStr;

      iec61850_board->installReportMap(ref, spotinfo);
      // iec61850_board->installSpotInfoMap(spot->resource_id, spotinfo);

      board->spotByIdx_[spot->id] = spot;
    }
  }

  for (uint i = 0; i < templateinfo->writeSpot_.size(); i++) {
    const char* control_spot_type = "控点类型";
    std::string controlSpotType = templateinfo->GetWriteSpotPropertyValue(i, control_spot_type);
    if (controlSpotType.empty()) {
      continue;
    }

    auto writeCmd = std::make_shared<IEC61850Command>(CommandType::WriteCommand);
    writeCmd->board_ = board;

    std::shared_ptr<Spot> spot(new iec61850WriteSpot);
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);
    // 1:值类型
    std::string valueType = templateinfo->GetWriteSpotPropertyValue(i, label::Lable_ValueType);

    // 2:取出ref
    std::string ref = templateinfo->GetWriteSpotPropertyValue(i, "reference");

    // 3:取出身份ID
    std::string identity =
        templateinfo->GetWriteSpotPropertyValue(i, "identity");

    std::string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc);
      auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    Info("61850 transformFunc {}, mode {}", transformFunc, mode);

    // 3:取出控制类型
    if (controlSpotType == "select") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue,
                                const std::string& id) -> bool {
        std::cout << "这是select" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->select(ref, invalue, id);
      };
    } else if (controlSpotType == "operater") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue,
                                const std::string& id) -> bool {
        std::cout << "这是operater" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->operate(ref, invalue, id);
      };
    } else if (controlSpotType == "cancel") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue,
                                const std::string& id) -> bool {
        std::cout << "这是cancel" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller =
            std::dynamic_pointer_cast<IEC61850Controller>(business);
        return controller->cancel(ref, id);
      };
    } else if (controlSpotType == "writer") {
      writeCmd->streamFunc = [](std::shared_ptr<IEC61850Model>& model,
                                std::string& ref, MmsValue* invalue,
                                const std::string& id) -> bool {
        std::cout << "这是writer" << std::endl;
        auto business = model->businessPool.at("writecontroller");
        auto writecontroller =
            std::dynamic_pointer_cast<IEC61850WriteController>(business);
        return writecontroller->writeOperate(ref, invalue);
      };
    }

    std::string fcType = templateinfo->GetWriteSpotPropertyValue(i, "FC");

    auto spotinfo = std::dynamic_pointer_cast<iec61850WriteSpot>(spot);
    spotinfo->ref = ref;
    spotinfo->valueType = getValueTypeFromStr(valueType);
    spotinfo->ControlStream = controlSpotType;
    spotinfo->fc = getReadSpotFC(fcType);
    spotinfo->id = identity;
    spotinfo->mode = mode;
    spotinfo->transformFunc = funcTransTxt;
    iec61850_board->installWriteSpotMap(ref, spotinfo);

    spot->command_id = writeCmd->id_;
    writeCmd->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = writeCmd;
  }

  board->CompileFunc();
  std::cout << "---read file success---" << std::endl;
  Info("---read template file success---");
  return 0;
}

bool IEC61850CommandBuilder::loadDA(int i, std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board,
                                    std::shared_ptr<IEC61850Board> iec61850_board) {
  std::shared_ptr<Spot> spot(new iec61850ReadSpot);
  SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

  // 1:取出值类型
  std::string valueType = templateinfo->GetReadSpotPropertyValue(i, label::Lable_ValueType);

  // 2:取出ref
  std::string ref = templateinfo->GetReadSpotPropertyValue(i, "reference");
  if (ref.empty()) {
    return false;
  }
  // 3:取出FC
  std::string fc_str = templateinfo->GetReadSpotPropertyValue(i, "FC");

  // 4:取出name
  std::string spotName = templateinfo->GetReadSpotPropertyValue(i, "标准测点名称");

  auto spotinfo = std::dynamic_pointer_cast<iec61850ReadSpot>(spot);
  spotinfo->valueType = getValueTypeFromStr(valueType);
  //取出变比
  std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
  double rate = 1;
  if (absl::SimpleAtod(rateTxt, &rate) == false) {
    rate = 1;
  }

  //转换函数
  std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);
  auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
  spotinfo->mode = mode;
  spotinfo->transformFunc = funcTransTxt;
  spotinfo->rate = rate;
  spotinfo->ref = ref;
  spotinfo->name = spotName;
  spotinfo->fc = getReadSpotFC(fc_str);

  iec61850_board->installReadSpotMap(spotinfo);
  board->spotByIdx_[spot->id] = spot;
  return true;
}
