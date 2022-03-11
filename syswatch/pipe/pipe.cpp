//
// Created by chenjiachuan on 2019/9/25.
//
#include "pipe.h"
#include <exception>
#include <unistd.h>
#include <errno.h>
#include <exception>

Pipe::Pipe(){
    int fds[2];
    int rc = pipe(fds);
    if (rc == 0) {
        _readfd = fds[0];
        _writefd = fds[1];
    }
}

Pipe::~Pipe(){
    closeRead();
    closeWrite();
}

void Pipe::close(CloseMode mode){
    switch (mode){
        case CLOSE_READ:
            closeRead();
            break;
        case CLOSE_WRITE:
            closeWrite();
            break;
        default:
            closeRead();
            closeWrite();
            break;
    }
}

int Pipe::writeBytes(const void* buffer, int length){
    int n;
    do{
        n = write(_writefd, buffer, length);
    }while (n < 0 && errno == EINTR);
    if (n >= 0)
        return n;
    else
        return 0;
}

int Pipe::readBytes(void* buffer, int length){
    int n;
    do{
        n = read(_readfd, buffer, length);
    }while (n < 0 && errno == EINTR);
    if (n >= 0)
        return n;
    else
        return 0;
}

int Pipe::readHandle() const{
    return _readfd;
}

int  Pipe::writeHandle() const{
    return _writefd;
}

void Pipe::closeRead(){
    if (_readfd != -1){
        ::close(_readfd);
        _readfd = -1;
    }
}

void Pipe::closeWrite(){
    if (_writefd != -1){
        ::close(_writefd);
        _writefd = -1;
    }
}