#include "modbus_rtu_packet.h"

int ModbusReadSendPacket::pack()
{
    return 0;
}

int ModbusReadSendPacket::unpack()
{
    return 0;
}

int ModbusReadRecvPacket::pack()
{
    return 0;
}

int ModbusReadRecvPacket::unpack()
{
    return 0;
}

int ModbusRtuReadSendPacket::pack()
{
    buf.resize(8);
    buf[0] = addr;
    buf[1] = code;
    buf[2] = (start_reg >> 8) & 0xFF;
    buf[3] = start_reg & 0xFF;
    buf[4] = (reg_size >> 8) & 0xFF;
    buf[5] = reg_size & 0xFF;

    int crc = 0;
    buf[6] = crc & 0xFF;
    buf[7] = (crc >> 8) & 0xFF;

    return 8;
}

int ModbusRtuReadSendPacket::unpack()
{

    return 8;
}

int ModbusRtuReadRecvPacket::pack()
{
    return 0;
}

int ModbusRtuReadRecvPacket::unpack()
{
    if (buf.empty())
    {
        return -1;
    }

    int length = buf.size();
    if (length > 5)
    {
        // auto crc = CRC16::ComputeCRC(msg + 4, msgLen - 2);
        // if ((msg[4 + msgLen - 2] == ((crc >> 0) & 0xff)) &&
        //     (msg[4 + msgLen - 1] == ((crc >> 8) & 0xff)))
        // {
        //     msg[0] = (msgLen >> 0) & 0xff;
        //     msg[1] = (msgLen >> 8) & 0xff;
        //     msg[2] = (msgLen >> 16) & 0xff;
        //     msg[3] = (msgLen >> 24) & 0xff;
        //     msgLen = 0;

        //     return msg;
        // }
    }
    return -2;
}

int ModbusRtuWriteSendPacket::pack()
{
    return 0;
}

int ModbusRtuWriteSendPacket::unpack()
{
    return 0;
}

int ModbusRtuWriteRecvPacket::pack()
{
    return 0;
}

int ModbusRtuWriteRecvPacket::unpack()
{
    return 0;
}

int ModbusRtuDigitWriteSendPacket::pack()
{
    return 0;
}

int ModbusRtuDigitWriteSendPacket::unpack()
{
    return 0;
}

int ModbusRtuDigitWriteRecvPacket::pack()
{
    return 0;
}

int ModbusRtuDigitWriteRecvPacket::unpack()
{
    return 0;
}
