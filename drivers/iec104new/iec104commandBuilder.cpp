#include "iec104commandBuilder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/string_view.h>
#include <absl/strings/strip.h>

#include "iec104spotParser.h"
#include "pkg/util/log/log.h"
#include "spot_build.h"

IEC104CommandBuilder::IEC104CommandBuilder() {}

IEC104CommandBuilder::~IEC104CommandBuilder() {
}

int IEC104CommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
  if (iec104Board == nullptr) {
    Error("转型失败");
  }
  auto sizeread = iec104Board->getWriteSpots();
  //读测点
  for (uint i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string addr = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_CMDINFO);
    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_Transform);            // 变比
    std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_TransformFunc);  // 转换函数

    double rate = 1;
    if (absl::SimpleAtod(rateTxt, &rate) == false) {
      rate = 1;
    }
    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    spot->spot_parser_ = std::make_shared<Iec104spotParser>(iec104Board, mode, transformFunc, rate);
    // todo 构建命令

    int ioa;
    if (absl::SimpleAtoi(addr, &ioa) == false) {
      Warn("spot {} has no address!", spot->id);
      continue;
    }

    //添加<addr-spot>
    iec104Board->addReadSpot(ioa, spot);
    board->spotByIdx_[spot->id] = spot;
  }
}

bool IEC104CommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;

  return true;
}