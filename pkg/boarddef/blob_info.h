#pragma once
#include <string>

struct BlobInfo {
    std::string Key;
    std::string Mime; //参见http mime
};

class IBlobPusher {
public:
    virtual int Open(BlobInfo &info) = 0;
    virtual int Write(void* buf, int len) = 0;
    virtual int Close() = 0;
};


