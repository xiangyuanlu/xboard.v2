#include <stdio.h>
#include <fstream>
#include <iostream>
#include <linux/types.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <linux/i2c-dev.h>
#include "i2cbusses.h"

#include "eeprom.h"
#include "encrypt/Encrypt.h"

#define I2C_BUS            1
#define I2C_FILENAME       "/dev/i2c-1"
#define EEPROM_BLOCK1_ADDR 0x50
#define EEPROM_BLOCK2_ADDR 0x51
#define BLOCK_SIZE         0x100

using namespace std;

int ReadEncData(int f_lseek, int f_r_len, unsigned char *pvalue){
	int file;
	int force = 1;
	char filename[20];
	int res = 0;
	int i = 0;
	///////////////////////////////////////////////////////////////////
	file = open_i2c_dev(I2C_BUS, filename, sizeof(filename), 0);
	if (file < 0 || set_slave_addr(file, EEPROM_BLOCK1_ADDR, force)){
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
	if (file < 0 || set_slave_addr(file, EEPROM_BLOCK2_ADDR, force)){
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

void format_show(int addr, const unsigned char* pvalue, int len){
	int i;
	for(i=0; i <len; ++i ){
		if(i%16 ==0) printf("\n0x%02x:",addr+i);
		printf("%02x ",pvalue[i]);

	}
	printf("\n");

}

int GetEnryptRslt(ENCRYPT_RSLT_STRU *pEncryptRslt, unsigned char *recvbuf, int pos) {

	int cur_pos = pos;
	memcpy(&pEncryptRslt->ulAesEncryptLen,recvbuf+cur_pos,4);

	cur_pos += 4;
	memcpy((unsigned char *)(&pEncryptRslt->aucAesEncrypt),recvbuf+cur_pos,pEncryptRslt->ulAesEncryptLen);
	cur_pos += pEncryptRslt->ulAesEncryptLen;

	memcpy((unsigned char *)(&pEncryptRslt->ulRsaPubKeyLen),recvbuf+cur_pos,4);
	cur_pos +=4;
	memcpy((unsigned char *)(&pEncryptRslt->aucRsaPubKey),recvbuf+cur_pos,pEncryptRslt->ulRsaPubKeyLen);
	cur_pos += pEncryptRslt->ulRsaPubKeyLen;

	memcpy((unsigned char *)(&pEncryptRslt->ulRsaEncryptLen),recvbuf+cur_pos,4);
	cur_pos +=4;
	memcpy((unsigned char *)(&pEncryptRslt->aucRsaEncrypt),recvbuf+cur_pos,pEncryptRslt->ulRsaEncryptLen);
	cur_pos += pEncryptRslt->ulRsaEncryptLen;
	return 0;
}

int GetSN(std::string &sn) {
	unsigned char value[512] = {0};
	int r = ReadEncData(0, 512, value);
	if (r != 0){
		return 1;
	}
	ENCRYPT_RSLT_STRU e;
	DECRYPT_RSLT_STRU d;
	r = GetEnryptRslt(&e, value, SN_LEN);
	if (r != 0){
		return 1;
	}
	r = DeCrypt(&e, &d);
	if (r != 0){
		return 1;
	}
	//format_show(0, value, 512);
	unsigned char s[SN_LEN] = {0};
	memcpy(s, value, SN_LEN);
	if (memcmp(s, d.aucDecrypt, SN_LEN) != 0){
		return 1;
	}

	sn.append((char*)s, SN_LEN);
	return 0;
}

bool CheckAuth(const std::string &keyPath) {
	std::string sn;
	int r = GetSN(sn);
	if (r != 0){
		return false;
	}
	std::string keyFile = keyPath + "/" + sn +".key";
	FILE *fp;
	if ((fp=fopen(keyFile.c_str(), "r")) == NULL){
		return false;
	}
	fseek(fp, 0, SEEK_END);
	long lsize = ftell(fp);
	unsigned char *key = (unsigned char*) malloc(lsize+1);
	rewind(fp);
	fread(key, sizeof(unsigned char), lsize, fp);
	key[lsize] = '\0';

	//format_show(0, key, 512);

	ENCRYPT_RSLT_STRU ek;
	DECRYPT_RSLT_STRU dk;

	r = GetEnryptRslt(&ek, key, 0);
	if (r != 0){
		free(key);
		return false;
	}
	r = DeCrypt(&ek, &dk);
	if (r != 0){
		free(key);
		return false;
	}

	if (memcmp(dk.aucDecrypt, sn.c_str(), SN_LEN) != 0){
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
