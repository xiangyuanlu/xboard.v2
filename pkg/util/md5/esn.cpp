#include "esn.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

const char *publicKey =
    "-----BEGIN PUBLIC KEY-----\n\
MIGfMA0GCSqGSIb3DQEBAQUAA4GNADCBiQKBgQCV6k1ibUm3fUwKiR2CErpjxv2L\n\
pQ9+uKdYggo1nk2Qbohzj8E2nFCY8DwnI9EkUyg2rVkktDjfy4I78Tu5f5+KQMFi\n\
nUfbR6tQoPXzgCfKRkKdEYXXnsj6eXgj8ILlklbKdm8hUErkhkoBXkO0UsohsgOq\n\
WIhV++3nEt3gtFiAowIDAQAB\n\
-----END PUBLIC KEY-----";

HwESN::HwESN() { CheckSN(); }

HwESN::~HwESN() {

}

int eeprom_write(int fd, unsigned int addr, unsigned int offset,
                 unsigned char *buf, unsigned char len) {
  struct i2c_rdwr_ioctl_data msg_rdwr;
  struct i2c_msg i2cmsg;
  int i;
  char _buf[MAX_BYTES + 1];

  if (len > MAX_BYTES) {
    return -1;
  }

  if (len + offset > 256) {
    return -1;
  }

  _buf[0] = offset;         /* _buf[0] is the offset into the eeprom page! */
  for (i = 0; i < len; i++) /* copy buf[0..n] -> _buf[1..n+1] */
    _buf[1 + i] = buf[i];

  msg_rdwr.msgs = &i2cmsg;
  msg_rdwr.nmsgs = 1;

  i2cmsg.addr = addr;
  i2cmsg.flags = 0;
  i2cmsg.len = 1 + len;
  i2cmsg.buf = (unsigned char *)_buf;

  if ((i = ioctl(fd, I2C_RDWR, &msg_rdwr)) < 0) {
    return -1;
  }

  return 0;
}

/* read len bytes stored in eeprom at address addr, offset offset in array buf
 */
/* return -1 on error, 0 on success */
int eeprom_read(int fd, unsigned int addr, unsigned int offset,
                unsigned char *buf, unsigned char len) {
  struct i2c_rdwr_ioctl_data msg_rdwr;
  struct i2c_msg i2cmsg;
  int i;

  if (len > MAX_BYTES) {
    fprintf(stderr, "I can only write MAX_BYTES bytes at a time!\n");
    return -1;
  }

  if (eeprom_write(fd, addr, offset, NULL, 0) < 0) return -1;

  msg_rdwr.msgs = &i2cmsg;
  msg_rdwr.nmsgs = 1;

  i2cmsg.addr = addr;
  i2cmsg.flags = I2C_M_RD;
  i2cmsg.len = len;
  i2cmsg.buf = buf;

  if ((i = ioctl(fd, I2C_RDWR, &msg_rdwr)) < 0) {
    return -1;
  }

  return 0;
}
int HwESN::E2promRead(unsigned int addr, unsigned char *buffer, int length) {
  int fd = open(DEFAULT_I2C_BUS, O_RDWR);
  if (fd < 0) return -1;

  int num = length / MAX_BYTES;
  int rc;
  for (int i = 0; i < num; i++) {
    rc =
        eeprom_read(fd, addr, i * MAX_BYTES, buffer + i * MAX_BYTES, MAX_BYTES);
    if (rc) {
      break;
    }
  }
  close(fd);

  return rc;
}
int HwESN::CheckSN() {
  SN = "";
  mac0 = "";
  mac1 = "";
  unsigned char eeprom[128];
  unsigned char decryptMsg[128];
  HwESN::E2promRead(0x50, eeprom, 128);

  BIO *bio = NULL;
  RSA *publicRsa = NULL;
  if ((bio = BIO_new_mem_buf((void *)publicKey, -1)) == NULL) {
    // SPDLOG_ERROR("BIO_new_mem_buf publicKey error");
    return -1;
  }

  if ((publicRsa = PEM_read_bio_RSA_PUBKEY(bio, NULL, NULL, NULL)) == NULL) {
    // SPDLOG_ERROR("PEM_read_bio_RSA_PUBKEY error");
    return -2;
  }
  BIO_free_all(bio);

  int mun =
      RSA_public_decrypt(128, eeprom, decryptMsg, publicRsa, RSA_PKCS1_PADDING);

  if (mun < 0) {
    // SPDLOG_ERROR("RSA_public_decrypt error");
    return -3;
  }
  RSA_free(publicRsa);
  // check
  if ((decryptMsg[0] != 'X') && (decryptMsg[0] != 'B') &&
      (decryptMsg[0] != 'R') && (decryptMsg[0] != 'O')) {
    return -4;
  }
  int snLen = 32;
  for (int i = 31; i >= 0; i--) {
    if (decryptMsg[i] != 0) {
      break;
    }
    snLen--;
  }
  SN = string(((char *)decryptMsg), snLen);
  if (SN.empty() == false) {
    SN = SN.substr(4);
  }

  char macBuf[32];

  sprintf(macBuf, "%02X:%02X:%02X:%02X:%02X:%02X", decryptMsg[32],
          decryptMsg[33], decryptMsg[34], decryptMsg[35], decryptMsg[36],
          decryptMsg[37]);

  if (strcmp(macBuf, "FF:FF:FF:FF:FF:FF") != 0) {
    mac0 = string(macBuf, 17);
  }

  sprintf(macBuf, "%02X:%02X:%02X:%02X:%02X:%02X", decryptMsg[38],
          decryptMsg[39], decryptMsg[40], decryptMsg[41], decryptMsg[42],
          decryptMsg[43]);

  if (strcmp(macBuf, "FF:FF:FF:FF:FF:FF") != 0) {
    mac1 = string(macBuf, 17);
  }
  return 0;
}

int HwESN::GetSN(string &sn) {
  if (SN.length() <= 0) {
    return -1;
  }
  sn = SN;
  return 0;
}

string &HwESN::GetMAC(int n) {
  if (n == 0) {
    return mac0;
  } else if (n == 1) {
    return mac1;
  }
  return mac0;
}
