//
// Created by zhangyongchang on 2019/11/29.
//

#ifndef EXCEL_ZIP_FILE_READER_H
#define EXCEL_ZIP_FILE_READER_H

#include <string>
#include <map>

#include <minizip/mz_compat.h>

#ifndef PATH_MAX
#define PATH_MAX 260
#endif

namespace xbrother {
namespace excel {
struct ZipFileEntryInfo {
  unz64_file_pos pos;
  unsigned long int uncompressed_size;
};

class ZipReader {
  public:
    ZipReader();

    ~ZipReader();

    bool open(const char *filename);

    void close();

    bool FileExist(const char *filename);

    unsigned long FileSize(const char *filename);

    bool GetFileData(const char *filename, unsigned char *buf, unsigned long &buf_size);

  private:
    std::map<std::string, ZipFileEntryInfo> files_;
    unzFile zip_file_;
};

} //excel
} //xbrother

#endif //EXCEL_ZIP_FILE_READER_H
