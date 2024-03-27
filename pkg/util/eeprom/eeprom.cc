#include "eeprom.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/types.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include <fstream>
#include <iostream>

#include "encrypt/Encrypt.h"
#include "i2cbusses.h"
#include "log/log.h"

#define I2C_BUS 1
#define I2C_FILENAME "/dev/i2c-1"
#define EEPROM_BLOCK1_ADDR 0x50
#define EEPROM_BLOCK2_ADDR 0x51
#define BLOCK_SIZE 0x100

using namespace std;
// using namespace xbrother;

const char *publicKey =
    "-----BEGIN PUBLIC KEY-----\n\
MIGfMA0GCSqGSIb3DQEBAQUAA4GNADCBiQKBgQCV6k1ibUm3fUwKiR2CErpjxv2L\n\
pQ9+uKdYggo1nk2Qbohzj8E2nFCY8DwnI9EkUyg2rVkktDjfy4I78Tu5f5+KQMFi\n\
nUfbR6tQoPXzgCfKRkKdEYXXnsj6eXgj8ILlklbKdm8hUErkhkoBXkO0UsohsgOq\n\
WIhV++3nEt3gtFiAowIDAQAB\n\
-----END PUBLIC KEY-----";

int ReadEncData(int f_lseek, int f_r_len, unsigned char *pvalue) {
  int file;
  int force = 1;
  char filename[20];
  int res = 0;
  int i = 0;
  ///////////////////////////////////////////////////////////////////
  file = open_i2c_dev(I2C_BUS, filename, sizeof(filename), 0);
  if (file < 0 || set_slave_addr(file, EEPROM_BLOCK1_ADDR, force)) {
    return 1;
  }

  for (res = 0; res < BLOCK_SIZE; res += i) {
    i = i2c_smbus_read_i2c_block_data(file,
                                      res, 32, pvalue + res);
    if (i <= 0) {
      res = i;
      break;
    }
  }

  close(file);
  ///////////////////////////////////////////////////////////////////
  file = open_i2c_dev(I2C_BUS, filename, sizeof(filename), 0);
  if (file < 0 || set_slave_addr(file, EEPROM_BLOCK2_ADDR, force)) {
    return 1;
  }

  for (res = 0, i = 0; res < BLOCK_SIZE; res += i) {
    i = i2c_smbus_read_i2c_block_data(file,
                                      res, 32, pvalue + res + BLOCK_SIZE);
    if (i <= 0) {
      res = i;
      break;
    }
  }

  close(file);
  return 0;
}

void format_show(int addr, const unsigned char *pvalue, int len) {
  int i;
  for (i = 0; i < len; ++i) {
    if (i % 16 == 0) printf("\n0x%02x:", addr + i);
    printf("%02x ", pvalue[i]);
  }
  printf("\n");
}

int GetEnryptRslt(ENCRYPT_RSLT_STRU *pEncryptRslt, unsigned char *recvbuf, int pos) {
  int cur_pos = pos;
  memcpy(&pEncryptRslt->ulAesEncryptLen, recvbuf + cur_pos, 4);

  cur_pos += 4;
  memcpy((unsigned char *)(&pEncryptRslt->aucAesEncrypt), recvbuf + cur_pos, pEncryptRslt->ulAesEncryptLen);
  cur_pos += pEncryptRslt->ulAesEncryptLen;

  memcpy((unsigned char *)(&pEncryptRslt->ulRsaPubKeyLen), recvbuf + cur_pos, 4);
  cur_pos += 4;
  memcpy((unsigned char *)(&pEncryptRslt->aucRsaPubKey), recvbuf + cur_pos, pEncryptRslt->ulRsaPubKeyLen);
  cur_pos += pEncryptRslt->ulRsaPubKeyLen;

  memcpy((unsigned char *)(&pEncryptRslt->ulRsaEncryptLen), recvbuf + cur_pos, 4);
  cur_pos += 4;
  memcpy((unsigned char *)(&pEncryptRslt->aucRsaEncrypt), recvbuf + cur_pos, pEncryptRslt->ulRsaEncryptLen);
  cur_pos += pEncryptRslt->ulRsaEncryptLen;
  return 0;
}

