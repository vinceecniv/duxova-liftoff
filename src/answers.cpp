#include "answers.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QImageReader>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QtEndian>
#include <memory>
#include <openssl/evp.h>

static const QByteArray magic = "DUXOVA-ANSWERS\n";
// 3b2f7c64-9a1e-4d0b-8c55-d0c0a7a45001; a partition table has the first three parts backwards
static const QByteArray type = QByteArray::fromHex("647c2f3b1e9a0b4d8c55d0c0a7a45001");

std::optional<Answers::Place> Answers::place(const QString &image)
{
    QFile file(image);
    if (!file.open(QIODevice::ReadOnly) || !file.seek(512))
        return {};
    const QByteArray header = file.read(92);
    if (header.size() < 92 || !header.startsWith("EFI PART"))
        return {};
    const quint64 start = qFromLittleEndian<quint64>(header.constData() + 72);
    const quint32 count = qFromLittleEndian<quint32>(header.constData() + 80), size = qFromLittleEndian<quint32>(header.constData() + 84);
    if (size < 128 || size > 4096 || count > 1024 || start > quint64(file.size()) / 512 || !file.seek(start * 512))
        return {};
    for (quint32 i = 0; i < count; i++) {
        const QByteArray entry = file.read(size);
        if (entry.size() < int(size))
            return {};
        if (entry.startsWith(type)) {
            const quint64 first = qFromLittleEndian<quint64>(entry.constData() + 32), last = qFromLittleEndian<quint64>(entry.constData() + 40);
            if (last < first || last >= quint64(file.size()) / 512 || last - first > (256u << 20) / 512)
                return {};
            return Place{first * 512, (last - first + 1) * 512};
        }
    }
    return {};
}

QByteArray Answers::pack(const QJsonObject &answers, quint64 size)
{
    if (answers.isEmpty())
        return QByteArray(qsizetype(size), '\0');
    QByteArray data = magic + QJsonDocument(answers).toJson(QJsonDocument::Compact);
    if (quint64(data.size()) > size)
        return {};
    return data.append(qsizetype(size) - data.size(), '\0');
}

QString Answers::newCode(bool longer)
{
    static const char letters[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
    QString code;
    while (code.size() < (longer ? 12 : 8))
        code += QLatin1Char(letters[QRandomGenerator::system()->bounded(int(sizeof letters) - 1)]);
    return code;
}

static QByteArray random(int count)
{
    QByteArray out;
    while (out.size() < count)
        out += char(QRandomGenerator::system()->bounded(256));
    return out;
}

// docs/answers.md of Duxova: scrypt makes the key slow to guess, AES-256-GCM encrypts and notices any change.
QJsonObject Answers::seal(const QJsonObject &answers, const QString &code)
{
    const QByteArray salt = random(16), nonce = random(12), about = "duxova-answers-1", secret = code.toLatin1();
    const QByteArray plain = QJsonDocument(answers).toJson(QJsonDocument::Compact);
    const auto bytes = [](const QByteArray &data) { return reinterpret_cast<const unsigned char *>(data.constData()); };
    QByteArray key(32, '\0'), data(plain.size(), '\0'), tag(16, '\0');
    auto *out = reinterpret_cast<unsigned char *>(data.data());
    const std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    int size = 0, rest = 0;
    if (code.size() < 8 || !context
        || EVP_PBE_scrypt(secret.constData(), size_t(secret.size()), bytes(salt), size_t(salt.size()), 1 << 17, 8, 1, 1 << 28, reinterpret_cast<unsigned char *>(key.data()), 32) != 1
        || EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, bytes(key), bytes(nonce)) != 1  // a nonce of 12 is its own size
        || EVP_EncryptUpdate(context.get(), nullptr, &size, bytes(about), int(about.size())) != 1
        || EVP_EncryptUpdate(context.get(), out, &size, bytes(plain), int(plain.size())) != 1
        || EVP_EncryptFinal_ex(context.get(), out + size, &rest) != 1 || size + rest != plain.size()
        || EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, 16, tag.data()) != 1)
        return {};
    const auto text = [](const QByteArray &value) { return QString::fromLatin1(value.toBase64()); };
    QJsonObject open{{"duxova_answers", 1}, {"sealed", QJsonObject{{"how", "scrypt-17-8-1 aes-256-gcm"}, {"salt", text(salt)}, {"nonce", text(nonce)}, {"data", text(data + tag)}}}}, system;
    for (const char *name : {"language", "keyboard"})
        if (const QJsonValue value = answers["system"][name]; !value.isUndefined())
            system[name] = value;
    if (!system.isEmpty())
        open["system"] = system;
    return open;
}

