/*
 *  Copyright 2016-2022 Michael Zillgith
 *
 *  This file is part of lib60870-C
 *
 *  lib60870-C is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  lib60870-C is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with lib60870-C.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  See COPYING file for the complete license text.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * \file iec60870_common.h
 * \brief Common definitions for IEC 60870-5-101/104
 * These types are used by CS101/CS104 master and slaves
 */

/**
 * @addtogroup COMMON Common API functions
 *
 * @{
 */

#define IEC_60870_5_104_DEFAULT_PORT 2404
#define IEC_60870_5_104_DEFAULT_TLS_PORT 19998

#define LIB60870_VERSION_MAJOR 2
#define LIB60870_VERSION_MINOR 3
#define LIB60870_VERSION_PATCH 2

/**
 * \brief lib60870 version information
 */
typedef struct {
  int major;
  int minor;
  int patch;
} Lib60870VersionInfo;

/**
 * \brief link layer mode for serial link layers
 */
typedef enum {
  IEC60870_LINK_LAYER_BALANCED = 0,
  IEC60870_LINK_LAYER_UNBALANCED = 1
} IEC60870_LinkLayerMode;

/** \brief State of the link layer */
typedef enum {
  /** The link layer is idle, there is no communication */
  LL_STATE_IDLE,

  /** An error has occurred at the link layer, the link may not be usable */
  LL_STATE_ERROR,

  /** The link layer is busy and therefore no usable */
  LL_STATE_BUSY,

  /** The link is available for user data transmission and reception */
  LL_STATE_AVAILABLE
} LinkLayerState;

/**
 * \brief Callback handler for link layer state changes
 *
 * \param parameter user provided parameter that is passed to the handler
 * \param address slave address used by the link layer state machine (only relevant for unbalanced master)
 * \param newState the new link layer state
 */
typedef void (*IEC60870_LinkLayerStateChangedHandler)(void* parameter, int address, LinkLayerState newState);

/**
 * \brief Callback handler for sent and received messages
 *
 * This callback handler provides access to the raw message buffer of received or sent
 * messages. It can be used for debugging purposes. Usually it is not used nor required
 * for applications.
 *
 * \param parameter user provided parameter
 * \param msg the message buffer
 * \param msgSize size of the message
 * \param sent indicates if the message was sent or received
 */
typedef void (*IEC60870_RawMessageHandler)(void* parameter, uint8_t* msg, int msgSize, bool sent);

/**
 * \brief Parameters for the CS101/CS104 application layer
 */

struct CS101_AppLayerParameters {
  int sizeOfTypeId;      /* size of the type id (default = 1 - don't change) */
  int sizeOfVSQ;         /* don't change */
  int sizeOfCOT;         /* size of COT (1/2 - default = 2 -> COT includes OA) */
  int originatorAddress; /* originator address (OA) to use (0-255) */
  int sizeOfCA;          /* size of common address (CA) of ASDU (1/2 - default = 2) */
  int sizeOfIOA;         /* size of information object address (IOA) (1/2/3 - default = 3) */
  int maxSizeOfASDU;     /* maximum size of the ASDU that is generated - the maximum maximum value is 249 for IEC 104 and 254 for IEC 101 */
};

/**
 * \brief Message type IDs
 */