int GetNewSN(std::string &sn) {
  unsigned char decryptMsg[128] = {0};
  unsigned char eeprom[512] = {0};
  int r = ReadEncData(0, 512, eeprom);
  if (r != 0) {
    return 1;
  }
  BIO *bio = NULL;
  RSA *publicRsa = NULL;
  if ((bio = BIO_new_mem_buf((void *)publicKey, -1)) == NULL) {
    // SPDLOG_ERROR("BIO_new_mem_buf publicKey error");
    return -1;
  }

  if ((publicRsa = PEM_read_bio_RSA_PUBKEY(bio, NULL, NULL, NULL)) == NULL) {
    // SPDLOG_ERROR("PEM_read_bio_RSA_PUBKEY error");
    BIO_free_all(bio);
    return -2;
  }
  BIO_free_all(bio);

  int mun =
      RSA_public_decrypt(128, eeprom, decryptMsg, publicRsa, RSA_PKCS1_PADDING);

  if (mun < 0) {
    // SPDLOG_ERROR("RSA_public_decrypt error");
    return -3;
  }
  // check
  if ((decryptMsg[0] != 'X') && (decryptMsg[1] != 'B') &&
      (decryptMsg[2] != 'R') && (decryptMsg[3] != 'O')) {
    return -4;
  }
  int snLen = 32;
  for (int i = 31; i >= 0; i--) {
    if (decryptMsg[i] != 0) {
      break;
    }
    snLen--;
  }

  sn = string((((char *)decryptMsg) + 4), snLen);
  return 0;
}

int GetSN(std::string &sn) {
  if (GetNewSN(sn) == 0) {
    return 0;
  }
  unsigned char value[512] = {0};
  int r = ReadEncData(0, 512, value);
  if (r != 0) {
    return 1;
  }
  ENCRYPT_RSLT_STRU e;
  DECRYPT_RSLT_STRU d;
  r = GetEnryptRslt(&e, value, SN_LEN);
  if (r != 0) {
    return 1;
  }
  r = DeCrypt(&e, &d);
  if (r != 0) {
    return 1;
  }
  // format_show(0, value, 512);
  unsigned char s[SN_LEN] = {0};
  memcpy(s, value, SN_LEN);
  if (memcmp(s, d.aucDecrypt, SN_LEN) != 0) {
    return 1;
  }

  sn.append((char *)s, SN_LEN);
  return 0;
}

bool CheckAuth(const std::string &keyPath) {
  std::string sn;
  int r = GetSN(sn);
  if (r != 0) {
    Error("CheckAuth fail, GetSN fail");
    return false;
  }
  char path[128] = {0};
  sprintf(path, "%s/%s.key", keyPath.c_str(), sn.c_str());
  FILE *fp;
  if ((fp = fopen((const char *)path, "r")) == NULL) {
    Error("CheckAuth fail, Get key fail");
    return false;
  }
  fseek(fp, 0, SEEK_END);
  long lsize = ftell(fp);
  unsigned char *key = (unsigned char *)malloc(lsize + 1);
  rewind(fp);
  fread(key, sizeof(unsigned char), lsize, fp);
  key[lsize] = '\0';

  // format_show(0, key, 512);

  ENCRYPT_RSLT_STRU ek;
  DECRYPT_RSLT_STRU dk;

  r = GetEnryptRslt(&ek, key, 0);
  if (r != 0) {
    Error("CheckAuth fail, GetEnryptRslt fail");
    free(key);
    return false;
  }
  r = DeCrypt(&ek, &dk);
  if (r != 0) {
    Error("CheckAuth fail, DeCrypt fail");
    free(key);
    return false;
  }

  if (memcmp(dk.aucDecrypt, sn.c_str(), SN_LEN) != 0) {
    Error("CheckAuth fail, memcmp fail");
    free(key);
    return false;
  }

  free(key);
  return true;
}

#if 0

int main(int argc, char *argv[]) {
	unsigned char value[512] = {0};
	ReadEncData(0, 512, value);
	format_show(0, value, 512);
	return 0;
}
#endif
