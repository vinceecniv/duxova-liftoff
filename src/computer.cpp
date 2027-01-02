#include "computer.h"
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <QXmlStreamReader>
#include <algorithm>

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

// Makes differ per model; where sources name more than one key, both are here with the likely one first.
QVariantList Computer::bootKeys()
{
    static const struct { const char *name, *kind, *keys; } makes[] = {
        {"Acer", "", "F12"}, {"ASRock", "", "F11"}, {"ASUS", "laptop", "Esc"}, {"ASUS", "desktop_pc", "F8"}, {"Dell", "", "F12"},
        {"Framework", "", "F12"}, {"Fujitsu", "", "F12"}, {"Gigabyte", "", "F12"}, {"HP", "", "Esc F9"}, {"Huawei", "", "F12"},
        {"Intel NUC", "", "F10"}, {"Lenovo", "", "F12"}, {"MEDION", "", "F10 F8"}, {"MSI", "", "F11"}, {"Razer", "", "F12"},
        {"Samsung", "", "F10 Esc"}, {"Sony VAIO", "", "F11 Esc"}, {"System76", "", "F7"}, {"Toshiba", "", "F12"}, {"TUXEDO", "", "F7"}};
    QVariantList out;
    for (const auto &m : makes)
        out.append(QVariantMap{{"name", m.name}, {"kind", m.kind}, {"keys", QString(m.keys).split(' ')}});
    return out;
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

QJsonObject Computer::network(const QByteArray &xml)
{
    QXmlStreamReader reader(xml);
    QStringList path;
    QString name, kind, password;
    bool hidden = false, locked = false;
    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::StartElement: path.append(reader.name().toString()); break;
        case QXmlStreamReader::EndElement: path.removeLast(); break;
        case QXmlStreamReader::Characters: {
            if (path.isEmpty() || reader.isWhitespace()) break;
            const QString text = reader.text().toString(), at = path.last();
            if (at == "name" && path.value(path.size() - 2) == "SSID" && name.isEmpty()) name = text;
            else if (at == "nonBroadcast") hidden = text == "true";
            else if (at == "authentication" && kind.isEmpty()) kind = text;  // the second one is for an older card
            else if (at == "encryption" && text == "WEP") kind = "WEP";  // nobody should, and Duxova does not
            else if (at == "protected") locked = text == "true";
            else if (at == "keyMaterial") password = text;
            break;
        }
        default: break;
        }
    }
    const QString security = kind == "open" || kind == "OWE" ? "open" : kind == "WPA3SAE" ? "wpa3" : kind == "WPA2PSK" || kind == "WPAPSK" ? "wpa" : "";
    if (reader.hasError() || name.isEmpty() || security.isEmpty())
        return {};
    return {{"name", name}, {"hidden", hidden}, {"security", security}, {"password", locked ? QString() : password}, {"locked", locked}};
}

// ---------------------------------------------------------------- printers

// Without a driver a computer sends one of these; AirPrint and IPP Everywhere both ask for them.
static bool takesPages(const QString &formats) { return formats.contains("image/urf") || formats.contains("image/pwg-raster") || formats.contains("application/pdf"); }

QList<Computer::Service> Computer::services(const QByteArray &browsed)
{
    // =;wlan0;IPv4;HP\032LaserJet;_ipps._tcp;local;host.local;192.168.1.2;631;"rp=ipp/print" "pdl=image/urf"
    QList<Service> out;
    static const QRegularExpression code("\\\\(\\d{3}|.)"), text("\"([^\"=]+)=([^\"]*)\"");
    for (const QByteArray &line : browsed.split('\n')) {
        const QList<QByteArray> parts = line.split(';');
        if (parts.size() < 10 || parts[0] != "=")
            continue;
        QByteArray name;
        for (qsizetype i = 0; i < parts[3].size(); i++) {
            if (parts[3][i] != '\\') { name += parts[3][i]; continue; }
            bool number = false;
            const int value = parts[3].mid(i + 1, 3).toInt(&number);
            if (number && i + 3 < parts[3].size()) { name += char(value); i += 3; }
            else if (i + 1 < parts[3].size()) name += parts[3][++i];
        }
        Service s{QString::fromUtf8(name), parts[4], parts[6], parts[7], parts[8].toInt(), parts[1] == "lo", {}};
        for (auto all = text.globalMatch(QString::fromUtf8(parts.mid(9).join(';'))); all.hasNext();) {
            const auto one = all.next();
            s.about[one.captured(1).toLower()] = one.captured(2);
        }
        // Once for each network and address; that of IPv4 is the one that settings have.
        const auto same = std::find_if(out.begin(), out.end(), [&](const Service &o) { return o.name == s.name && o.type == s.type; });
        if (same == out.end())
            out.append(s);
        else if (same->address.contains(':') && !s.address.contains(':'))
            *same = s;
    }
    return out;
}

