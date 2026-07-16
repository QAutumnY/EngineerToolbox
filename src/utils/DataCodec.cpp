#include "utils/DataCodec.h"

#include <QRegularExpression>
#include <QStringConverter>
#include <QStringList>

namespace EngineerToolbox {

DataCodec::ByteResult DataCodec::decode(Format format, QStringView text)
{
    switch (format) {
    case Format::Hex:
        return fromHex(text);
    case Format::Utf8:
        return {fromUtf8(text), {}};
    case Format::DecimalBytes:
        return fromDecimalBytes(text);
    }

    return {{}, QStringLiteral("不支持的输入格式")};
}

DataCodec::TextResult DataCodec::encode(Format format, QByteArrayView bytes)
{
    switch (format) {
    case Format::Hex:
        return {toHex(bytes), {}};
    case Format::Utf8:
        return toUtf8(bytes);
    case Format::DecimalBytes:
        return {toDecimalBytes(bytes), {}};
    }

    return {{}, QStringLiteral("不支持的输出格式")};
}

DataCodec::ByteResult DataCodec::fromHex(QStringView text)
{
    QString normalized = text.toString().trimmed();
    if (normalized.isEmpty()) {
        return {{}, {}};
    }

    // 工程报文中常见的空格、逗号、冒号、分号和连字符均可作分隔符。
    static const QRegularExpression separators(QStringLiteral(R"([\s,:;，；-]+)"));
    normalized.replace(separators, QStringLiteral(" "));
    const QStringList tokens = normalized.split(QLatin1Char(' '), Qt::SkipEmptyParts);

    QByteArray result;
    result.reserve(normalized.size() / 2);

    for (qsizetype tokenIndex = 0; tokenIndex < tokens.size(); ++tokenIndex) {
        QString token = tokens.at(tokenIndex);
        if (token.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
            token.remove(0, 2);
        }

        if (token.isEmpty()) {
            return {{}, QStringLiteral("第 %1 段缺少十六进制数字").arg(tokenIndex + 1)};
        }

        for (qsizetype i = 0; i < token.size(); ++i) {
            const QChar character = token.at(i);
            const bool isHexDigit = character.isDigit()
                || (character.toUpper() >= QLatin1Char('A')
                    && character.toUpper() <= QLatin1Char('F'));
            if (!isHexDigit) {
                return {{},
                        QStringLiteral("第 %1 段包含非法十六进制字符“%2”")
                            .arg(tokenIndex + 1)
                            .arg(character)};
            }
        }

        // 单个字节允许省略前导零；连续报文则必须保持偶数位。
        if (token.size() == 1) {
            token.prepend(QLatin1Char('0'));
        } else if ((token.size() % 2) != 0) {
            return {{},
                    QStringLiteral("第 %1 段有 %2 位，连续十六进制数据必须为偶数位")
                        .arg(tokenIndex + 1)
                        .arg(token.size())};
        }

        for (qsizetype offset = 0; offset < token.size(); offset += 2) {
            bool ok = false;
            const uint byte = token.mid(offset, 2).toUInt(&ok, 16);
            if (!ok) {
                return {{}, QStringLiteral("第 %1 段无法解析").arg(tokenIndex + 1)};
            }
            result.append(static_cast<char>(byte));
        }
    }

    return {result, {}};
}

QString DataCodec::toHex(QByteArrayView bytes, QChar separator)
{
    QString result;
    if (bytes.isEmpty()) {
        return result;
    }

    const qsizetype separatorCount = separator.isNull() ? 0 : bytes.size() - 1;
    result.reserve(bytes.size() * 2 + separatorCount);

    constexpr char digits[] = "0123456789ABCDEF";
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        if (i > 0 && !separator.isNull()) {
            result.append(separator);
        }
        const quint8 byte = static_cast<quint8>(bytes.at(i));
        result.append(QLatin1Char(digits[(byte >> 4) & 0x0F]));
        result.append(QLatin1Char(digits[byte & 0x0F]));
    }
    return result;
}

QByteArray DataCodec::fromUtf8(QStringView text)
{
    return text.toString().toUtf8();
}

DataCodec::TextResult DataCodec::toUtf8(QByteArrayView bytes)
{
    // Stateless 会把末尾不完整的多字节序列立即视为错误；默认流式模式会等待下一块数据。
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString result = decoder.decode(bytes);
    if (decoder.hasError()) {
        return {{}, QStringLiteral("字节序列不是有效的 UTF-8 文本")};
    }
    return {result, {}};
}

DataCodec::ByteResult DataCodec::fromDecimalBytes(QStringView text)
{
    QString normalized = text.toString().trimmed();
    if (normalized.isEmpty()) {
        return {{}, {}};
    }

    static const QRegularExpression separators(QStringLiteral(R"([\s,;，；]+)"));
    normalized.replace(separators, QStringLiteral(" "));
    const QStringList tokens = normalized.split(QLatin1Char(' '), Qt::SkipEmptyParts);

    QByteArray result;
    result.reserve(tokens.size());
    for (qsizetype i = 0; i < tokens.size(); ++i) {
        const QString &token = tokens.at(i);
        bool ok = false;
        const int value = token.toInt(&ok, 10);
        if (!ok) {
            return {{},
                    QStringLiteral("第 %1 个十进制字节“%2”不是整数")
                        .arg(i + 1)
                        .arg(token)};
        }
        if (value < 0 || value > 255) {
            return {{},
                    QStringLiteral("第 %1 个十进制字节为 %2，允许范围是 0～255")
                        .arg(i + 1)
                        .arg(value)};
        }
        result.append(static_cast<char>(value));
    }

    return {result, {}};
}

QString DataCodec::toDecimalBytes(QByteArrayView bytes, QChar separator)
{
    QString result;
    if (bytes.isEmpty()) {
        return result;
    }

    // 每个字节最多三位，加上分隔符后按四个字符预留即可。
    result.reserve(bytes.size() * 4);
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        if (i > 0 && !separator.isNull()) {
            result.append(separator);
        }
        result.append(QString::number(static_cast<quint8>(bytes.at(i))));
    }
    return result;
}

QString DataCodec::formatName(Format format)
{
    switch (format) {
    case Format::Hex:
        return QStringLiteral("十六进制字节");
    case Format::Utf8:
        return QStringLiteral("UTF-8 文本");
    case Format::DecimalBytes:
        return QStringLiteral("十进制字节");
    }
    return QStringLiteral("未知格式");
}

} // namespace EngineerToolbox
