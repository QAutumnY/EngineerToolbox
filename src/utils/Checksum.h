#pragma once

#include <QByteArrayView>
#include <QString>
#include <QtGlobal>

namespace EngineerToolbox {

class Checksum final
{
public:
    enum class Algorithm {
        ModbusCrc16,
        Crc16Ccitt,
        Crc32,
        Xor8,
        Sum8
    };

    // CRC-16/MODBUS: poly 0xA001（反射）, init 0xFFFF。
    [[nodiscard]] static quint16 crc16Modbus(QByteArrayView data) noexcept;

    // CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, xorout 0x0000。
    [[nodiscard]] static quint16 crc16Ccitt(QByteArrayView data) noexcept;

    // CRC-32/ISO-HDLC: poly 0xEDB88320（反射）, init/xorout 0xFFFFFFFF。
    [[nodiscard]] static quint32 crc32(QByteArrayView data) noexcept;

    [[nodiscard]] static quint8 xor8(QByteArrayView data) noexcept;
    [[nodiscard]] static quint8 sum8(QByteArrayView data) noexcept;

    [[nodiscard]] static quint32 calculate(Algorithm algorithm, QByteArrayView data) noexcept;
    [[nodiscard]] static int bitWidth(Algorithm algorithm) noexcept;
    [[nodiscard]] static QString algorithmName(Algorithm algorithm);
    [[nodiscard]] static QString toHexString(Algorithm algorithm, quint32 value);
};

} // namespace EngineerToolbox
