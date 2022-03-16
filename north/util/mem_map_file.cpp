#include "mem_map_file.h"
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>


MemMapFile::MemMapFile() {
    fileHandle_ = -1;
    pBase_ = nullptr;
    fileSize_ = 0;
    readOnly_ = true;
}

MemMapFile::~MemMapFile() {
    Close();
}

bool MemMapFile::IsOpen() {
    return pBase_ != nullptr;
}

bool MemMapFile::Open(const string &file_path, bool read_only) {
    if (fileHandle_ >= 0 || pBase_ != nullptr)
        return false;

    readOnly_ = read_only;
    int flags = O_LARGEFILE | O_NOATIME;
    if (read_only)
        flags |= O_RDONLY;
    else
        flags |= O_RDWR;

    int tmpHandle = open(file_path.c_str(), flags);
    if (tmpHandle < 0) {
        return false;
    }

    struct stat sbuf;
    if (fstat(tmpHandle, &sbuf) < 0) {
        //Errorf("MemMapFile::Open fail fstat fail");
        close(tmpHandle);
        return false;
    }

    fileSize_ = sbuf.st_size;

    void *pTmpAddr = mmap(NULL, fileSize_, (PROT_READ | PROT_WRITE), MAP_SHARED, tmpHandle, 0);
    if (pTmpAddr == MAP_FAILED) {
        //Errorf("MemMapFile::Open fail mmap fail");
        close(tmpHandle);
        return false;
    }

    fileHandle_ = tmpHandle;
    pBase_ = pTmpAddr;
    filePath_ = file_path;
    return true;
}

uint8_t *MemMapFile::GetBaseAddr() {
    if (fileHandle_ < 0) {
        //Errorf("MemMapFile::GetBaseAddr fail");
        return nullptr;
    }
    return static_cast<uint8_t *>(pBase_);
}

bool MemMapFile::Sync() {
    if (msync(pBase_, fileSize_, MS_SYNC) != 0) {
        //Errorf("MemMapFile::Sync fail");
        return false;
    }
    return true;
}

bool MemMapFile::SyncPage(void *addr, size_t size) {
    if (msync(addr, size, MS_SYNC) != 0) {
        //Errorf("MemMapFile::Sync fail");
        return false;
    }
    return true;
}

bool MemMapFile::Grow(size_t growSize) {
    if (readOnly_)
        return false;

    size_t newSize = fileSize_ + growSize;
    if (ftruncate(fileHandle_, newSize) < 0) {
        return false;
    }

    void *pTmpAddr = mmap(NULL, newSize, (PROT_READ | PROT_WRITE), MAP_SHARED, fileHandle_, 0);
    if (pTmpAddr == MAP_FAILED) {
        //Errorf("MemMapFile::GrowFile mmap fail");
        return false;
    }

    munmap(pBase_, fileSize_);
    fileSize_ = newSize;
    pBase_ = pTmpAddr;
    return true;
}

void MemMapFile::Close() {
    if (pBase_ != nullptr) {
        Sync();
        if (munmap(pBase_, fileSize_) < 0) {
            //Errorf("MemMapFile::Close munmap fail");
        }

        pBase_ = nullptr;
    }

    if (fileHandle_ >= 0) {
        close(fileHandle_);
        fileHandle_ = -1;
    }
}

