// ID加载器

#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace xbrother {
namespace xboard {

// class ResourceLabel {
//  public:
//   constexpr static const char *DEVICE = "device";
//   constexpr static const char *SPOT = "spot";
//   constexpr static const char *THIRD_DID = "thirdDid";
//   constexpr static const char *SPID = "SPID";  //测点ID，可能不能直接获取
//   constexpr static const char *RESOURCE_ID = "resourceID";
// };

//从一行数据中解析并加载ID
class IDAccessor {
 public:
  virtual ~IDAccessor() = default;

  const std::string &GetResourceID() const { return m_resourceID; }
  const std::string &GetThridDid() const { return m_thirdDid; }
  const std::string &GetSPID() const { return m_SPID; }

  //加载索引
  virtual bool LoadIndex(const std::unordered_map<std::string, int> &header2index) = 0;
  //根据索引
  virtual bool LoadRow(const std::vector<std::string> &rowData) = 0;

 protected:
  std::string m_resourceID;
  std::string m_thirdDid;
  std::string m_SPID;
};

//标准的ID编码结构: m_resourceID、m_thirdDid、m_SPID能直接读取
class StdIDAccessor : public IDAccessor {
 public:
  bool LoadIndex(const std::unordered_map<std::string, int> &header2index) override;

  bool LoadRow(const std::vector<std::string> &rowData) override;

 private:
  int m_resourceIDIndex;
  int m_thirdDidIndex;
  int m_SPIDIndex;
};

}  // namespace xboard
}  // namespace xbrother