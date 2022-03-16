#pragma once

#include <stdio.h>
#include <iostream>
#include <string>
#include <string.h>
#include <mutex>

using namespace std;

class OSFile {
public:
    OSFile();

    ~OSFile();

    bool IsOpen();

    bool ReadOnly() { return readOnly_; }

    bool Open(const char *pPath, bool readOnly, bool create, bool noBuf, bool isAdd = false);

    bool OpenNoBuf(const char *pPath, bool readOnly = false);

    bool OpenNormal(const char *pPath, bool readOnly = false);

    bool OpenAdd(const char *pPath, bool readOnly = false);

    bool OpenNew(const char *pPath);

    void Close();

    bool Read(void *pBuf, size_t count, size_t offset = 0);

    bool Write(const void *pBuf, size_t count, size_t offset = 0);

    bool Sync();

    size_t FileSize();

    bool Grow(size_t bytes);

    bool GrowTo(size_t bytes);

    string FilePath();

private:
    bool _Sync();

    void _Seek(size_t offset);

    size_t _FileSize();

private:
    int handle_;
    bool readOnly_;
    mutex fileMutex_;
    string path_;
};


class FileTool {
public:
    static bool FileExists(const char *pPath);

    static bool PathExists(const char *pPath);

    static bool RemoveFile(const char *pFile);

    static bool Rename(const char *pSourceFile, const char *pDestFile);

    static bool MakePath(const char *pPath);

    static bool MakeParentPath(const char *pPath);
};