typedef enum {
  M_SP_NA_1 = 1,
  M_SP_TA_1 = 2,
  M_DP_NA_1 = 3,
  M_DP_TA_1 = 4,
  M_ST_NA_1 = 5,
  M_ST_TA_1 = 6,
  M_BO_NA_1 = 7,
  M_BO_TA_1 = 8,
  M_ME_NA_1 = 9,
  M_ME_TA_1 = 10,
  M_ME_NB_1 = 11,
  M_ME_TB_1 = 12,
  M_ME_NC_1 = 13,
  M_ME_TC_1 = 14,
  M_IT_NA_1 = 15,
  M_IT_TA_1 = 16,
  M_EP_TA_1 = 17,
  M_EP_TB_1 = 18,
  M_EP_TC_1 = 19,
  M_PS_NA_1 = 20,
  M_ME_ND_1 = 21,
  M_SP_TB_1 = 30,
  M_DP_TB_1 = 31,
  M_ST_TB_1 = 32,
  M_BO_TB_1 = 33,
  M_ME_TD_1 = 34,
  M_ME_TE_1 = 35,
  M_ME_TF_1 = 36,
  M_IT_TB_1 = 37,
  M_EP_TD_1 = 38,
  M_EP_TE_1 = 39,
  M_EP_TF_1 = 40,
  S_IT_TC_1 = 41,
  C_SC_NA_1 = 45,
  C_DC_NA_1 = 46,
  C_RC_NA_1 = 47,
  C_SE_NA_1 = 48,
  C_SE_NB_1 = 49,
  C_SE_NC_1 = 50,
  C_BO_NA_1 = 51,
  C_SC_TA_1 = 58,
  C_DC_TA_1 = 59,
  C_RC_TA_1 = 60,
  C_SE_TA_1 = 61,
  C_SE_TB_1 = 62,
  C_SE_TC_1 = 63,
  C_BO_TA_1 = 64,
  M_EI_NA_1 = 70,
  S_CH_NA_1 = 81,
  S_RP_NA_1 = 82,
  S_AR_NA_1 = 83,
  S_KR_NA_1 = 84,
  S_KS_NA_1 = 85,
  S_KC_NA_1 = 86,
  S_ER_NA_1 = 87,
  S_US_NA_1 = 90,
  S_UQ_NA_1 = 91,
  S_UR_NA_1 = 92,
  S_UK_NA_1 = 93,
  S_UA_NA_1 = 94,
  S_UC_NA_1 = 95,
  C_IC_NA_1 = 100,
  C_CI_NA_1 = 101,
  C_RD_NA_1 = 102,
  C_CS_NA_1 = 103,
  C_TS_NA_1 = 104,
  C_RP_NA_1 = 105,
  C_CD_NA_1 = 106,
  C_TS_TA_1 = 107,
  P_ME_NA_1 = 110,
  P_ME_NB_1 = 111,
  P_ME_NC_1 = 112,
  P_AC_NA_1 = 113,
  F_FR_NA_1 = 120,
  F_SR_NA_1 = 121,
  F_SC_NA_1 = 122,
  F_LS_NA_1 = 123,
  F_AF_NA_1 = 124,
  F_SG_NA_1 = 125,
  F_DR_TA_1 = 126,
  F_SC_NB_1 = 127
} IEC60870_5_TypeID;

typedef IEC60870_5_TypeID TypeID;

// typedef struct sInformationObject* InformationObject;

typedef enum {
  IEC60870_QOI_STATION = 20,
  IEC60870_QOI_GROUP_1 = 21,
  IEC60870_QOI_GROUP_2 = 22,
  IEC60870_QOI_GROUP_3 = 23,
  IEC60870_QOI_GROUP_4 = 24,
  IEC60870_QOI_GROUP_5 = 25,
  IEC60870_QOI_GROUP_6 = 26,
  IEC60870_QOI_GROUP_7 = 27,
  IEC60870_QOI_GROUP_8 = 28,
  IEC60870_QOI_GROUP_9 = 29,
  IEC60870_QOI_GROUP_10 = 30,
  IEC60870_QOI_GROUP_11 = 31,
  IEC60870_QOI_GROUP_12 = 32,
  IEC60870_QOI_GROUP_13 = 33,
  IEC60870_QOI_GROUP_14 = 34,
  IEC60870_QOI_GROUP_15 = 35,
  IEC60870_QOI_GROUP_16 = 36
} QualifierOfInterrogation;

/**
 * \brief Application Service Data Unit (ASDU) for the CS101/CS104 application layer
 */
typedef struct sCS101_ASDU* CS101_ASDU;

typedef struct {
  CS101_AppLayerParameters parameters;
  uint8_t* asdu;
  int asduHeaderLength;
  uint8_t* payload;
  int payloadSize;
  uint8_t encodedData[256];
} sCS101_StaticASDU;

typedef sCS101_StaticASDU* CS101_StaticASDU;

typedef struct sCP16Time2a* CP16Time2a;

struct sCP16Time2a {
  uint8_t encodedValue[2];
};

typedef struct sCP24Time2a* CP24Time2a;

struct sCP24Time2a {
  uint8_t encodedValue[3];
};

typedef struct sCP32Time2a* CP32Time2a;

/**
 * \brief 4 byte binary time
 */
struct sCP32Time2a {
  uint8_t encodedValue[4];
};

/**
 * \brief 7 byte binary time
 */
typedef struct sCP56Time2a* CP56Time2a;

struct sCP56Time2a {
  uint8_t encodedValue[7];
};

/**
 * \brief Base type for counter readings
 */
typedef struct sBinaryCounterReading* BinaryCounterReading;

struct sBinaryCounterReading {
  uint8_t encodedValue[5];
};

