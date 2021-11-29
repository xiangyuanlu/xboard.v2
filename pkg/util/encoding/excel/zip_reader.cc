//
// Created by zhangyongchang on 2019/11/29.
//

#include "zip_reader.h"

namespace xbrother {
namespace excel {

ZipReader::ZipReader() :
  zip_file_(nullptr) {

}

ZipReader::~ZipReader() {
  close();
}

bool ZipReader::open(const char *filename) {
  close();
  //打开Zip文件
  zip_file_ = unzOpen64(filename);
  if (!zip_file_) {
    return false;
  }

  //获取文件信息
  std::string currentFileName;
  char szCurrentFileName[PATH_MAX] = {};
  unz_global_info64 ginfo;
  int err = unzGetGlobalInfo64(zip_file_, &ginfo);
  if (err != MZ_OK) {
    return false;
  }
  for (int i = 0; i < ginfo.number_entry; i++) {
    unz_file_info64 fileInfo;
    unzGetCurrentFileInfo64(zip_file_, &fileInfo, szCurrentFileName, sizeof(szCurrentFileName) - 1,
                            nullptr, 0, nullptr, 0);
    currentFileName = szCurrentFileName;
    unz64_file_pos posInfo;
    if (unzGetFilePos64(zip_file_, &posInfo) == UNZ_OK) {
      ZipFileEntryInfo entry;
      entry.pos = posInfo;
      entry.uncompressed_size = (unsigned long int) fileInfo.uncompressed_size;
      files_[currentFileName] = entry;
    }
    unzGoToNextFile(zip_file_);
  }
  return true;
}

void ZipReader::close() {
  if (zip_file_) {
    unzClose(zip_file_);
    zip_file_ = nullptr;
  }
  files_.clear();
}

bool ZipReader::GetFileData(const char *filename, unsigned char *buf, unsigned long &buf_size) {
  if (zip_file_ == nullptr) {
    buf_size = 0;
    return false;
  }

  //检查文件是否存在
  auto it = files_.find(filename);
  if (it == files_.end()) {
    buf_size = 0;
    return false;
  }
  ZipFileEntryInfo fileInfo = it->second;
  if (buf_size < fileInfo.uncompressed_size) {
    buf_size = fileInfo.uncompressed_size;
    return false;
  }
  buf_size = fileInfo.uncompressed_size;

  //定位到文件位置
  int nRet = unzGoToFilePos64(zip_file_, &fileInfo.pos);
  if (UNZ_OK != nRet) {
    return false;
  }
  //打开文件并读取内容
  nRet = unzOpenCurrentFile(zip_file_);
  if (UNZ_OK != nRet) {
    return false;
  }
  unzReadCurrentFile(zip_file_, buf, fileInfo.uncompressed_size);

  //关闭打开的文件
  unzCloseCurrentFile(zip_file_);

  return true;
}

bool ZipReader::FileExist(const char *filename) {
  return (files_.find(filename) != files_.end());
}

unsigned long ZipReader::FileSize(const char *filename) {
  //检查文件是否存在
  auto it = files_.find(filename);
  if (it == files_.end()) {
    return 0;
  }
  return it->second.uncompressed_size;
}
} //excel
} //xbrother