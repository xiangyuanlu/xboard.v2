//
// Created by chenjiachuan on 2019/6/6.
//

#include "strings.h"
#include "Poco/StringTokenizer.h"
#include "Poco/NumberParser.h"
using namespace std;
using namespace Poco;

namespace xbrother{
    namespace util{
        std::vector<std::string> Split(const std::string &splitChar,const std::string &splitValue){
            Poco::StringTokenizer st(splitValue, splitChar, Poco::StringTokenizer::TOK_TRIM);
            vector<string> strings(st.count());
            int i=0;
            for(auto &s : st){
                strings[i++] = s;
            }
            return strings;
        }

    }
}
