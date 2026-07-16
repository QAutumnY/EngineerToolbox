#include "utils/JsonFormatter.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonParseError>
#include <QJsonValue>

namespace EngineerToolbox {

namespace {

QString parseErrorDescription(QJsonParseError::ParseError error)
{
    switch (error) {
    case QJsonParseError::NoError:
        return {};
    case QJsonParseError::UnterminatedObject:
        return QStringLiteral("对象没有正确结束，可能缺少右花括号 }");
    case QJsonParseError::MissingNameSeparator:
        return QStringLiteral("对象成员名称后缺少冒号 :");
    case QJsonParseError::UnterminatedArray:
        return QStringLiteral("数组没有正确结束，可能缺少右方括号 ]");
    case QJsonParseError::MissingValueSeparator:
        return QStringLiteral("相邻值之间缺少逗号 ,");
    case QJsonParseError::IllegalValue:
        return QStringLiteral("存在非法 JSON 值");
    case QJsonParseError::TerminationByNumber:
        return QStringLiteral("数字后缺少分隔符或文档结束符");
    case QJsonParseError::IllegalNumber:
        return QStringLiteral("数字格式不合法");
    case QJsonParseError::IllegalEscapeSequence:
        return QStringLiteral("字符串中存在非法转义序列");
    case QJsonParseError::IllegalUTF8String:
        return QStringLiteral("字符串不是有效的 UTF-8 编码");
    case QJsonParseError::UnterminatedString:
        return QStringLiteral("字符串没有正确结束，可能缺少双引号");
    case QJsonParseError::MissingObject:
        return QStringLiteral("缺少 JSON 值，或值前出现了非法结束符");
    case QJsonParseError::DeepNesting:
        return QStringLiteral("JSON 嵌套层级过深");
    case QJsonParseError::DocumentTooLarge:
        return QStringLiteral("JSON 文档过大，无法解析");
    case QJsonParseError::GarbageAtEnd:
        return QStringLiteral("完整 JSON 文档后仍有多余内容");
    }
    return QStringLiteral("未知 JSON 解析错误");
}

struct ParsedJson
{
    QJsonDocument document;
    QJsonValue scalar;
    bool isScalar = false;
};

bool pointsAfterOffendingCharacter(QJsonParseError::ParseError error)
{
    switch (error) {
    case QJsonParseError::MissingNameSeparator:
    case QJsonParseError::MissingValueSeparator:
    case QJsonParseError::IllegalValue:
    case QJsonParseError::IllegalNumber:
    case QJsonParseError::IllegalEscapeSequence:
    case QJsonParseError::IllegalUTF8String:
        return true;
    case QJsonParseError::NoError:
    case QJsonParseError::UnterminatedObject:
    case QJsonParseError::UnterminatedArray:
    case QJsonParseError::UnterminatedString:
    case QJsonParseError::MissingObject:
    case QJsonParseError::TerminationByNumber:
    case QJsonParseError::DeepNesting:
    case QJsonParseError::DocumentTooLarge:
    case QJsonParseError::GarbageAtEnd:
        return false;
    }
    return false;
}

qsizetype offendingByteOffset(const QByteArray &jsonBytes,
                               qsizetype parserOffset,
                               QJsonParseError::ParseError error)
{
    qsizetype offset = parserOffset;
    if (offset < 0) {
        offset = 0;
    } else if (offset > jsonBytes.size()) {
        offset = jsonBytes.size();
    }

    bool moveToPreviousCharacter = pointsAfterOffendingCharacter(error);
    if (error == QJsonParseError::MissingObject && offset > 0) {
        qsizetype previous = offset;
        while (previous > 0) {
            const char character = jsonBytes.at(previous - 1);
            if (character != ' ' && character != '\t'
                && character != '\r' && character != '\n') {
                break;
            }
            --previous;
        }
        if (previous > 0) {
            const char character = jsonBytes.at(previous - 1);
            if (character == '}' || character == ']') {
                offset = previous;
                moveToPreviousCharacter = true;
            }
        }
    } else if (!moveToPreviousCharacter && offset < jsonBytes.size()) {
        // “未结束”也可能由仍在文档内的错误闭合符触发（例如对象值位置出现 ]）。
        // 此时 offset 同样位于该非法字符之后；真正的 EOF 缺失闭合符则保持在末尾。
        switch (error) {
        case QJsonParseError::UnterminatedObject:
        case QJsonParseError::UnterminatedArray:
        case QJsonParseError::UnterminatedString:
            moveToPreviousCharacter = true;
            break;
        default:
            break;
        }
    }

    if (!moveToPreviousCharacter || offset == 0) {
        return offset;
    }

    // QJsonParseError 对词法错误通常给出“已消费到”的位置。先退一个字节，再退到
    // UTF-8 码点起始处，避免中文或其他多字节字符导致列号落在字符中间。
    --offset;
    while (offset > 0
           && (static_cast<quint8>(jsonBytes.at(offset)) & 0xC0U) == 0x80U) {
        --offset;
    }
    return offset;
}

void locateError(const QByteArray &jsonBytes, qsizetype byteOffset, int *line, int *column)
{
    qsizetype boundedOffset = byteOffset;
    if (boundedOffset < 0) {
        boundedOffset = 0;
    } else if (boundedOffset > jsonBytes.size()) {
        boundedOffset = jsonBytes.size();
    }

    const QString prefix = QString::fromUtf8(jsonBytes.constData(), boundedOffset);
    *line = static_cast<int>(prefix.count(QLatin1Char('\n'))) + 1;

    const qsizetype lastNewline = prefix.lastIndexOf(QLatin1Char('\n'));
    const QString currentLine = lastNewline < 0 ? prefix : prefix.mid(lastNewline + 1);
    *column = static_cast<int>(currentLine.toUcs4().size()) + 1;
}

JsonFormatter::Result makeLocatedError(const QByteArray &jsonBytes,
                                       qsizetype errorOffset,
                                       const QString &description)
{
    int line = 1;
    int column = 1;
    locateError(jsonBytes, errorOffset, &line, &column);
    const QString message = QStringLiteral("JSON 解析失败：%1（第 %2 行，第 %3 列，UTF-8 字节偏移 %4）")
                                .arg(description)
                                .arg(line)
                                .arg(column)
                                .arg(errorOffset);
    return {{}, message, errorOffset, line, column};
}

qsizetype findTopLevelSeparator(const QByteArray &jsonBytes)
{
    int depth = 0;
    bool inString = false;
    bool escaped = false;

    for (qsizetype index = 0; index < jsonBytes.size(); ++index) {
        const char character = jsonBytes.at(index);
        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (character == '\\') {
                escaped = true;
            } else if (character == '"') {
                inString = false;
            }
            continue;
        }

        if (character == '"') {
            inString = true;
        } else if (character == '{' || character == '[') {
            ++depth;
        } else if (character == '}' || character == ']') {
            --depth;
        } else if (character == ',' && depth == 0) {
            return index;
        }
    }
    return -1;
}

JsonFormatter::Result makeParseError(const QByteArray &jsonBytes,
                                     QJsonParseError parseError,
                                     qsizetype wrapperPrefixBytes = 0)
{
    qsizetype parserOffset = parseError.offset;
    if (wrapperPrefixBytes > 0) {
        parserOffset = parserOffset > wrapperPrefixBytes
            ? parserOffset - wrapperPrefixBytes
            : 0;
    }

    const qsizetype errorOffset = offendingByteOffset(jsonBytes, parserOffset, parseError.error);
    const QString description = parseErrorDescription(parseError.error);
    return makeLocatedError(jsonBytes, errorOffset, description);
}

JsonFormatter::Result parse(QStringView input, ParsedJson *parsed)
{
    if (input.trimmed().isEmpty()) {
        return {{}, QStringLiteral("请输入 JSON 内容"), 0, 1, 1};
    }

    const QByteArray jsonBytes = input.toString().toUtf8();
    QJsonParseError parseError;
    parsed->document = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error == QJsonParseError::NoError
        && (parsed->document.isObject() || parsed->document.isArray())) {
        return {};
    }

