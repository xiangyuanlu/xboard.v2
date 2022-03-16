#pragma once
#include <stdio.h>
#include <string>
using namespace std;
class MemMapFile {
public:
    MemMapFile();

    ~MemMapFile();

    bool IsOpen();

    bool Open(const string &file_path, bool read_only);

    uint8_t *GetBaseAddr();// { return static_cast<uint8_t *>(pBase_); }

    size_t FileSize() const { return fileSize_; }

    string FilePath() {return filePath_;}
    bool Sync();
    bool SyncPage(void *addr, size_t size);

    bool Grow(size_t growSize);

    void Close();

private:
    int fileHandle_;
    void *pBase_;
    size_t fileSize_;
    bool readOnly_;
    string filePath_;
};
