#include <string>

struct ISnmpOption {
  int port;
};

struct SnmpOptionV12 : public ISnmpOption {
  SnmpOptionV12(int p, std::string r, std::string w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
  }
  std::string readCommunityKey;
  std::string writeCommunityKey;
};
