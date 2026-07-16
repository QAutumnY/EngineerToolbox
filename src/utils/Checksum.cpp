#include "utils/Checksum.h"

namespace EngineerToolbox {

quint16 Checksum::crc16Modbus(QByteArrayView data) noexcept
{
    quint16 crc = 0xFFFF;
    for (const char rawByte : data) {
        crc ^= static_cast<quint8>(rawByte);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x0001U) != 0U
                ? static_cast<quint16>((crc >> 1U) ^ 0xA001U)
                : static_cast<quint16>(crc >> 1U);
        }
    }
    return crc;
}

quint16 Checksum::crc16Ccitt(QByteArrayView data) noexcept
{
    quint16 crc = 0xFFFF;
    for (const char rawByte : data) {
        crc ^= static_cast<quint16>(static_cast<quint8>(rawByte)) << 8U;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000U) != 0U
                ? static_cast<quint16>((crc << 1U) ^ 0x1021U)
                : static_cast<quint16>(crc << 1U);
        }
    }
    return crc;
}

quint32 Checksum::crc32(QByteArrayView data) noexcept
{
    quint32 crc = 0xFFFFFFFFU;
    for (const char rawByte : data) {
        crc ^= static_cast<quint8>(rawByte);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x00000001U) != 0U
                ? (crc >> 1U) ^ 0xEDB88320U
                : crc >> 1U;
        }
    }
    return crc ^ 0xFFFFFFFFU;
}

quint8 Checksum::xor8(QByteArrayView data) noexcept
{
    quint8 result = 0;
    for (const char rawByte : data) {
        result ^= static_cast<quint8>(rawByte);
    }
    return result;
}

quint8 Checksum::sum8(QByteArrayView data) noexcept
{
    quint8 result = 0;
    for (const char rawByte : data) {
        result = static_cast<quint8>(result + static_cast<quint8>(rawByte));
    }
    return result;
}

quint32 Checksum::calculate(Algorithm algorithm, QByteArrayView data) noexcept
{
    switch (algorithm) {
    case Algorithm::ModbusCrc16:
        return crc16Modbus(data);
    case Algorithm::Crc16Ccitt:
        return crc16Ccitt(data);
    case Algorithm::Crc32:
        return crc32(data);
    case Algorithm::Xor8:
        return xor8(data);
    case Algorithm::Sum8:
        return sum8(data);
    }
    return 0;
}

int Checksum::bitWidth(Algorithm algorithm) noexcept
{
    switch (algorithm) {
    case Algorithm::ModbusCrc16:
    case Algorithm::Crc16Ccitt:
        return 16;
    case Algorithm::Crc32:
        return 32;
    case Algorithm::Xor8:
    case Algorithm::Sum8:
        return 8;
    }
    return 0;
}

QString Checksum::algorithmName(Algorithm algorithm)
{
    switch (algorithm) {
    case Algorithm::ModbusCrc16:
        return QStringLiteral("CRC-16/MODBUS");
    case Algorithm::Crc16Ccitt:
        return QStringLiteral("CRC-16/CCITT-FALSE");
    case Algorithm::Crc32:
        return QStringLiteral("CRC-32/ISO-HDLC");
    case Algorithm::Xor8:
        return QStringLiteral("XOR-8");
    case Algorithm::Sum8:
        return QStringLiteral("SUM-8");
    }
    return QStringLiteral("未知算法");
}

QString Checksum::toHexString(Algorithm algorithm, quint32 value)
{
    const int width = bitWidth(algorithm);
    if (width == 0) {
        return {};
    }

    if (width == 8) {
        value &= 0xFFU;
    } else if (width == 16) {
        value &= 0xFFFFU;
    }

    return QString::number(value, 16)
        .rightJustified(width / 4, QLatin1Char('0'))
        .toUpper();
}

} // namespace EngineerToolbox
