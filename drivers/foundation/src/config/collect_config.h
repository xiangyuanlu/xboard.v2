#include <string>
#include <unordered_map>

class CollectConfig {
  private:
  CollectConfig();
  ~CollectConfig();
  CollectConfig(const CollectConfig &) = delete;
  CollectConfig &operator=(const CollectConfig &) = delete;

  private:
  std::unordered_map<std::string, std::string> config_;

  public:
  static CollectConfig &Instance() {
    static CollectConfig collect_config;
    return collect_config;
  }

  void ConfigSet(const std::unordered_map<std::string, std::string> &config);
  int ConfigGet(const std::string &key, std::string &val);
};
