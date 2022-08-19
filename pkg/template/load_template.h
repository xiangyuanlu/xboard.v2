#pragma once
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

class BoardTemplate {
  public:
  std::string GetReadSpotPropertyValue(int spot_index, const std::string &name);
  std::string GetWriteSpotPropertyValue(int spot_index, const std::string &name);

  std::unordered_map<std::string, std::string> baseInfo_;
  std::unordered_map<std::string, int> readH_;  //读命令表头
  std::vector<std::vector<std::string>> readSpot_;
  std::unordered_map<std::string, int> writeH_;  //写命令表头
  std::vector<std::vector<std::string>> writeSpot_;
  std::unordered_map<std::string, int> commandH_;  //命名表头
  std::vector<std::vector<std::string>> command_;
  std::unordered_map<std::string, int> SoeReadH_;  //读命令表头
  std::vector<std::vector<std::string>> SoeReadSpot_;
  std::unordered_map<std::string, int> SoeCommandH_;  //命名表头
  std::vector<std::vector<std::string>> SoeCommand_;
  std::string GetSoeReadSpotPropertyValue(int spot_index, const std::string &name);
};

class LoadManager {
  public:
  static int Load(const std::string &board_type, bool is_template_board, std::shared_ptr<BoardTemplate> &board_template);

  static void SetTemplateDir(const std::string &template_dir);  // 设置驱动点表文件路径

  static int LoadFromExcel(const std::string &board_type,
                           std::shared_ptr<BoardTemplate> &board_template);  //根据类型加载

  static int LoadFromDb(const std::string &board_type, std::shared_ptr<BoardTemplate> &board_template);

  private:
  // 要么配置路径， 要么读取系统版本指定路径
  static std::string templateDir_;
};