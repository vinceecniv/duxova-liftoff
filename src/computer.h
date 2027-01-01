// What this computer knows: the answers it can give, and facts that tell whether Duxova runs on it.
#pragma once
#include <QJsonObject>
#include <QVariantList>

namespace Computer {
// { answers: as in the answer file, files: {picture, wallpaper}, facts: {...} }
// Passwords of networks are not in it: see wifiPassword().
QJsonObject look();
// The system asks for permission here, when it wants to.
QString wifiPassword(const QString &name);
// The key for the boot menu of this make, empty when unknown.
QString bootKey(const QString &vendor, const QString &product);
QVariantList bootKeys();  // of the common makes: [{name, kind, keys}]
// One screen from its EDID: id, serial and its own size.
QJsonObject edid(const QByteArray &data);
}
