
#include <string>
#include <vector>

namespace xbrother {
namespace crypto {
std::string SHA256(const std::string& str);

std::string SHA256(const std::vector<unsigned char>& bytes);

}  // namespace crypto
}  // namespace xbrother
