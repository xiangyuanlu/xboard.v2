#include <stdio.h>
#include <openssl/aes.h>
#include <openssl/rsa.h>
#include "Encrypt.h"
#include "EncryptPrivate.h"

int GetPubKey(const unsigned char *pucPubKeyData, unsigned long KeyDataLen, RSA* *pubRsa){
	const unsigned char *Pt = pucPubKeyData;
	*pubRsa = d2i_RSAPublicKey(NULL, &Pt, KeyDataLen);
	if(pubRsa == NULL){
		return -1;
	}
	return 0;
}

int DecUserKeyByRsaPubKey(RSA *rsa, unsigned char *InData, unsigned long ulDataLen,
        unsigned char *ucKey, unsigned long *pulKeyLen){
	// 使用 RSP_PKCS1_OAEP_PADDING 替代 RSA_PKCS1_PADDING 可以避免安全告警，但是不兼容
	// 使用场景是 eeprom， 暂时不修改，也允许其他场景使用
	return (*pulKeyLen = RSA_public_decrypt(ulDataLen, InData, ucKey, rsa, RSA_PKCS1_PADDING));//NOSONAR
}

int DeCrypt(ENCRYPT_RSLT_STRU *pEncryptRslt, DECRYPT_RSLT_STRU *pDecryptRslt){
	int RetVal = 0;
	RSA *pRsaPubKey = NULL;
	pRsaPubKey = RSA_new();
	RetVal = GetPubKey(pEncryptRslt->aucRsaPubKey, pEncryptRslt->ulRsaPubKeyLen, &pRsaPubKey);
	if (RetVal != 0){
		//printf("GetPubKey fail\r\n");
		RSA_free(pRsaPubKey);
		return -1;
	}
	unsigned char ucDecryptedKey[MAX_RSA_KEY_LENGTH] = {0};
	unsigned long decrypted_len = 0;
	DecUserKeyByRsaPubKey(pRsaPubKey, pEncryptRslt->aucRsaEncrypt, pEncryptRslt->ulRsaEncryptLen, ucDecryptedKey, &decrypted_len);
	RSA_free(pRsaPubKey);
	AES_KEY AesKey;
	unsigned char iv[16] = {0};
	RetVal = AES_set_decrypt_key(ucDecryptedKey, 128, &AesKey);
	if (RetVal != 0){
		//printf("AES_set_decrypt_key fail, RetVal = %d\r\n", RetVal);
		return -1;
	}
	AES_cbc_encrypt(pEncryptRslt->aucAesEncrypt, pDecryptRslt->aucDecrypt, pEncryptRslt->ulAesEncryptLen, &AesKey, iv, AES_DECRYPT);
	pDecryptRslt->ulDecryptLen = pEncryptRslt->ulAesEncryptLen;
	//printf("Decrypt successful!\r\n");
	return 0;
}
