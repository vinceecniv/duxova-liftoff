// The answer file of Duxova: docs/answers.md in the repository of Duxova describes it.
#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <optional>

namespace Answers {
struct Place { quint64 offset, size; };

// Where an image keeps its answers, from its partition table. Nothing when it is no Duxova.
std::optional<Place> place(const QString &image);
// What is written there: as large as the place, so nothing of earlier answers stays behind. Only zeros without answers.
QByteArray pack(const QJsonObject &answers, quint64 size);
// A code to open encrypted answers, easy to copy by hand: eight letters and digits that do not look alike. Twelve for the
// passphrase of a disk, which protects more and longer.
QString newCode(bool longer = false);
// The same answers, encrypted with that code; only language and keyboard stay readable, to ask for it. Empty when it failed.
QJsonObject seal(const QJsonObject &answers, const QString &code);
// Empty when it worked, otherwise what went wrong.
QString put(const QString &image, const QJsonObject &answers);
// SHA-512 crypt ($6$), as in /etc/shadow.
QByteArray hash(const QString &password, QByteArray salt = {});
// A picture that fits in the answers, as base64; large ones become smaller. Empty when it is no picture.
QString picture(const QString &file, int side, qint64 most, bool square);
// The name of an account, from the name of a person or of an account elsewhere.
QString accountName(const QString &name);
QString hostName(const QString &name);
}
