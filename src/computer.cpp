#include "computer.h"
#include <QRegularExpression>

QString Computer::bootKey(const QString &vendor, const QString &product)
{
    static const struct { const char *name, *key; } makes[] = {
        {"asustek", "F8"}, {"asus", "F8"}, {"acer", "F12"}, {"dell", "F12"}, {"hewlett", "F9"}, {"hp", "F9"}, {"lenovo", "F12"},
        {"micro-star", "F11"}, {"msi", "F11"}, {"gigabyte", "F12"}, {"asrock", "F11"}, {"samsung", "F10"}, {"toshiba", "F12"},
        {"dynabook", "F12"}, {"fujitsu", "F12"}, {"framework", "F12"}, {"intel", "F10"}, {"huawei", "F12"}, {"sony", "F11"},
        {"medion", "F10"}, {"razer", "F12"}, {"system76", "F7"}, {"tuxedo", "F7"}, {"schenker", "F7"}, {"lg electronics", "F10"},
        {"xiaomi", "F12"}, {"timi", "F12"}, {"honor", "F12"}, {"biostar", "F9"}, {"beelink", "F7"}, {"azw", "F7"}, {"minisforum", "F7"},
        {"micro computer", "F7"}, {"panasonic", "F2"}, {"google", "Esc"}};
    const QString make = vendor.toLower();
    // The laptops of ASUS have another key than its main boards.
    static const QRegularExpression laptop("book|laptop|tuf gaming [af]|rog (strix|zephyrus|flow)", QRegularExpression::CaseInsensitiveOption);
    if (make.contains("asus") && laptop.match(product).hasMatch())
        return "Esc";
    for (const auto &m : makes)
        if (make.startsWith(m.name))
            return m.key;
    return {};
}

QJsonObject Computer::edid(const QByteArray &data)
{
    if (data.size() < 128 || !data.startsWith(QByteArray::fromHex("00ffffffffffff00")))
        return {};
    const auto byte = [&](int i) { return uint(uchar(data[i])); };
    const uint maker = byte(8) << 8 | byte(9), product = byte(11) << 8 | byte(10);
    QString id;
    for (int shift : {10, 5, 0})
        id += QChar('A' - 1 + int(maker >> shift & 31));
    id += QString::number(product, 16).rightJustified(4, '0').toUpper();
    QJsonObject out{{"id", id}};
    for (int at = 54; at <= 108; at += 18) {
        if (data.mid(at, 4) == QByteArray::fromHex("000000ff")) {
            const QString serial = QString::fromLatin1(data.mid(at + 5, 13)).section('\n', 0, 0).trimmed();
            if (!serial.isEmpty())
                out["serial"] = serial;
        } else if (data.mid(at, 4) == QByteArray::fromHex("000000fc")) {
            out["name"] = QString::fromLatin1(data.mid(at + 5, 13)).section('\n', 0, 0).trimmed();
        }
    }
    return out;
}
