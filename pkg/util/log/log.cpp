#include "log.h"
#include "glog/logging.h"
#include <cstring>
#include <utility>
#include <stdarg.h>
#include <atomic>
#include <iostream>
#include <functional>
#include "Poco/DirectoryIterator.h"
#include <algorithm>
#include <mutex>

using namespace std;
using namespace google;
using namespace xbrother::util;
using namespace Poco;
//using namespace handy;

namespace xbrother{
    log& log::getLog(){
        static log glog;
        return glog;
    }

    void log::installLog(const std::string &dir,logLevel level,bool stderr,int size,int num,int bufsecs,string modelName){
        FLAGS_log_dir = dir;
        FLAGS_logtostderr = stderr;
        FLAGS_max_log_size = size;
        FLAGS_logbufsecs=bufsecs;
        //同时glog的日志级别
        switch(level){
            case FATAL:
                FLAGS_minloglevel = google::FATAL;
                break;
            case ERROR:
                FLAGS_minloglevel = google::ERROR;
                break;
            case WARNING:
                FLAGS_minloglevel = google::WARNING;
                break;
            case DEBUG:
            case INFO:
                FLAGS_minloglevel = google::INFO;
                break;
        }
        m_modelName = modelName;
        m_level = level;
        m_num = num;
        m_dir = dir;
        clearLog();
    }

    //日志的信息处理，主要根据信息读取环境
    void log::proSignal(int sig) {
        return;
    }

    void log::clearLog() {
        static std::mutex lock;
        std::lock_guard<std::mutex> glock(lock);
        try{
            if(m_dir ==""){
                return;
            }
            vector<fileItem> files;
            Poco::DirectoryIterator iter(m_dir);
            Poco::DirectoryIterator end;
            while(iter != end ){
                if( iter->isLink() || !iter->isFile() || iter->path().find(m_modelName) == string::npos){
                    iter++;
                    continue;
                }
                fileItem item;
                item.createTime_ =iter->created();
                item.fileName_=iter->path();
                files.push_back(item);
                iter++;
            }
            //文件个数小于设定值
            if(files.size()<=m_num){
                return;
            }
            std::sort(files.begin(),files.end(),[](const fileItem &a,const fileItem &b){
                return a.createTime_< b.createTime_;
            });
            for(int i=0;i<files.size()-m_num;i++){
                Poco::File tmp(files[i].fileName_);
                tmp.remove();
            }
        }catch (exception &e){
            std::cout<<"pro log file fail err:"<<e.what()<<std::endl;
        }catch (...){
            std::cout<<"unkown exception"<<std::endl;
        }
    }

    void log::logv(logLevel level,const char *file, int line, const char *fmt...){
        if(level < m_level){
            return;
        }
        char buffer[2 * 1024]={};
        char *p = buffer;
        char *limit = buffer + sizeof(buffer);
        try {
          va_list args;
          va_start(args, fmt);
          p += vsnprintf(p, limit-p, fmt, args);
          va_end(args);
        } catch (...) {
          return;
        }
        p = std::min(p, limit - 2);
        while (*--p == '\n') {
        }
        *++p = '\n';
        *++p = '\0';
        //日志的计数
        static uint32_t appendLogSize(0);
        //默认为10000条
        if(appendLogSize>=1000){
            appendLogSize =0;
            clearLog();
        }
        switch (level){
            case DEBUG:
            case INFO:
                LogMessage(file, line, google::GLOG_INFO).stream() << buffer;
                appendLogSize++;
                break;
            case WARNING:
                LogMessage(file, line, google::GLOG_WARNING).stream() << buffer;
                appendLogSize++;
                break;
            case ERROR:
                LogMessage(file, line, google::GLOG_ERROR).stream() << buffer;
                appendLogSize++;
                break;
            case FATAL:
                LogMessage(file, line, google::GLOG_FATAL).stream() << buffer;
                appendLogSize++;
            default:
                LogMessage(file, line, google::GLOG_INFO).stream() << buffer;
                appendLogSize++;
        }
    }
}

