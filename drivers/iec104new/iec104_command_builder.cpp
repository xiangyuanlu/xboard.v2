#include "iec104_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/string_view.h>
#include <absl/strings/strip.h>

#include "iec104_spotParser.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "spot_build.h"

IEC104CommandBuilder::IEC104CommandBuilder() {
  iec104TyMap = {
      {"M_SP_NA_1", M_SP_NA_1},
      {"M_SP_TA_1", M_SP_TA_1},
      {"M_DP_NA_1", M_DP_NA_1},
      {"M_DP_TA_1", M_DP_TA_1},
      {"M_ST_NA_1", M_ST_NA_1},
      {"M_ST_TA_1", M_ST_TA_1},
      {"M_BO_NA_1", M_BO_NA_1},
      {"M_BO_TA_1", M_BO_TA_1},
      {"M_ME_NA_1", M_ME_NA_1},
      {"M_ME_TA_1", M_ME_TA_1},
      {"M_ME_NB_1", M_ME_NB_1},
      {"M_ME_TB_1", M_ME_TB_1},
      {"M_ME_NC_1", M_ME_NC_1},
      {"M_ME_TC_1", M_ME_TC_1},
      {"M_IT_NA_1", M_IT_NA_1},
      {"M_IT_TA_1", M_IT_TA_1},
      {"M_EP_TA_1", M_EP_TA_1},
      {"M_EP_TB_1", M_EP_TB_1},
      {"M_EP_TC_1", M_EP_TC_1},
      {"M_PS_NA_1", M_PS_NA_1},
      {"M_ME_ND_1", M_ME_ND_1},
      {"M_SP_TB_1", M_SP_TB_1},
      {"M_DP_TB_1", M_DP_TB_1},
      {"M_ST_TB_1", M_ST_TB_1},
      {"M_BO_TB_1", M_BO_TB_1},
      {"M_ME_TD_1", M_ME_TD_1},
      {"M_ME_TE_1", M_ME_TE_1},
      {"M_ME_TF_1", M_ME_TF_1},
      {"M_IT_TB_1", M_IT_TB_1},
      {"M_EP_TD_1", M_EP_TD_1},
      {"M_EP_TE_1", M_EP_TE_1},
      {"M_EP_TF_1", M_EP_TF_1},
      {"S_IT_TC_1", S_IT_TC_1},
      {"C_SC_NA_1", C_SC_NA_1},
      {"C_DC_NA_1", C_DC_NA_1},
      {"C_RC_NA_1", C_RC_NA_1},
      {"C_SE_NA_1", C_SE_NA_1},
      {"C_SE_NB_1", C_SE_NB_1},
      {"C_SE_NC_1", C_SE_NC_1},
      {"C_BO_NA_1", C_BO_NA_1},
      {"C_SC_TA_1", C_SC_TA_1},
      {"C_DC_TA_1", C_DC_TA_1},
      {"C_RC_TA_1", C_RC_TA_1},
      {"C_SE_TA_1", C_SE_TA_1},
      {"C_SE_TB_1", C_SE_TB_1},
      {"C_SE_TC_1", C_SE_TC_1},
      {"C_BO_TA_1", C_BO_TA_1},
      {"M_EI_NA_1", M_EI_NA_1},
      {"S_CH_NA_1", S_CH_NA_1},
      {"S_RP_NA_1", S_RP_NA_1},
      {"S_AR_NA_1", S_AR_NA_1},
      {"S_KR_NA_1", S_KR_NA_1},
      {"S_KS_NA_1", S_KS_NA_1},
      {"S_KC_NA_1", S_KC_NA_1},
      {"S_ER_NA_1", S_ER_NA_1},
      {"S_US_NA_1", S_US_NA_1},
      {"S_UQ_NA_1", S_UQ_NA_1},
      {"S_UR_NA_1", S_UR_NA_1},
      {"S_UK_NA_1", S_UK_NA_1},
      {"S_UA_NA_1", S_UA_NA_1},
      {"S_UC_NA_1", S_UC_NA_1},
      {"C_IC_NA_1", C_IC_NA_1},
      {"C_CI_NA_1", C_CI_NA_1},
      {"C_RD_NA_1", C_RD_NA_1},
      {"C_CS_NA_1", C_CS_NA_1},
      {"C_TS_NA_1", C_TS_NA_1},
      {"C_RP_NA_1", C_RP_NA_1},
      {"C_CD_NA_1", C_CD_NA_1},
      {"C_TS_TA_1", C_TS_TA_1},
      {"P_ME_NA_1", P_ME_NA_1},
      {"P_ME_NB_1", P_ME_NB_1},
      {"P_ME_NC_1", P_ME_NC_1},
      {"P_AC_NA_1", P_AC_NA_1},
      {"F_FR_NA_1", F_FR_NA_1},
      {"F_SR_NA_1", F_SR_NA_1},
      {"F_SC_NA_1", F_SC_NA_1},
      {"F_LS_NA_1", F_LS_NA_1},
      {"F_AF_NA_1", F_AF_NA_1},
      {"F_SG_NA_1", F_SG_NA_1},
      {"F_DR_TA_1", F_DR_TA_1},
      {"F_SC_NB_1", F_SC_NB_1}};
}

