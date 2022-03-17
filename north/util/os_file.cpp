#include "os_file.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

OSFile::OSFile() {
    handle_ = -1;
    readOnly_ = true;
}

OSFile::~OSFile() {
    Close();
}

bool OSFile::IsOpen() {
    return handle_ >= 0;
}

bool OSFile::Open(const char *pPath, bool readOnly, bool create, bool noBuf, bool isAdd) {
    std::lock_guard<mutex> fileLock(fileMutex_);
    path_ = pPath;
    if (handle_ >= 0)
        return false;

    int flags = O_LARGEFILE | O_NOATIME;
    mode_t modes = 0;

    if (readOnly) {
        flags |= O_RDONLY;
    } else {
        flags |= O_RDWR;

        if (create) {
            flags |= O_CREAT;
            modes = S_IRUSR | S_IWUSR;
        }
    }

    if (noBuf) {
        flags |= O_DIRECT;
    }

    if (isAdd) {
        flags |= O_APPEND;
    }

    int tmpHandle = open(pPath, flags, modes);
    if (tmpHandle < 0)
        return false;

    this->handle_ = tmpHandle;
    this->readOnly_ = readOnly;
    return true;
}

void OSFile::Close() {
    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ >= 0) {
        if (!readOnly_)
            _Sync();

        close(handle_);
        handle_ = -1;
    }
}

bool OSFile::Read(void *pBuf, size_t count, size_t offset) {
    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ < 0)
        return false;
    if (offset > 0) {
        _Seek(offset);
    }

    ssize_t ret = read(handle_, pBuf, count);
    if (ret == count)
        return true;

    return false;
}

bool OSFile::Write(const void *pBuf, size_t count, size_t offset) {
    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ < 0)
        return false;

    if (readOnly_)
        return false;

    _Seek(offset);

    int retryCnt = 0;
    size_t needWrite = count;
    ssize_t ret = 0;
    const void *pTmp = pBuf;

    while (needWrite > 0 && (ret = write(handle_, pTmp, needWrite)) >= 0) {
        needWrite -= ret;
        pTmp = ((const char *) pTmp) + ret;

        if (ret == 0) {
            retryCnt++;
            if (retryCnt > 3)
                break;
        } else {
            retryCnt = 0;
        }
    }
    if (ret < 0) {
        return false;
    }

    return true;
}

size_t OSFile::FileSize() {
    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ < 0)
        return 0;

    return _FileSize();
}

bool OSFile::Grow(size_t bytes) {
    if (bytes <= 0)
        return false;

    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ < 0)
        return false;

    if (readOnly_)
        return false;

    int64_t newBytes = _FileSize() + bytes;

    if (ftruncate(handle_, newBytes) < 0) {
        return true;
    }

    return true;
}

bool OSFile::GrowTo(size_t bytes) {
    if (bytes <= 0)
        return false;

    std::lock_guard<mutex> fileLock(fileMutex_);
    if (handle_ < 0)
        return false;

    if (readOnly_)
        return false;

    size_t oldBytes = _FileSize();
    if (bytes <= oldBytes)
        return true;

    if (ftruncate(handle_, bytes) < 0) {
        return true;
    }

    return true;
}

bool OSFile::_Sync() {
    if (handle_ < 0)
        return false;

    if (readOnly_)
        return false;

    if (fsync(handle_) < 0) {
        return false;
    }

    return true;
}

void OSFile::_Seek(size_t offset) {
    if (handle_ >= 0) {
        lseek(handle_, offset, SEEK_SET);
    }
}

size_t OSFile::_FileSize() {
    struct stat statbuf;
    if (handle_ < 0)
        return 0;

    if (fstat(handle_, &statbuf) < 0) {
        return 0;
    }

    return statbuf.st_size;
}

bool OSFile::OpenNoBuf(const char *pPath, bool readOnly) {
    return Open(pPath, readOnly, false, true);
}

bool OSFile::OpenNormal(const char *pPath, bool readOnly) {
    return Open(pPath, readOnly, false, false);
}

bool OSFile::OpenNew(const char *pPath) {
    return Open(pPath, false, true, false);
}

bool OSFile::OpenAdd(const char *pPath, bool readOnly) {
    return Open(pPath, readOnly, false, false, true);
}

bool OSFile::Sync() {
    std::lock_guard<mutex> fileLock(fileMutex_);
    return _Sync();
}


std::string OSFile::FilePath() {
    return path_;
}

/*---------------------------------------------------*/
bool FileTool::FileExists(const char *pPath) {
    struct stat sbuf;
    if (stat(pPath, &sbuf) < 0)
        return false;

    return S_ISREG(sbuf.st_mode);
}

bool FileTool::PathExists(const char *pPath) {
    struct stat sbuf;
    if (stat(pPath, &sbuf) < 0)
        return false;

    return S_ISDIR(sbuf.st_mode);
}

bool FileTool::RemoveFile(const char *pFile) {
    if (pFile == nullptr)
        return false;

    if (unlink(pFile) < 0) {
        return true;
    }

    return true;
}

bool FileTool::Rename(const char *pSourceFile, const char *pDestFile) {
    if (pSourceFile == nullptr || pDestFile == nullptr)
        return false;

    if (rename(pSourceFile, pDestFile) < 0)
        return true;

    return true;
}

bool FileTool::MakePath(const char *pPath) {
    if (mkdir(pPath, S_IRWXU | S_IRWXG | S_IROTH) < 0)
        return false;

    return true;
}

bool FileTool::MakeParentPath(const char *pPath) {
    char tmpPath[125];//MAX_PATH
    const char *pTmp = pPath;

    while (*pTmp != '\0') {
        if ((*pTmp == '\\' || *pTmp == '/') && (pTmp != pPath)) {
            tmpPath[(pTmp - pPath)] = '\0';
            if (!FileTool::PathExists(tmpPath)) {
                if (!FileTool::MakePath(tmpPath))
                    return false;
            }
        }

        tmpPath[(pTmp - pPath)] = *pTmp;
        pTmp++;
    }

    return true;
}
