#include <string>

namespace xbrother {
namespace hnep_util {
//检查设备ID是否泛指所有设备（广东电信：全为9表示获取SU的所有设备）
bool CheckThridDIDRefersALL(const std::string& thridDid);

//检查SPID是否泛指所有测点（广东电信：除首位外，其余未全为9表示获取该设备的所有测点）
bool CheckSPIDRefersALL(const std::string& spid);
}  // namespace hnep_util
}  // namespace xbrother