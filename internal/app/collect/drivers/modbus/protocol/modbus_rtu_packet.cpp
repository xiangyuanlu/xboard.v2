#include "modbus_rtu_packet.h"
#include <vector>

using namespace std;

int ModbusReadSendPacket::pack() { return 0; }

int ModbusReadSendPacket::unpack() { return 0; }

int ModbusReadRecvPacket::pack() { return 0; }

int ModbusReadRecvPacket::unpack() { return 0; }

int ModbusRtuReadSendPacket::pack()
{
    buf.resize(8);
    buf[0] = addr;
    buf[1] = code;
    buf[2] = (start_reg >> 8) & 0xFF;
    buf[3] = start_reg & 0xFF;
    buf[4] = (reg_size >> 8) & 0xFF;
    buf[5] = reg_size & 0xFF;

    std::vector<uint8_t> crc_buf;
    check_func(&(buf[2]), 4, true, crc_buf);
    buf[6] = crc_buf[0];
    buf[7] = crc_buf[1];

    return 8;
}

int ModbusRtuReadSendPacket::unpack() { return 0; }

int ModbusRtuReadRecvPacket::pack() { return 0; }

int ModbusRtuReadRecvPacket::unpack()
{
    if (buf.empty())
    {
        return -1;
    }

    std::vector<uint8_t> crc_buf;
    int length = buf.size();
    if (length > 5)
    {
        auto crc = check_func(&(buf[2]), length - 4, true, crc_buf);
        if (buf[4 + length - 2] == crc_buf[0] && buf[4 + length - 1] == crc_buf[1])
        {
            return 0;
        }
        else
        {
            return -2;
        }
    }
    return -3;
}

int ModbusRtuWriteSendPacket::pack()
{
    vector<char> args;
    args.resize(8);

    buf.resize(args.size() + 9);

    buf[0] = addr;
    buf[1] = code;
    buf[2] = (start_reg >> 8) & 0xff;
    buf[3] = (start_reg >> 0) & 0xff;
    buf[4] = (reg_size >> 8) & 0xff;
    buf[5] = (reg_size >> 0) & 0xff;

    buf[6] = args.size();
    for (int i = 0; i < args.size(); i++)
    {
        buf[7 + i] = args[i];
    }
    std::vector<uint8_t> crc_buf;
    check_func(&(buf[2]), args.size() + 7, true, crc_buf);
    buf[6] = crc_buf[0];
    buf[7] = crc_buf[1];
    return 0;
}

int ModbusRtuWriteSendPacket::unpack() { return 0; }

int ModbusRtuWriteRecvPacket::pack() { return 0; }

int ModbusRtuWriteRecvPacket::unpack()
{
    if (buf.empty())
    {
        return -1;
    }

    std::vector<uint8_t> crc_buf;
    int length = buf.size();
    if (length > 5)
    {
        auto crc = check_func(&(buf[2]), length - 4, true, crc_buf);
        if (buf[4 + length - 2] == crc_buf[0] && buf[4 + length - 1] == crc_buf[1])
        {
            return 0;
        }
        else
        {
            return -2;
        }
    }
    return -3;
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
