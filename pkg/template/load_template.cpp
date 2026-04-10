#include "load_template.h"

#include <absl/strings/str_replace.h>
#include <absl/strings/strip.h>
#include <unistd.h>

#include <OpenXLSX.hpp>
#include <cstdint>
#include <sstream>
#include <chrono>
#include <thread>
#include <vector>

#include "internal/pkg/env/env.h"
#include "label.h"
#include "log/log.h"
using namespace std;
using namespace xbrother;

namespace {
bool ResolveTemplateFile(const std::string &template_dir, const std::string &board_type, std::string &file_path) {
  const std::string enc_path = template_dir + board_type + ".enc";
  if (access(enc_path.c_str(), F_OK) == 0) {
    file_path = enc_path;
    return true;
  }

  const std::string xlsx_path = template_dir + board_type + ".xlsx";
  if (access(xlsx_path.c_str(), F_OK) == 0) {
    file_path = xlsx_path;
    return true;
  }

  return false;
}

bool LoadEncryptedTemplateToMemory(const std::string &file_path, std::vector<std::uint8_t> &decrypted_data) {
  Info("encrypted template support is not implemented yet: {}", file_path);
  decrypted_data.clear();
  return false;
}
}  // namespace

string LoadManager::templateDir_ = "";

int LoadManager::Load(const std::string &board_type, bool is_template_board,
                      std::shared_ptr<BoardTemplate> &board_template) {
  if (is_template_board) {
    return LoadFromExcel(board_type, board_template);
  } else {
    return LoadFromDb(board_type, board_template);
  }
}

void LoadManager::SetTemplateDir(const std::string &template_dir) { templateDir_ = template_dir; }

