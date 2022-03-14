#include "file.h"
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
using namespace std;

namespace handy {

    Status file::getContent(const std::string &filename, std::string &cont) {
        int fd = open(filename.c_str(), O_RDONLY);
        if (fd < 0) {
            return Status::ioError("open", filename);
        }
        ExitCaller ec1([=] { close(fd); });
        char buf[4096];
        for (;;) {
            int r = read(fd, buf, sizeof buf);
            if (r < 0) {
                return Status::ioError("read", filename);
            } else if (r == 0) {
                break;
            }
            cont.append(buf, r);
        }
        return Status();
    }

Status file::appendWriteContent(const std::string &filename, const std::string &cont){
    int fd = open(filename.c_str(), O_WRONLY|O_APPEND|O_CREAT, S_IRUSR | S_IWUSR);
    if (fd < 0) {
        return Status::ioError("open", filename);
    }
    ExitCaller ec1([=]{ close(fd); });
    int r = write(fd, cont.data(), cont.size());
    if (r < 0) {
        return Status::ioError("write", filename);
    }
    return Status();
}

Status file::writeContent(const std::string& filename, const std::string& cont) {
    int fd = open(filename.c_str(), O_WRONLY|O_CREAT|O_TRUNC, S_IRUSR | S_IWUSR);
    if (fd < 0) {
        return Status::ioError("open", filename);
    }
    ExitCaller ec1([=]{ close(fd); });
    int r = write(fd, cont.data(), cont.size());
    if (r < 0) {
        return Status::ioError("write", filename);
    }
    return Status();
}

Status file::renameSave(const string& name, const string& tmpName, const string& cont) {
    Status s = writeContent(tmpName, cont);
    if (s.ok()) {
        unlink(name.c_str());
        s = renameFile(tmpName, name);
    }
    return s;
}

Status file::getChildren(const std::string& dir, std::vector<std::string>* result) {
    result->clear();
    DIR* d = opendir(dir.c_str());
    if (d == NULL) {
        return Status::ioError("opendir", dir);
    }
    struct dirent* entry;
    while ((entry = readdir(d)) != NULL) {
        result->push_back(entry->d_name);
    }
    closedir(d);
    return Status();
}

Status file::deleteFile(const string& fname) {
    if (unlink(fname.c_str()) != 0) {
        return Status::ioError("unlink", fname);
    }
    return Status();
}

Status file::createDir(const std::string& name) {
    if (mkdir(name.c_str(), 0755) != 0) {
        return Status::ioError("mkdir", name);
    }
    return Status();
}

Status file::deleteDir(const std::string& name) {
    if (rmdir(name.c_str()) != 0) {
        return Status::ioError("rmdir", name);
    }
    return Status();
}

Status file::getFileSize(const std::string& fname, uint64_t* size) {
    struct stat sbuf;
    if (stat(fname.c_str(), &sbuf) != 0) {
        *size = 0;
        return Status::ioError("stat", fname);
    } else {
        *size = sbuf.st_size;
    }
    return Status();
}

Status file::renameFile(const std::string& src, const std::string& target) {
    if (rename(src.c_str(), target.c_str()) != 0) {
        return Status::ioError("rename", src + " " + target);
    }
    return Status();
}

bool file::fileExists(const std::string& fname) {
    return access(fname.c_str(), F_OK) == 0;
}

bool file::dirExists(const std::string &path) {
    struct stat st;
    return stat(path.c_str(),&st) ==0;
}

int file::rm_dir(std::string dir_full_path){
        DIR* dirp = opendir(dir_full_path.c_str());
        if(!dirp){
            return -1;
        }
        struct dirent *dir;
        struct stat st;
        while((dir = readdir(dirp)) != NULL){
            if(strcmp(dir->d_name,".") == 0
               || strcmp(dir->d_name,"..") == 0)
            {
                continue;
            }
            std::string sub_path = dir_full_path + '/' + dir->d_name;
            if(lstat(sub_path.c_str(),&st) == -1){
                continue;
            }
            if(S_ISDIR(st.st_mode)){
                if(rm_dir(sub_path) == -1) // 如果是目录文件，递归删除
                {
                    closedir(dirp);
                    return -1;
                }
                rmdir(sub_path.c_str());
            }
            else if(S_ISREG(st.st_mode)){
                unlink(sub_path.c_str());     // 如果是普通文件，则unlink
            }
            else{
                continue;
            }
        }
        if(rmdir(dir_full_path.c_str()) == -1)//delete dir itself.
        {
            closedir(dirp);
            return -1;
        }
        closedir(dirp);
        return 0;
    }

}