QString Computer::queueName(const QString &name)
{
    static const QRegularExpression other("[^A-Za-z0-9]+"), edges("^_+|_+$");
    return QString(name).replace(other, "_").remove(edges);
}

static QString serviceUri(const QString &name, const QString &type, const QString &uuid)
{
    return "dnssd://" + QString::fromLatin1(QUrl::toPercentEncoding(name, "()!*',")) + "." + type + ".local/" + (uuid.size() == 36 ? "?uuid=" + uuid : QString());
}

QJsonArray Computer::printers(const QList<Queue> &queues, const QList<Service> &services, const std::function<Reply(const QString &, int, const QString &)> &ask, const std::function<QString(const QString &)> &usb)
{
    QJsonArray out;
    QStringList known;
    const auto add = [&](const QString &name, const QString &state, const QString &uri, bool main) {
        const QString key = uri.isEmpty() ? name : uri.section('?', 0, 0);
        if (name.isEmpty() || known.contains(key))
            return;
        known.append(key);
        QJsonObject printer{{"name", name}, {"state", state}, {"take", true}};
        if (!uri.isEmpty() && state != "driver" && state != "account") printer["uri"] = uri;
        if (main) printer["default"] = true;
        out.append(printer);
    };
    const auto find = [&](const std::function<bool(const Service &)> &test) {
        const Service *best = nullptr;
        for (const Service &s : services)
            if (test(s) && (!best || (best->type == "_ipp._tcp" && s.type == "_ipps._tcp")))  // the encrypted one of the two
                best = &s;
        return best;
    };
    const auto judge = [](const Service &s) { return s.about.value("air", "none") != "none" && !s.about["air"].isEmpty() ? "account" : takesPages(s.about["pdl"]) || !s.about["urf"].isEmpty() ? "ready" : "driver"; };
    const auto local = [](const QString &host) { return host == "localhost" || host.startsWith("127.") || host == "::1"; };
    static const QRegularExpression instance("^dnssd://(.+)\\.(_[a-z-]+\\._tcp)\\."), vendorAddress("[?&](?:ip|hostname|host)=([^&]+)"), network("^(ipps?|https?|socket|lpd|hp|hpfax)$");

    for (const Queue &q : queues) {
        const QString scheme = q.uri.section(':', 0, 0).toLower(), info = q.info.isEmpty() ? q.name : q.info;
        // Not a printer, but a way to make a file or a fax.
        if (scheme.isEmpty() || scheme.endsWith("pdf") || QStringList{"file", "hpfax", "fax", "cups-brf", "beh", "///dev/null"}.contains(scheme) || q.uri.startsWith('/'))
            continue;
        if (q.account || scheme == "smb") {
            add(info, "account", {}, q.main);
            continue;
        }
        const QUrl url(q.uri);
        const auto dnssd = instance.match(q.uri);
        const QString service = QUrl::fromPercentEncoding(dnssd.captured(1).toUtf8()), uuid = QUrlQuery(url).queryItemValue("uuid");
        QString host = network.match(scheme).hasMatch() ? url.host() : QString();
        if (scheme == "hp") host = vendorAddress.match(q.uri).captured(1);  // hp:/net/Model?ip=192.168.1.2
        const bool here = local(host);
        // The same printer as it makes itself known: that name stays right when its address changes.
        const Service *found = find([&](const Service &s) {
            if (!service.isEmpty()) return s.name == service || (!uuid.isEmpty() && s.about["uuid"].compare(uuid, Qt::CaseInsensitive) == 0);
            if (scheme == "implicitclass") return queueName(s.name) == q.name || queueName(s.about["ty"]) == q.name;
            if (here) return s.here && s.port == url.port(631);
            // A print server shares many printers from one address.
            return !host.isEmpty() && !url.path().startsWith("/printers/") && !s.about["rp"].startsWith("printers/") && (s.address == host || s.host.compare(host, Qt::CaseInsensitive) == 0);
        });
        if (found) {
            add(info, judge(*found), serviceUri(found->name, found->type, found->about["uuid"]), q.main);
        } else if (!service.isEmpty()) {
            add(info, "try", serviceUri(service, dnssd.captured(2).startsWith("_ipp") ? dnssd.captured(2) : "_ipp._tcp", uuid), q.main);
        } else if (scheme == "implicitclass" || here) {
            add(info, "unplugged", {}, q.main);
        } else if (!host.isEmpty()) {
            const bool ipp = scheme.startsWith("ipp") || scheme.startsWith("http");
            const QString path = ipp && url.path().size() > 1 ? url.path(QUrl::FullyEncoded) : "/ipp/print";
            const int port = ipp ? url.port(scheme == "http" ? 80 : scheme == "https" ? 443 : 631) : 631;
            const QString uri = QString(scheme == "ipps" || scheme == "https" ? "ipps" : "ipp") + "://" + (host.contains(':') ? "[" + host + "]" : host) + (port == 631 ? QString() : ":" + QString::number(port)) + path;
            switch (ask(host, port, path)) {
            case Reply::Ready: add(info, "ready", uri, q.main); break;
            case Reply::Driver: add(info, "driver", {}, q.main); break;
            case Reply::Account: add(info, "account", {}, q.main); break;
            case Reply::Nothing: add(info, "try", uri, q.main); break;
            }
        } else if (scheme == "usb" || scheme == "hp") {
            add(info, usb(q.uri), {}, q.main);
        } else {
            add(info, "driver", {}, q.main);
        }
    }
    // Who never set one up can still use one: computers find these by themselves, and so does Duxova. More than a few are
    // those of an office or a neighbour.
    if (out.isEmpty()) {
        QList<const Service *> near;
        for (const Service &s : services)
            if (judge(s) == QLatin1String("ready") && std::none_of(near.begin(), near.end(), [&](const Service *o) { return o->name == s.name; }))
                near.append(find([&](const Service &o) { return o.name == s.name; }));
        if (near.size() <= 3)
            for (const Service *s : near)
                add(s->name, "ready", serviceUri(s->name, s->type, s->about["uuid"]), near.size() == 1);
    }
    return out;
}

