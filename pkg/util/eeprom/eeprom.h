#pragma once

#include <string>

#include "./linux/i2c-dev.h"
#include "encrypt/Encrypt.h"

#define SN_LEN 20

int ReadEncData(int f_lseek, int f_r_len, unsigned char *pvalue);

void format_show(int addr, const unsigned char *pvalue, int len);

int GetEnryptRslt(ENCRYPT_RSLT_STRU *pEncryptRslt, unsigned char *recvbuf, int pos);

int GetSN(std::string &sn);

bool CheckAuth(const std::string &keyPath);
