#include <string>

#include "../../file/b_file_csv.h"
using namespace xbrother::xboard;
int main() {
  IBFile *file = new BFileCsv();
  std::string strPath = "/home/xbrother/projects/xboard.v2/build/north/bnorth/test/file_test/file_test.csv";
  std::string strline;
  strline += "0\t";
  strline += "data.deviceID\t";
  strline += "data.spID\t";
  strline += "data.signalNum\t";
  strline += "data.valType\t";
  strline += "data.value\t";
  strline += "data.time\t";
  strline += "data.spDesc\t";
  file->Init();
  file->Save(strPath, strline);
  return 0;
}