#include "iec61850_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <iostream>
#include <memory>
#include <string_view>

#include "protocol/iec61850_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

// 被下面那个调用
bool IEC61850CommandBuilder::buildBoardBaseInfo(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令

  // check protocol
  // if (board->board_info_->protocol == "") {
  //   if (templateinfo->baseInfo_.find("protocol") ==
  //   templateinfo->baseInfo_.end()) { // 没找到
  //     return false;
  //   }
  //   board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  // }

  // 采集间隔
  board->board_info_->limit_interval =
      atoi(templateinfo->baseInfo_.at("limit_interval").c_str());
  std::cout << "采集间隔： " << board->board_info_->limit_interval << std::endl;

  return true;
}

// 从文件读取测点表
int IEC61850CommandBuilder::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  // 我认为，第一条读的 cmd 可以用来存 map[report]->vector<spot>，然后 agent 从
  // board->_read_commands[0]读出来，因为cmd是自定义的
  // auto cmdTrap = std::make_shared<IEC61850Command>(CommandType::ReadCommand);
  // cmdTrap->board_ = board;
  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);

  //读测点
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    std::shared_ptr<Spot> spot(new iec61850ReadSpot);
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i],
                                 templateinfo->readH_, spot);  //这里取出spot id

    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(
        i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(rateTxt, &rate) == false) {
      rate = 1;
    }

    std::string valueType = templateinfo->GetReadSpotPropertyValue(
        i, label::Lable_ValueType);  // 值类型
    if (valueType.empty()) {
      valueType = "unknown";
    }

    const char* Label_REF = "reference";
    std::string ref =
        templateinfo->GetReadSpotPropertyValue(i, Label_REF);  // 取出ref
    if (ref.empty()) {
      continue;
    }

    constexpr static const char* Label_VALUE_INDEX = "值在数据对象中的索引";
    std::string value_index_str = templateinfo->GetReadSpotPropertyValue(
        i, Label_VALUE_INDEX);  // 取出ref
    std::vector<std::string> value_index;
    if (value_index_str != "") {
      value_index = absl::StrSplit(value_index_str, '_');  //按_分割
    }

    // std::cout << "ref:" << ref << std::endl;

    auto spotinfo = std::static_pointer_cast<iec61850ReadSpot>(spot);
    spotinfo->rate = rate;
    spotinfo->valueType = valueType;
    spotinfo->valueIndex.insert(spotinfo->valueIndex.end(), value_index.begin(),
                                value_index.end());
    spotinfo->ref = ref;

    iec61850_board->installReportMap(ref, spotinfo);
    iec61850_board->installSpotInfoMap(spot->resource_id, spotinfo);

    board->spotByIdx_[spot->id] = spot;
  }

  // board->read_commands_.push_back(cmdTrap);

  // 写测点
  // std::cout << "write spot numbers: " << templateinfo->writeSpot_.size()
  //           << std::endl;
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    const char* control_Type = "控制类型";
    std::string controlType =
        templateinfo->GetWriteSpotPropertyValue(i, control_Type);
    if ((controlType != "过程") && (controlType != "直控")) {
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
    if (valueType.empty()) {
      valueType = "unknown";
    }

    const char* Label_REF = "reference";
    std::string ref =
        templateinfo->GetWriteSpotPropertyValue(i, Label_REF);  // 取出ref
    // std::cout << "ref:" << ref << std::endl;

    const char* control_Stream = "控制流";
    std::string controlStream =
        templateinfo->GetWriteSpotPropertyValue(i, control_Stream);
    if (controlStream == "select") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是select" << std::endl;
        return model->controller.select(ref, invalue);
      };
    } else if (controlStream == "operate") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是operate" << std::endl;
        return model->controller.operate(ref, invalue);
      };
    } else if (controlStream == "cancel") {
      writeCmd->streamFunc = [](std::shared_ptr<iec61850model>& model,
                                std::string& ref, MmsValue* invalue) -> bool {
        std::cout << "这是cancel" << std::endl;
        return model->controller.cancel(ref);
      };
    }

    const char* control_Spot_Mode = "控点属性";
    std::string controlSpotMode =
        templateinfo->GetWriteSpotPropertyValue(i, control_Spot_Mode);

    auto spotinfo = std::static_pointer_cast<iec61850WriteSpot>(spot);
    spotinfo->ref = ref;
    spotinfo->valueType = valueType;
    spotinfo->ControlStream = controlStream;
    spotinfo->controlType = controlType;
    spotinfo->controlSpotMode = controlSpotMode;

    spot->command_id = writeCmd->id_;
    writeCmd->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = writeCmd;
    // std::cout << "spot resource id = " << spot->resource_id << std::endl;
  }

  board->CompileFunc();
  std::cout << "---read file success---" << std::endl;
  return 0;
}