    // QJsonDocument 本身只能承载对象或数组。用单元素数组包装后，Qt 的同一解析器
    // 也能严格解析 RFC 8259 允许的顶层字符串、数字、true、false 和 null。
    QByteArray wrappedJson;
    wrappedJson.reserve(jsonBytes.size() + 2);
    wrappedJson.append('[');
    wrappedJson.append(jsonBytes);
    wrappedJson.append(']');

    QJsonParseError wrappedError;
    const QJsonDocument wrappedDocument = QJsonDocument::fromJson(wrappedJson, &wrappedError);
    if (wrappedError.error == QJsonParseError::NoError
        && wrappedDocument.isArray()
        && wrappedDocument.array().size() == 1) {
        parsed->scalar = wrappedDocument.array().at(0);
        parsed->isScalar = true;
        parsed->document = QJsonDocument();
        return {};
    }

    if (wrappedError.error == QJsonParseError::NoError
        && wrappedDocument.isArray()
        && wrappedDocument.array().size() > 1) {
        const qsizetype separatorOffset = findTopLevelSeparator(jsonBytes);
        return makeLocatedError(
            jsonBytes,
            separatorOffset >= 0 ? separatorOffset : 0,
            QStringLiteral("JSON 文档只能包含一个顶层值，逗号后存在第二个值"));
    }

    // 以 { 或 [ 开始的内容显然意图表示复合类型，直接解析的错误最准确；其他输入
    // 使用包装后的标量解析错误，并扣除包装字符占用的一个字节。
    const QStringView trimmedInput = input.trimmed();
    const QChar firstCharacter = trimmedInput.isEmpty() ? QChar() : trimmedInput.front();
    if (firstCharacter == QLatin1Char('{') || firstCharacter == QLatin1Char('[')) {
        return makeParseError(jsonBytes, parseError);
    }
    return makeParseError(jsonBytes, wrappedError, 1);
}

} // namespace

JsonFormatter::Result JsonFormatter::format(QStringView input)
{
    return transform(input, QJsonDocument::Indented);
}

JsonFormatter::Result JsonFormatter::minify(QStringView input)
{
    return transform(input, QJsonDocument::Compact);
}

JsonFormatter::Result JsonFormatter::validate(QStringView input)
{
    ParsedJson parsed;
    return parse(input, &parsed);
}

JsonFormatter::Result JsonFormatter::transform(QStringView input,
                                               QJsonDocument::JsonFormat jsonFormat)
{
    ParsedJson parsed;
    Result result = parse(input, &parsed);
    if (!result.isValid()) {
        return result;
    }

    QByteArray jsonBytes;
    if (parsed.isScalar) {
        QJsonArray wrapper;
        wrapper.append(parsed.scalar);
        jsonBytes = QJsonDocument(wrapper).toJson(QJsonDocument::Compact);
        jsonBytes.remove(0, 1);
        jsonBytes.chop(1);
    } else {
        jsonBytes = parsed.document.toJson(jsonFormat);
    }
    if (jsonFormat == QJsonDocument::Indented && jsonBytes.endsWith('\n')) {
        jsonBytes.chop(1);
    }
    result.output = QString::fromUtf8(jsonBytes);
    return result;
}

} // namespace EngineerToolbox
