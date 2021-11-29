//
// Created by zhangyongchang on 2019/11/29.
//

#include "excel_reader.h"

#include <stdexcept>
#include <exception>
#include <math.h>

namespace xbrother {
namespace excel {
ExcelSheet::ExcelSheet() :
  sheet_id_(0),
  visible_(true),
  dimension_() {

}

ExcelSheet::~ExcelSheet() {

}

bool ExcelSheet::visible() {
  return visible_;
}

const std::string &ExcelSheet::getName() {
  return name_;
}

Range &ExcelSheet::getDimension() {
  return dimension_;
}

Cell *ExcelSheet::getCell(int row, int col) {
  if (row < dimension_.firstRow || row > dimension_.lastRow)
    return nullptr;
  if (col < dimension_.firstCol || col > dimension_.lastCol)
    return nullptr;

  return cells_[toIndex(row, col)];
}

int ExcelSheet::toIndex(int row, int col) {
  return (row - 1) * (dimension_.lastCol - dimension_.firstCol + 1) + (col - dimension_.firstCol);
}

ExcelReader::ExcelReader() {

}

ExcelReader::~ExcelReader() {
  close();
}

bool ExcelReader::open(const char *filename) {
  if (!zip_reader_.open(filename))
    return false;
  readWorkBook("xl/workbook.xml");
  readWorkBookRels("xl/_rels/workbook.xml.rels");
  readSharedStrings("xl/sharedStrings.xml");
  readStyles("styles.xml");
  for (auto &s : sheets_) {
    if (!readSheet(s)) {
      return false;
      //std::string err = "sheetName:" + s.getName() + " bad format";
      //throw std::invalid_argument(err);
    }
  }
  return true;
}

void ExcelReader::close() {
  zip_reader_.close();
}

ExcelSheet *ExcelReader::getSheet(const char *name) {
  for (ExcelSheet &sh : sheets_) {
    if (sh.name_ == name)
      return &sh;
  }

  return nullptr;
}

std::vector<ExcelSheet> &ExcelReader::sheets() {
  return sheets_;
}

bool ExcelReader::readWorkBook(const char *filename) {
  tinyxml2::XMLDocument doc;
  tinyxml2::XMLElement *e = nullptr;

  if (!readXML(filename, doc)) {
    return false;
  }

  //解析文件
  e = doc.FirstChildElement("workbook");
  if (e == nullptr) {
    return false;
  }
  e = e->FirstChildElement("sheets");
  if (e == nullptr) {
    return false;
  }
  e = e->FirstChildElement("sheet");
  if (e == nullptr) {
    return false;
  }
  while (e) {
    ExcelSheet s;
    s.name_ = e->Attribute("name");
    s.rid_ = e->Attribute("r:id");
    s.sheet_id_ = e->IntAttribute("sheetId");
    s.visible_ = (e->Attribute("state") && !strcmp(e->Attribute("state"), "hidden"));
    sheets_.push_back(s);

    e = e->NextSiblingElement("sheet");
  }
  return true;
}

void ExcelReader::readWorkBookRels(const char *filename) {
  tinyxml2::XMLDocument doc;
  const char *rid;
  if (!readXML(filename, doc)) return;
  tinyxml2::XMLElement *e = doc.FirstChildElement("Relationships");
  e = e->FirstChildElement("Relationship");
  while (e) {
    rid = e->Attribute("Id");
    for (ExcelSheet &sheet : sheets_) {
      if (sheet.rid_ == rid) {
        sheet.path_ = "xl/" + std::string(e->Attribute("Target"));
        break;
      }
    }
    e = e->NextSiblingElement("Relationship");
  }
}

void ExcelReader::readSharedStrings(const char *filename) {
  tinyxml2::XMLDocument doc;

  if (!readXML(filename, doc)) return;

  tinyxml2::XMLElement *e;
  e = doc.FirstChildElement("sst");
  if (e == nullptr) return;
  e = e->FirstChildElement("si");
  if (e == nullptr) return;

  tinyxml2::XMLElement *t, *r;
  int i = 0;

  while (e) {
    t = e->FirstChildElement("t");
    ++i;
    if (t) {
      const char *text = t->GetText();
      shared_string_.emplace_back(text);
    } else {
      r = e->FirstChildElement("r");
      std::string value;
      while (r) {
        t = r->FirstChildElement("t");
        if (t->GetText()) {
          value += t->GetText();
        }
        r = r->NextSiblingElement("r");
      }
      shared_string_.push_back(value);
    }
    e = e->NextSiblingElement("si");
  }
}

void ExcelReader::readStyles(const char *filename) {
  tinyxml2::XMLDocument doc;

  readXML(filename, doc);
}

bool ExcelReader::readSheet(ExcelSheet &sh) {
  tinyxml2::XMLDocument doc;
  tinyxml2::XMLElement *root, *row, *c, *v, *d;
  if (!readXML(sh.path_.c_str(), doc)) {
    return false;
  }
  root = doc.FirstChildElement("worksheet");
  if (root == nullptr) return false;
  d = root->FirstChildElement("dimension");
  if (d)
    parseRange(d->Attribute("ref"), sh.dimension_);
  row = root->FirstChildElement("sheetData");
  row = row->FirstChildElement("row");
  int cell_size =
    (sh.dimension_.lastCol - sh.dimension_.firstCol + 1) * (sh.dimension_.lastRow - sh.dimension_.firstRow + 1);
  sh.cells_.resize(cell_size);
  while (row) {
    int rowIdx = row->IntAttribute("r");
    c = row->FirstChildElement("c");
    while (c) {
      int colIdx = 0;
      parseCell(c->Attribute("r"), rowIdx, colIdx);
      int index = sh.toIndex(rowIdx, colIdx);
      const char *s, *t;
      v = c->FirstChildElement("v");
      t = c->Attribute("t");
      Cell *cell = new Cell;
      if (v) {
        s = v->GetText();
        if (s) {
          if (t && !strcmp(t, "s")) {
            cell->value = shared_string_[atoi(s)];
            cell->type = "string";
          } else {
            cell->type = "unknow";
            cell->value = s;
          }
        }
      }
      if (index < cell_size) {
        sh.cells_[index] = cell;
      }
      c = c->NextSiblingElement("c");
    }
    row = row->NextSiblingElement("row");
  }
  return true;
}

void ExcelReader::parseCell(const std::string &value, int &row, int &col) {
  int index = 0;
  int arr[10];

  col = 0;

  while (index < (int) value.length()) {
    if (isdigit(value[index])) break;
    arr[index] = value[index] - 'A' + 1;
    index++;
  }

  for (int i = 0; i < index; i++) {
    col += (int) (arr[i] * pow(26, index - i - 1));
  }

  row = atoi(value.c_str() + index);
}

void ExcelReader::parseRange(const std::string &value, Range &range) {
  int index = value.find_first_of(':');

  if (index != -1) {
    parseCell(value.substr(0, index), range.firstRow, range.firstCol);
    parseCell(value.substr(index + 1), range.lastRow, range.lastCol);
  } else {
    parseCell(value, range.firstRow, range.firstCol);
    range.lastCol = range.firstCol;
    range.lastRow = range.firstRow;
  }
}

bool ExcelReader::readXML(const char *filename, tinyxml2::XMLDocument &doc) {
  unsigned char *buf = nullptr;
  unsigned long buf_size = 0;

  //读取文件
  if (!zip_reader_.FileExist(filename)) {
    return false;
  }
  buf_size = zip_reader_.FileSize(filename);
  if (buf_size == 0) {
    return false;
  }
  buf_size += 2;
  buf = new unsigned char[buf_size];
  if (!zip_reader_.GetFileData(filename, buf, buf_size)) {
    delete[](buf);
    return false;
  }
  doc.Parse((const char *) buf, buf_size);
  delete[](buf);

  return true;
}
} //excel
} //xbrother