IEC104CommandBuilder::~IEC104CommandBuilder() {
}

int IEC104CommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
  if (iec104Board == nullptr) {
    Error("转型失败");
  }

  //读测点
  for (uint i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string addr = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_CMDINFO);
    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_Transform);            // 变比
    std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_TransformFunc);  // 转换函数
    std::string unitStr = templateinfo->GetReadSpotPropertyValue(i, xbrother::label::Label_Units);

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
    iec104Board->spotidToUnit_[spot->id] = unitStr;
  }

  //读写测点
  for (uint i = 0; i < templateinfo->writeSpot_.size(); i++) {
    auto spot = std::make_shared<IEC104Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    std::string addr = templateinfo->GetWriteSpotPropertyValue(i, xbrother::label::Label_CMDINFO);
    std::string rateTxt = templateinfo->GetWriteSpotPropertyValue(i, xbrother::label::Label_Transform);            // 变比
    std::string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, xbrother::label::Label_TransformFunc);  // 转换函数
    std::string valueType = templateinfo->GetWriteSpotPropertyValue(i, xbrother::label::Lable_ValueType);          //值类型
    double rate = 1;
    if (absl::SimpleAtod(rateTxt, &rate) == false) {
      rate = 1;
    }
    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    spot->spot_parser_ = std::make_shared<Iec104spotParser>(iec104Board, mode, transformFunc, rate);
    if (iec104TyMap.find(valueType) != iec104TyMap.end()) {
      spot->type = iec104TyMap[valueType];
    } else {
      Error("board {}  spot {} do not have correct valueType :{}", board->board_info_->resource_id, spot->id, valueType);
      continue;
    }

    // todo 构建命令

    int ioa;
    if (absl::SimpleAtoi(addr, &ioa) == false) {
      Error("spot {} has no address!", spot->id);
      continue;
    }
    spot->ioa = ioa;

    //添加<addr-spot>
    iec104Board->addWriteSpot(spot->resource_id, spot);
  }
  return SUCCESS_X;
}

bool IEC104CommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
  board->is_capture_packet_ = false;

  // 解析参数到MAP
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

  if (maps.find("product_id") != maps.end()) {
     board->board_info_->product_id = maps["product_id"];
  }

  //重试次数最大127
  if (auto kv = templateinfo->baseInfo_.find("retry_times");
      kv != templateinfo->baseInfo_.end()) {
    int retryCnt = 1;
    if (absl::SimpleAtoi(kv->second, &retryCnt)) {
      if (retryCnt > retryCntParm) {
        board->retry_times_ = retryCnt & Board::MaxTryNum;
      } else {
        board->retry_times_ = retryCntParm & Board::MaxTryNum;
      }
    } else {
      if (retryCntParm != 0) {
        board->retry_times_ = retryCntParm;
      } else {
        board->retry_times_ = 3;
      }
    }
  } else {
    if (retryCntParm != 0) {
      board->retry_times_ = retryCntParm;
    } else {
      board->retry_times_ = 3;
    }
  }
  Info("retry_times: {}", board->retry_times_);

  return true;
}