int LoadManager::LoadFromExcel(const std::string &brdTypeTxt, std::shared_ptr<BoardTemplate> &board_template) {
  string filePath = "";
  std::string board_type = absl::StrReplaceAll(brdTypeTxt, {{".", "_"}});
  if (templateDir_ == "") {
    templateDir_ = "/xbrother/app/xtemplate/drivers/";
    if (!ResolveTemplateFile(templateDir_, board_type, filePath)) {
      std::string rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
      templateDir_ = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/";
      if (!ResolveTemplateFile(templateDir_, board_type, filePath)) {
        int retryInterval = 4;
        bool mounted = false;
        for (int i = 0; i < 4; i++) {
          Info("template {} not accessible, retry {}/4 after {}s", templateDir_ + board_type, i + 1, retryInterval);
          std::this_thread::sleep_for(std::chrono::seconds(retryInterval));
          if (ResolveTemplateFile(templateDir_, board_type, filePath)) {
            mounted = true;
            break;
          }
          retryInterval *= 2;
        }
        if (!mounted) {
          Error("template {} not accessible after 4 retries, mount may have failed", templateDir_ + board_type);
          templateDir_ = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/drivers/";
          if (!ResolveTemplateFile(templateDir_, board_type, filePath)) {
            Info("do not found template : {}(.enc|.xlsx)", board_type);
            templateDir_ = "";
            return -1;
          }
        }
      }
    }
  } else {
    if (!ResolveTemplateFile(templateDir_, board_type, filePath)) {
      //每次找不到点表后要重置路径，不能沿用之前设置的
      Info("do not found template : {}{}(.enc|.xlsx)", templateDir_, board_type);
      templateDir_ = "";
      return -1;
    }
  }
  try {
    OpenXLSX::XLDocument doc;
    if (filePath.size() >= 4 && filePath.substr(filePath.size() - 4) == ".enc") {
      std::vector<std::uint8_t> decrypted_data;
      if (!LoadEncryptedTemplateToMemory(filePath, decrypted_data)) {
        Error("load encrypted template {} failed", filePath);
        return -1;
      }
      doc.open(decrypted_data);
    } else {
      doc.open(filePath);
    }
    if (doc.workbook().sheetExists(label::Label_SHEET_DEVICE_INFO)) {  // 读取模板表基本信息
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_DEVICE_INFO);
      std::cout << "sheet " << board_type << " rows:" << sheet.rows().rowCount() << std::endl;
      for (auto &row : sheet.rows()) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        if (valList.empty()) continue;
        std::string kTxt;
        {
          std::stringstream ss;
          ss << valList[1];
          kTxt = std::move(ss.str());
          if (kTxt.empty()) continue;
        }
        {
          std::stringstream ss;
          ss << valList[2];
          board_template->baseInfo_[kTxt] = std::move(ss.str());
        }
      }
    }
    if (doc.workbook().sheetExists(label::Label_SHEET_READ_SPOT)) {  // 读取 读测点 信息表
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_READ_SPOT);
      std::cout << "sheet:" << board_type << "readspot rows:" << sheet.rows().rowCount() << std::endl;
      {
        auto valList = std::vector<OpenXLSX::XLCellValue>(sheet.row(1).values());

        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];
          std::string valTxt = std::move(ss.str());
          if (valTxt.empty()) continue;

          std::string titleTxt = absl::StrReplaceAll(valTxt, {{"（", "("}, {"）", ")"}, {" ", ""}});

          board_template->readH_[titleTxt] = i;
        }
      }

      for (auto &row : sheet.rows(2, sheet.rowCount())) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        vector<string> spot_params;
        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];

          spot_params.push_back(std::move(ss.str()));
        }
        if (spot_params.size() < 1) break;
        if (spot_params[0].empty()) break;
        board_template->readSpot_.push_back(spot_params);
      }
    }

    if (doc.workbook().sheetExists(label::Label_SHEET_WRITE_SPOT)) {  // 读取 写测点 信息表
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_WRITE_SPOT);
      std::cout << "sheet:" << board_type << "writespot rows:" << sheet.rows().rowCount() << std::endl;
      {
        auto valList = std::vector<OpenXLSX::XLCellValue>(sheet.row(1).values());

        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];
          std::string valTxt = std::move(ss.str());
          if (valTxt.empty()) continue;

          std::string titleTxt = absl::StrReplaceAll(valTxt, {{"（", "("}, {"）", ")"}, {" ", ""}});

          board_template->writeH_[titleTxt] = i;
        }
      }

      for (auto &row : sheet.rows(2, sheet.rowCount())) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        vector<string> spot_params;
        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];

          spot_params.push_back(std::move(ss.str()));
        }
        if (spot_params.size() < 1) break;
        if (spot_params[0].empty()) break;
        board_template->writeSpot_.push_back(spot_params);
      }
    }

    if (doc.workbook().sheetExists(label::Label_SHEET_COMMAND)) {  // 读取命令表信息
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_COMMAND);
      std::cout << "sheet:" << board_type << "cmd rows:" << sheet.rows().rowCount() << std::endl;
      {
        auto valList = std::vector<OpenXLSX::XLCellValue>(sheet.row(1).values());

        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];
          std::string valTxt = std::move(ss.str());
          if (valTxt.empty()) continue;

          std::string titleTxt = absl::StrReplaceAll(valTxt, {{"（", "("}, {"）", ")"}, {" ", ""}});

          board_template->commandH_[titleTxt] = i;
        }
      }

      for (auto &row : sheet.rows(2, sheet.rowCount())) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        vector<string> spot_params;
        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];

          spot_params.push_back(std::move(ss.str()));
        }
        if (spot_params.size() < 1) break;
        if (spot_params[0].empty()) break;
        board_template->command_.push_back(spot_params);
      }
    }

    if (doc.workbook().sheetExists(label::Label_SHEET_SOE_READ_SPOT)) {  // 读取 读测点 信息表
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_SOE_READ_SPOT);

      {
        auto valList = std::vector<OpenXLSX::XLCellValue>(sheet.row(1).values());

        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];
          std::string valTxt = std::move(ss.str());
          if (valTxt.empty()) continue;

          std::string titleTxt = absl::StrReplaceAll(valTxt, {{"（", "("}, {"）", ")"}, {" ", ""}});

          board_template->SoeReadH_[titleTxt] = i;
        }
      }

      for (auto &row : sheet.rows(2, sheet.rowCount())) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        vector<string> spot_params;
        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];

          spot_params.push_back(std::move(ss.str()));
        }
        if (spot_params.size() < 1) break;
        if (spot_params[0].empty()) break;
        board_template->SoeReadSpot_.push_back(spot_params);
      }
    }

    if (doc.workbook().sheetExists(label::Label_SHEET_SOE_COMMAND)) {  // 读取命令表信息
      auto sheet = doc.workbook().worksheet(label::Label_SHEET_SOE_COMMAND);
      {
        auto valList = std::vector<OpenXLSX::XLCellValue>(sheet.row(1).values());

        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];
          std::string valTxt = std::move(ss.str());
          if (valTxt.empty()) continue;

          std::string titleTxt = absl::StrReplaceAll(valTxt, {{"（", "("}, {"）", ")"}, {" ", ""}});

          board_template->SoeCommandH_[titleTxt] = i;
        }
      }

      for (auto &row : sheet.rows(2, sheet.rowCount())) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
        vector<string> spot_params;
        for (int i = 0; i < valList.size(); ++i) {
          std::stringstream ss;
          ss << valList[i];

          spot_params.push_back(std::move(ss.str()));
        }
        if (spot_params.size() < 1) break;
        if (spot_params[0].empty()) break;
        board_template->SoeCommand_.push_back(spot_params);
      }
    }

    if (doc.workbook().sheetExists(label::Label_SHEET_GROUP)) {
    }

    doc.close();
    return 0;
  } catch (const std::exception ex) {
    Error("load template {} error: {] !", filePath, ex.what());
    return -1;
  }
}

int LoadManager::LoadFromDb(const std::string &board_type, std::shared_ptr<BoardTemplate> &t) { return 0; }

string BoardTemplate::GetReadSpotPropertyValue(int spot_index, const string &name) {
  try {
    auto index = readH_.at(name);
    if (index < readSpot_[spot_index].size()) {
      return readSpot_[spot_index][index];
    }
    return "";
  } catch (std::out_of_range) {
    return "";
  }
}

string BoardTemplate::GetSoeReadSpotPropertyValue(int spot_index, const string &name) {
  try {
    auto index = SoeReadH_.at(name);
    if (index < SoeReadSpot_[spot_index].size()) {
      return SoeReadSpot_[spot_index][index];
    }
    return "";
  } catch (std::out_of_range) {
    return "";
  }
}

string BoardTemplate::GetWriteSpotPropertyValue(int spot_index, const string &name) {
  try {
    auto index = writeH_.at(name);
    if (index < writeSpot_[spot_index].size()) {
      return writeSpot_[spot_index][index];
    }
    return "";
  } catch (std::out_of_range) {
    return "";
  }
}
