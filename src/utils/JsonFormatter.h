#pragma once

#include <QJsonDocument>
#include <QString>
#include <QStringView>
#include <QtTypes>

namespace EngineerToolbox {

class JsonFormatter final
{
public:
    struct Result {
        QString output;
        QString error;
        qsizetype errorOffset = -1; // 非法字符的 UTF-8 字节偏移；成功时为 -1。
        int errorLine = -1;         // 从 1 开始；成功时为 -1。
        int errorColumn = -1;       // 从 1 开始；成功时为 -1。

        [[nodiscard]] bool isValid() const noexcept { return error.isEmpty(); }
        [[nodiscard]] explicit operator bool() const noexcept { return isValid(); }
    };

    // 对象/数组使用 QJsonDocument::Indented；顶层标量输出其规范 JSON 表示。
    [[nodiscard]] static Result format(QStringView input);

    // 输出使用 QJsonDocument::Compact。
    [[nodiscard]] static Result minify(QStringView input);

    // 只校验，不产生输出；错误信息包含 UTF-8 字节偏移及行列位置。
    [[nodiscard]] static Result validate(QStringView input);

private:
    [[nodiscard]] static Result transform(QStringView input, QJsonDocument::JsonFormat format);
};

} // namespace EngineerToolbox
