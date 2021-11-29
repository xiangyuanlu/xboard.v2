#pragma once

#if defined(_WIN32) && defined(_MSC_VER)
# if defined(ENCRYPT_STATIC)
#  define ENCRYPT_PUBLIC_FUNCTION
# else
# if defined(ENCRYPT_BUILD_DLL)
#  define ENCRYPT_PUBLIC_FUNCTION __declspec(dllexport)
# else
#  define ENCRYPT_PUBLIC_FUNCTION __declspec(dllimport)
#endif
#endif
#endif

#define MAX_ENCRYPT_LEN 1024
typedef struct
{
	int ulAesEncryptLen;
	unsigned char aucAesEncrypt[MAX_ENCRYPT_LEN];
	int ulRsaPubKeyLen;
	unsigned char aucRsaPubKey[MAX_ENCRYPT_LEN];
	int ulRsaEncryptLen;
	unsigned char aucRsaEncrypt[MAX_ENCRYPT_LEN];
}ENCRYPT_RSLT_STRU;

typedef struct
{
	int ulDecryptLen;
	unsigned char aucDecrypt[MAX_ENCRYPT_LEN];
}DECRYPT_RSLT_STRU;

#ifdef _WIN32
extern "C" ENCRYPT_PUBLIC_FUNCTION int EnCrypt(unsigned char *pInput, ENCRYPT_RSLT_STRU *pEncryptRslt);

extern "C" ENCRYPT_PUBLIC_FUNCTION int DeCrypt(ENCRYPT_RSLT_STRU *pEncryptRslt, DECRYPT_RSLT_STRU *pDecryptRslt);
#else
/*
extern "C" int EnCrypt(unsigned char *pInput, ENCRYPT_RSLT_STRU *pEncryptRslt);
 */
extern "C" int DeCrypt(ENCRYPT_RSLT_STRU *pEncryptRslt, DECRYPT_RSLT_STRU *pDecryptRslt);
#endif

