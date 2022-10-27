#include <unordered_map>

class CollectConfig {
  private:
  std::unordered_map<std::string, std::string> config_;
  CollectConfig(/* args */);
  ~CollectConfig();
  CollectConfig(const CollectConfig &) = delete;
  CollectConfig &operator=(const CollectConfig &) = delete;

  public:
  static CollectConfig &Instance() {
    static CollectConfig collect_config;
    return collect_config;
  }

  int ConfigSet(std::unordered_map<std::string, std::string> config) { config_ = config; }
  int ConfigGet(std::string key, std::string &val) {
    if (config_.find(key) == config_.end()) return -1;
    val = config_.at(key);
    return 0;
  }
};
