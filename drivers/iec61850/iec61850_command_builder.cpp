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

// 被下面那个调用
bool IEC61850CommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;

  return true;
}

// 从文件读取测点表
int IEC61850CommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);

  //读测点
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    std::shared_ptr<Spot> spot(new iec61850ReadSpot);
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);  //这里取出spot id

    std::string valueType = templateinfo->GetReadSpotPropertyValue(i, label::Lable_ValueType);  // 值类型

    const char* Label_REF = "reference";
    std::string ref = templateinfo->GetReadSpotPropertyValue(i, Label_REF);  // 取出ref
    if (ref.empty()) {
      continue;
    }

    constexpr static const char* Label_VALUE_INDEX = "解析层次";
    std::string value_index_str = templateinfo->GetReadSpotPropertyValue(i, Label_VALUE_INDEX);  // 取出ref
    std::vector<std::string> value_index;
    if (value_index_str != "") {
      value_index = absl::StrSplit(value_index_str, '_');  //按_分割
    }
    auto spotinfo = std::static_pointer_cast<iec61850ReadSpot>(spot);
    spotinfo->valueType = valueType;
    spotinfo->valueIndex.insert(spotinfo->valueIndex.end(), value_index.begin(), value_index.end());
    spotinfo->ref = ref;

    iec61850_board->installReportMap(ref, spotinfo);
    // iec61850_board->installSpotInfoMap(spot->resource_id, spotinfo);

    board->spotByIdx_[spot->id] = spot;
  }

  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    const char* control_spot_type = "控点类型";
    std::string controlSpotType = templateinfo->GetWriteSpotPropertyValue(i, control_spot_type);
    if (controlSpotType.empty()) {
      continue;
    }

    auto writeCmd = std::make_shared<IEC61850Command>(CommandType::WriteCommand);
    writeCmd->board_ = board;

    std::shared_ptr<Spot> spot(new iec61850WriteSpot);
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_,
                                 spot);  //这里取出spot id

    std::string valueType = templateinfo->GetWriteSpotPropertyValue(i, label::Lable_ValueType);  // 值类型

    const char* Label_REF = "reference";
    std::string ref = templateinfo->GetWriteSpotPropertyValue(i, Label_REF);  // 取出ref

    if (controlSpotType == "select") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model, std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是select" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller = std::dynamic_pointer_cast<iec61850controller>(business);
        return controller->select(ref, invalue);
      };
    } else if (controlSpotType == "operater") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model, std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是operater" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller = std::dynamic_pointer_cast<iec61850controller>(business);
        return controller->operate(ref, invalue);
      };
    } else if (controlSpotType == "cancel") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model, std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是cancel" << std::endl;
        auto business = model->businessPool.at("controller");
        auto controller = std::dynamic_pointer_cast<iec61850controller>(business);
        return controller->cancel(ref);
      };
    }
    auto spotinfo = std::static_pointer_cast<iec61850WriteSpot>(spot);
    spotinfo->ref = ref;
    spotinfo->valueType = valueType;
    spotinfo->ControlStream = controlSpotType;

    spot->command_id = writeCmd->id_;
    writeCmd->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = writeCmd;
  }

  board->CompileFunc();
  std::cout << "---read file success---" << std::endl;
  return 0;
}