// Get-Printer-Attributes (RFC 8011), only for the formats. Nothing is printed, and nothing changes.
Computer::Reply Computer::askPrinter(const QString &host, int port, const QString &path)
{
    QByteArray body = QByteArray::fromHex("0200000b0000000101");
    const auto attribute = [&](char tag, const QByteArray &name, const QByteArray &value) {
        body += tag;
        for (const QByteArray &part : {name, value}) { body += char(part.size() >> 8); body += char(part.size()); body += part; }
    };
    const QByteArray to = host.toUtf8(), at = path.toUtf8();
    attribute(0x47, "attributes-charset", "utf-8");
    attribute(0x48, "attributes-natural-language", "en");
    attribute(0x45, "printer-uri", "ipp://" + to + ":" + QByteArray::number(port) + at);
    attribute(0x44, "requested-attributes", "document-format-supported");
    body += char(3);
    QTcpSocket socket;
    socket.connectToHost(host, quint16(port));
#ifdef Q_OS_WIN
    const int patience = 5000;  // it tries three times before it says that it was refused: two seconds, or more when it is busy
#else
    const int patience = 1500;
#endif
    if (!socket.waitForConnected(patience))
        // It is there, but does not listen: that is an answer too.
        return socket.error() == QAbstractSocket::ConnectionRefusedError ? Reply::Driver : Reply::Nothing;
    socket.write("POST " + at + " HTTP/1.1\r\nHost: " + to + ":" + QByteArray::number(port) + "\r\nContent-Type: application/ipp\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
    QByteArray said;
    QElapsedTimer time;
    time.start();
    while (time.elapsed() < 3000 && said.size() < (1 << 18)) {
        if (!socket.waitForReadyRead(int(qMax(1LL, 3000 - time.elapsed()))))
            break;
        said += socket.readAll();
        if (takesPages(QString::fromLatin1(said)))
            return Reply::Ready;
    }
    const QByteArray status = said.left(said.indexOf('\r'));
    if (status.contains(" 401") || status.contains(" 403"))
        return Reply::Account;
    return said.contains("document-format-supported") ? Reply::Driver : Reply::Nothing;
}