struct CS104_APCIParameters {
  int k;   //在尚未得到对方确认情况下，本站可以连续发送的I格式报文个数
  int w;   //最多接收w个I格式报文后再发确认报文（S帧或者I帧附带确认）
  int t0;  // tcp连接超时时间
  int t1;  // I帧或U帧确认超时时间
  int t2;  //限时对I帧作出单独确认的超时时间
  int t3;  //限时启动测试超时定时器，每收到一帧（I，U，S）重置t3,超时则启动测试

  CS104_APCIParameters(int k, int w, int t0, int t1, int t2, int t3) : k(k), w(w), t0(t0), t1(t1), t2(t2), t3(t3){};
};

// #include "cs101_information_objects.h"

typedef enum {
  CS101_COT_PERIODIC = 1,
  CS101_COT_BACKGROUND_SCAN = 2,
  CS101_COT_SPONTANEOUS = 3,
  CS101_COT_INITIALIZED = 4,
  CS101_COT_REQUEST = 5,
  CS101_COT_ACTIVATION = 6,
  CS101_COT_ACTIVATION_CON = 7,
  CS101_COT_DEACTIVATION = 8,
  CS101_COT_DEACTIVATION_CON = 9,
  CS101_COT_ACTIVATION_TERMINATION = 10,
  CS101_COT_RETURN_INFO_REMOTE = 11,
  CS101_COT_RETURN_INFO_LOCAL = 12,
  CS101_COT_FILE_TRANSFER = 13,
  CS101_COT_AUTHENTICATION = 14,
  CS101_COT_MAINTENANCE_OF_AUTH_SESSION_KEY = 15,
  CS101_COT_MAINTENANCE_OF_USER_ROLE_AND_UPDATE_KEY = 16,
  CS101_COT_INTERROGATED_BY_STATION = 20,
  CS101_COT_INTERROGATED_BY_GROUP_1 = 21,
  CS101_COT_INTERROGATED_BY_GROUP_2 = 22,
  CS101_COT_INTERROGATED_BY_GROUP_3 = 23,
  CS101_COT_INTERROGATED_BY_GROUP_4 = 24,
  CS101_COT_INTERROGATED_BY_GROUP_5 = 25,
  CS101_COT_INTERROGATED_BY_GROUP_6 = 26,
  CS101_COT_INTERROGATED_BY_GROUP_7 = 27,
  CS101_COT_INTERROGATED_BY_GROUP_8 = 28,
  CS101_COT_INTERROGATED_BY_GROUP_9 = 29,
  CS101_COT_INTERROGATED_BY_GROUP_10 = 30,
  CS101_COT_INTERROGATED_BY_GROUP_11 = 31,
  CS101_COT_INTERROGATED_BY_GROUP_12 = 32,
  CS101_COT_INTERROGATED_BY_GROUP_13 = 33,
  CS101_COT_INTERROGATED_BY_GROUP_14 = 34,
  CS101_COT_INTERROGATED_BY_GROUP_15 = 35,
  CS101_COT_INTERROGATED_BY_GROUP_16 = 36,
  CS101_COT_REQUESTED_BY_GENERAL_COUNTER = 37,
  CS101_COT_REQUESTED_BY_GROUP_1_COUNTER = 38,
  CS101_COT_REQUESTED_BY_GROUP_2_COUNTER = 39,
  CS101_COT_REQUESTED_BY_GROUP_3_COUNTER = 40,
  CS101_COT_REQUESTED_BY_GROUP_4_COUNTER = 41,
  CS101_COT_UNKNOWN_TYPE_ID = 44,
  CS101_COT_UNKNOWN_COT = 45,
  CS101_COT_UNKNOWN_CA = 46,
  CS101_COT_UNKNOWN_IOA = 47
} CS101_CauseOfTransmission;

/*品质描述符*/
enum QualityDescriptor : uint8_t {
  IEC60870_QUALITY_GOOD = 0,
  IEC60870_QUALITY_OVERFLOW = 0x01,
  IEC60870_QUALITY_RESERVED = 0x04,
  IEC60870_QUALITY_ELAPSED_TIME_INVALID = 0x08,
  IEC60870_QUALITY_BLOCKED = 0x10,
  IEC60870_QUALITY_SUBSTITUTED = 0x20,
  IEC60870_QUALITY_NON_TOPICAL = 0x40,
  IEC60870_QUALITY_INVALID = 0x80
};

const char*
CS101_CauseOfTransmission_toString(CS101_CauseOfTransmission self);

void Lib60870_enableDebugOutput(bool value);
