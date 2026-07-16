#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QStringView>

namespace EngineerToolbox {

class DataCodec final
{
public:
    enum class Format {
        Hex,
        Utf8,
        DecimalBytes
    };

    struct ByteResult {
        QByteArray value;
        QString error;

        [[nodiscard]] bool isValid() const noexcept { return error.isEmpty(); }
        [[nodiscard]] explicit operator bool() const noexcept { return isValid(); }
    };

    struct TextResult {
        QString value;
        QString error;

        [[nodiscard]] bool isValid() const noexcept { return error.isEmpty(); }
        [[nodiscard]] explicit operator bool() const noexcept { return isValid(); }
    };

    [[nodiscard]] static ByteResult decode(Format format, QStringView text);
    [[nodiscard]] static TextResult encode(Format format, QByteArrayView bytes);

    [[nodiscard]] static ByteResult fromHex(QStringView text);
    [[nodiscard]] static QString toHex(QByteArrayView bytes, QChar separator = QLatin1Char(' '));

    [[nodiscard]] static QByteArray fromUtf8(QStringView text);
    [[nodiscard]] static TextResult toUtf8(QByteArrayView bytes);

    [[nodiscard]] static ByteResult fromDecimalBytes(QStringView text);
    [[nodiscard]] static QString toDecimalBytes(QByteArrayView bytes,
                                                QChar separator = QLatin1Char(' '));

    [[nodiscard]] static QString formatName(Format format);
};

} // namespace EngineerToolbox
