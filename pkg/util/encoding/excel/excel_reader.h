//
// Created by zhangyongchang on 2019/11/29.
//

#ifndef EXCEL_EXCEL_READER_H
#define EXCEL_EXCEL_READER_H

#include <string>
#include <vector>

#include <tinyxml2/tinyxml2.h>

#include "zip_reader.h"

namespace xbrother {
namespace excel {

struct Cell {
  std::string value;
  std::string type;
};

struct Range {
  int firstRow;
  int lastRow;
  int firstCol;
  int lastCol;
};

class ExcelSheet {
  public:
    ExcelSheet();

    ~ExcelSheet();

    bool visible();

    const std::string &getName();

    Range &getDimension();

    Cell *getCell(int row, int col);

  private:
    friend class ExcelReader;

    int toIndex(int row, int col);

    int sheet_id_;
    bool visible_;
    Range dimension_;
    std::string rid_;
    std::string path_;
    std::string name_;
    std::vector<Cell *> cells_;
};

class ExcelReader {
  public:
    ExcelReader();

    ~ExcelReader();

    bool open(const char *filename);

    void close();

    ExcelSheet *getSheet(const char *name);

    std::vector<ExcelSheet> &sheets();

  private:
    bool readWorkBook(const char *filename);

    void readWorkBookRels(const char *filename);

    void readSharedStrings(const char *filename);

    void readStyles(const char *filename);

    bool readSheet(ExcelSheet &sh);

    void parseCell(const std::string &value, int &row, int &col);

    void parseRange(const std::string &value, Range &range);

    bool readXML(const char* filename, tinyxml2::XMLDocument& doc);

    ZipReader zip_reader_;
    std::vector<std::string> shared_string_;
    std::vector<ExcelSheet> sheets_;
};

} //excel
} //xbrother

#endif //EXCEL_EXCEL_READER_H
