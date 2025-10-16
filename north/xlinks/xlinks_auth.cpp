#include "xlinks_auth.h"
#include <chrono>
#include <sstream>
#include <iomanip>
#include <openssl/md5.h>

namespace xbrother {
namespace xboard {

uint64_t XlinksAuth::GetCurrentTimeMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string XlinksAuth::GenerateUsername(const std::string& secureId, uint64_t timestamp) {
  return secureId + "|" + std::to_string(timestamp);
}

std::string XlinksAuth::GeneratePassword(const std::string& secureId,
                                          uint64_t timestamp,
                                          const std::string& secureKey) {
  std::string toHash = secureId + "|" + std::to_string(timestamp) + "|" + secureKey;
  return MD5(toHash);
}

bool XlinksAuth::ValidateTimestamp(uint64_t timestamp) {
  uint64_t now = GetCurrentTimeMillis();
  uint64_t diff = (now > timestamp) ? (now - timestamp) : (timestamp - now);
  // 允许5分钟误差
  return diff <= (5 * 60 * 1000);
}

std::string XlinksAuth::MD5(const std::string& data) {
  unsigned char digest[MD5_DIGEST_LENGTH];
  MD5_CTX ctx;
  MD5_Init(&ctx);
  MD5_Update(&ctx, data.c_str(), data.length());
  MD5_Final(digest, &ctx);
  
  std::ostringstream oss;
  for (int i = 0; i < MD5_DIGEST_LENGTH; ++i) {
    oss << std::hex << std::setw(2) << std::setfill('0') 
        << static_cast<int>(digest[i]);
  }
  return oss.str();
}

}  // namespace xboard
}  // namespace xbrother
