#include <map>
#include <string>
#include <vector>

unsigned short TwoHexCharToChar(char ch1, char ch2);
void InvertUint8(unsigned char *DesBuf, unsigned char *SrcBuf);
void InvertUint16(unsigned short *DesBuf, unsigned short *SrcBuf);
int make_array(const std::string &value, bool b_hex,
               std::vector<unsigned char> &buf);
int Asciival(int val);
char HexTOChar(uint8_t ch);
bool Contain(const std::string &src, const std::string &patten);
std::vector<std::string> Split(const std::string &str,
                               const std::string &pattern, int n);
std::string Replace(const std::string &srcStr, const std::string &srcPattern,
                    const std::string &destPatten);
void SplitStringToMap(const std::string &src, char first, char second,
                      std::map<std::string, std::string> &kv);