QString Answers::put(const QString &image, const QJsonObject &answers)
{
    const auto where = place(image);
    if (!where)
        return "no place for answers";
    const QByteArray data = pack(answers, where->size);
    QFile file(image);
    if (data.isEmpty())
        return "the answers do not fit";
    if (!file.open(QIODevice::ReadWrite) || !file.seek(where->offset) || file.write(data) != data.size() || !file.flush())
        return file.errorString();
    return {};
}

static QByteArray sha(const QByteArray &data) { return QCryptographicHash::hash(data, QCryptographicHash::Sha512); }
static QByteArray repeat(const QByteArray &data, qsizetype length) { return data.repeated(length / data.size() + 1).left(length); }

// https://www.akkadia.org/drepper/SHA-crypt.txt
QByteArray Answers::hash(const QString &password, QByteArray salt)
{
    static const char letters[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    while (salt.size() < 16)
        salt += letters[QRandomGenerator::system()->bounded(64)];
    const QByteArray key = password.toUtf8();
    if (key.isEmpty())
        return {};
    const QByteArray b = sha(key + salt + key);
    QByteArray a = key + salt + repeat(b, key.size());
    for (qsizetype n = key.size(); n; n >>= 1)
        a += n & 1 ? b : key;
    QByteArray sum = sha(a), all;
    for (qsizetype i = 0; i < key.size(); i++)
        all += key;
    const QByteArray p = repeat(sha(all), key.size());
    const QByteArray s = repeat(sha(salt.repeated(16 + uchar(sum[0]))), salt.size());
    for (int i = 0; i < 5000; i++) {
        QByteArray c = i & 1 ? p : sum;
        if (i % 3) c += s;
        if (i % 7) c += p;
        sum = sha(c + (i & 1 ? sum : p));
    }
    QByteArray out = "$6$" + salt + "$";
    const auto group = [&](uint value, int count) { for (; count--; value >>= 6) out += letters[value & 63]; };
    for (int i = 0, x = 0, y = 21, z = 42; i < 21; i++) {
        group(uint(uchar(sum[x])) << 16 | uint(uchar(sum[y])) << 8 | uchar(sum[z]), 4);
        const int next = y + 1;
        y = z + 1; z = x + 1; x = next;
    }
    group(uchar(sum[63]), 2);
    return out;
}

QString Answers::picture(const QString &file, int side, qint64 most, bool square)
{
    if (file.isEmpty())
        return {};
    QFile raw(file);
    if (!raw.open(QIODevice::ReadOnly) || raw.size() > (200 << 20))
        return {};
    QImageReader reader(file);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    const QByteArray format = reader.format();
    if (!reader.canRead())
        return {};
    // As it is, when it fits and Duxova knows the format.
    if ((format == "jpeg" || format == "png" || format == "webp") && raw.size() <= most && qMax(size.width(), size.height()) <= side && (!square || size.width() == size.height()))
        return raw.readAll().toBase64();
    QImage image = reader.read();
    if (image.isNull())
        return {};
    if (square) {
        const int edge = qMin(image.width(), image.height());
        image = image.copy((image.width() - edge) / 2, (image.height() - edge) / 2, edge, edge);
    }
    if (qMax(image.width(), image.height()) > side)
        image = image.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    for (int quality : {93, 85, 70, 50}) {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        const bool saved = image.hasAlphaChannel() && square ? image.save(&buffer, "PNG") : image.convertToFormat(QImage::Format_RGB32).save(&buffer, "JPEG", quality);
        if (saved && buffer.data().size() <= most)
            return buffer.data().toBase64();
    }
    return {};
}

static QString plain(const QString &name)
{
    QString out;
    for (const QChar c : name.normalized(QString::NormalizationForm_D).toLower())
        if (c.category() != QChar::Mark_NonSpacing)
            out += c;
    return out;
}

QString Answers::accountName(const QString &name)
{
    static const QRegularExpression other("[^a-z0-9_-]"), start("^[^a-z_]+");
    return plain(name.section(' ', 0, 0, QString::SectionSkipEmpty)).remove(other).remove(start).left(31);
}

QString Answers::hostName(const QString &name)
{
    static const QRegularExpression other("[^a-z0-9]+"), edges("^-+|-+$");
    return plain(name.section('.', 0, 0)).replace(other, "-").left(63).remove(edges);
}
