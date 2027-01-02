#include "answers.h"
#include "computer.h"
#include "liftoff.h"
#include "texts.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QTest>
#include <QtEndian>
#include <future>

// A small disk image with a partition for the answers, as build/stage-iso.sh of Duxova makes it.
static QString image(const QString &folder, const QString &name = "Duxova-45-20270101-x86_64.iso", bool right = true)
{
    QByteArray disk(4 << 20, 'x');
    QByteArray header(92, '\0'), entry(128, '\0');
    header.replace(0, 8, "EFI PART");
    qToLittleEndian<quint64>(2, header.data() + 72); qToLittleEndian<quint32>(4, header.data() + 80); qToLittleEndian<quint32>(128, header.data() + 84);
    disk.replace(512, 92, header);
    disk.replace(1024, 512, QByteArray(512, '\0'));
    entry.replace(0, 16, QByteArray::fromHex(right ? "647c2f3b1e9a0b4d8c55d0c0a7a45001" : "af3dc60f838472478e793d69d8477de4"));
    qToLittleEndian<quint64>(2048, entry.data() + 32); qToLittleEndian<quint64>(6143, entry.data() + 40);
    disk.replace(1024 + 256, 128, entry);
    QFile file(folder + "/" + name);
    (void)file.open(QIODevice::WriteOnly); file.write(disk);
    return file.fileName();
}
static QByteArray bytes(const QString &path) { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }

class Core : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;

    void computer(const QJsonObject &answers, const QJsonObject &files = {})
    {
        QFile f(dir.filePath("computer.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{"answers", answers}, {"files", files}, {"facts", QJsonObject{}}}).toJson());
        qputenv("LIFTOFF_COMPUTER", f.fileName().toUtf8());
    }
    QString engine(const QByteArray &script)
    {
        QFile f(dir.filePath("engine"));
        (void)f.open(QIODevice::WriteOnly); f.write("#!/bin/sh\n" + script); f.close();
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("LIFTOFF_ENGINE", f.fileName().toUtf8());
        return f.fileName();
    }

private slots:
    void init()
    {
        QDir(dir.filePath("iso")).removeRecursively();
        QDir(dir.path()).mkpath("iso");
        qputenv("LIFTOFF_IMAGES", dir.filePath("iso").toUtf8());
        qunsetenv("LIFTOFF_RELEASES");
        engine("echo '{\"drives\":[]}'\n");
        computer({});
    }
    void hash()
    {
        // From the description of SHA-crypt, and from openssl passwd -6.
        QCOMPARE(Answers::hash("Hello world!", "saltstringsaltst").left(20), QByteArray("$6$saltstringsaltst$"));
        QCOMPARE(Answers::hash("duxova12", "abcdefghijklmnop"), QByteArray(qgetenv("HASH_1")));
        QCOMPARE(Answers::hash(QString::fromUtf8("pässwörd — long enough to need more than one round of sixty-four bytes of sum"), "0123456789./ABCD"), QByteArray(qgetenv("HASH_2")));
        QVERIFY(Answers::hash("a") != Answers::hash("a"));
        QVERIFY(Answers::hash("").isEmpty());
    }
    void names()
    {
        QCOMPARE(Answers::accountName("José van Dam"), "jose");
        QCOMPARE(Answers::accountName("3Dmaker"), "dmaker");
        QCOMPARE(Answers::hostName("DESKTOP_4F.local"), "desktop-4f");
    }
    void places()
    {
        const QString good = image(dir.filePath("iso"));
        const auto place = Answers::place(good);
        QVERIFY(place);
        QCOMPARE(place->offset, 2048u * 512);
        QCOMPARE(place->size, 4096u * 512);
        QVERIFY(!Answers::place(image(dir.path(), "other.iso", false)));
        QVERIFY(!Answers::place(dir.filePath("nothing")));
        const QByteArray before = bytes(good);
        QCOMPARE(Answers::put(good, {{"duxova_answers", 1}}), QString());
        const QByteArray after = bytes(good);
        QCOMPARE(after.size(), before.size());
        QCOMPARE(after.left(place->offset), before.left(place->offset));
        QVERIFY(after.mid(place->offset).startsWith("DUXOVA-ANSWERS\n{\"duxova_answers\":1}\0"));
        QCOMPARE(after.mid(place->offset + place->size), before.mid(place->offset + place->size));
    }
    void seals()
    {
        const QJsonObject answers{{"duxova_answers", 1}, {"system", QJsonObject{{"language", "nl_NL"}, {"hostname", "pc-thuis"}}},
            {"wifi", QJsonArray{QJsonObject{{"name", QString::fromUtf8("Café")}, {"password", "correct horse"}}}}, {"desktop", QJsonObject{{"wallpaper", QString(3 << 20, 'x')}}}};
        const QString code = Answers::newCode();
        QVERIFY(code != Answers::newCode());
        QCOMPARE(Answers::newCode(true).size(), 12);
        const QJsonObject sealed = Answers::seal(answers, code);
        QCOMPARE(sealed["system"].toObject(), (QJsonObject{{"language", "nl_NL"}}));
        QVERIFY(!sealed.contains("wifi"));
        QFile f(dir.filePath("sealed"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(Answers::pack(sealed, 16 << 20));
        f.close();
        for (const QString &tried : {code, QString("22222222")}) {
            QProcess python;
            python.start("python3", {QFINDTESTDATA("open.py"), f.fileName(), tried});
            QVERIFY(python.waitForFinished());
            QCOMPARE(python.exitCode() == 0, tried == code);
            if (tried == code)
                QCOMPARE(QJsonDocument::fromJson(python.readAllStandardOutput()).object(), answers);
        }
        QVERIFY(Answers::seal(answers, "short").isEmpty());
    }
    void edid()
    {
        QByteArray e(128, '\0');
        e.replace(0, 8, QByteArray::fromHex("00ffffffffffff00"));
        e.replace(8, 4, QByteArray::fromHex("1e6d0777"));
        e.replace(54, 18, QByteArray::fromHex("000000ff00") + "ABC123\n      ");
        const QJsonObject s = Computer::edid(e);
        QCOMPARE(s["id"].toString(), "GSM7707");
        QCOMPARE(s["serial"].toString(), "ABC123");
        QVERIFY(Computer::edid("x").isEmpty());
    }
    void wifiOfWindows()
    {
        const auto profile = [](const char *ssid, const char *kind, const char *encryption, const char *key) {
            return QByteArray("<?xml version=\"1.0\"?><WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\"><name>Profile 2</name><SSIDConfig><SSID><hex>00</hex><name>") + ssid
                + "</name></SSID><nonBroadcast>true</nonBroadcast></SSIDConfig><MSM><security><authEncryption><authentication>" + kind + "</authentication><encryption>" + encryption + "</encryption></authEncryption>" + key + "</security></MSM></WLANProfile>";
        };
        const auto key = [](const char *locked, const char *text) { return QByteArray("<sharedKey><keyType>passPhrase</keyType><protected>") + locked + "</protected><keyMaterial>" + text + "</keyMaterial></sharedKey>"; };
        const QJsonObject home = Computer::network(profile("Caf\xc3\xa9 &amp; Thuis", "WPA2PSK", "AES", key("false", "a &lt;b&gt; c d")));
        QCOMPARE(home["name"].toString(), QString::fromUtf8("Café & Thuis"));
        QCOMPARE(home["password"].toString(), "a <b> c d");
        QCOMPARE(home["security"].toString(), "wpa");
        QVERIFY(home["hidden"].toBool() && !home["locked"].toBool());
        const QJsonObject locked = Computer::network(profile("Thuis", "WPA3SAE", "AES", key("true", "01000000D08C9DDF")));
        QCOMPARE(locked["security"].toString(), "wpa3");
        QVERIFY(locked["locked"].toBool() && locked["password"].toString().isEmpty());  // never the unreadable one as a password
        QCOMPARE(Computer::network(profile("Cafe", "open", "none", ""))["security"].toString(), "open");
        for (const auto &[kind, encryption] : {std::pair{"WPA2", "AES"}, std::pair{"WPA3ENT192", "GCMP256"}, std::pair{"open", "WEP"}, std::pair{"shared", "WEP"}})
            QVERIFY(Computer::network(profile("Work", kind, encryption, "")).isEmpty());
        QVERIFY(Computer::network("<broken").isEmpty());
        QVERIFY(Computer::network("").isEmpty());
    }
    void bootKeys()
    {
        QCOMPARE(Computer::bootKey("LENOVO", "20XW"), "F12");
        QCOMPARE(Computer::bootKey("ASUSTeK COMPUTER INC.", "VivoBook 15"), "Esc");
        QCOMPARE(Computer::bootKey("ASUSTeK COMPUTER INC.", "PRIME B650"), "F8");
        QCOMPARE(Computer::bootKey("Nobody", ""), "");
        for (const QVariant &make : Computer::bootKeys()) {  // the list says the same as what this computer hears
            const QVariantMap m = make.toMap();
            if (const QString key = Computer::bootKey(m["name"].toString(), m["kind"] == "laptop" ? "VivoBook" : ""); !key.isEmpty())
                QVERIFY2(m["keys"].toStringList().contains(key), qPrintable(m["name"].toString()));
        }
    }
    void looksHere()
    {
        // Whatever computer this is: it may not fail, and never tells a password.
        const QJsonObject found = Computer::look();
        QVERIFY(found["answers"]["system"]["time_zone"].isString());
        QVERIFY(!QJsonDocument(found).toJson().contains("password"));
    }
    void printers()
    {
        using namespace Computer;
        // As avahi-browse says it, with a name in UTF-8, and an old printer that knows no pages.
        const QList<Service> near = services(
            "+;wlan0;IPv4;HP\\032Laser\\032\\0406B\\041;_ipps._tcp;local\n"
            "=;wlan0;IPv6;HP\\032Laser\\032\\0406B\\041;_ipp._tcp;local;hp.local;fe80::1;631;\"pdl=image/urf\"\n"
            "=;wlan0;IPv6;HP\\032Laser\\032\\0406B\\041;_ipps._tcp;local;hp.local;fe80::1;631;\"pdl=image/urf\"\n"
            "=;wlan0;IPv4;HP\\032Laser\\032\\0406B\\041;_ipps._tcp;local;hp.local;192.168.1.2;631;\"UUID=36d47b8c-4b42-38d7-7749-7c97169fbe6a\" \"pdl=application/octet-stream,image/urf\" \"note=a;b\"\n"
            "=;wlan0;IPv4;Caf\\195\\169;_ipp._tcp;local;cafe.local;192.168.1.3;631;\"pdl=image/pwg-raster\" \"air=username,password\"\n"
            "=;wlan0;IPv4;Old;_ipp._tcp;local;old.local;192.168.1.4;631;\"pdl=application/postscript\"\n");
        QCOMPARE(near.size(), 4);
        QCOMPARE(near[1].name, "HP Laser (6B)");
        QCOMPARE(near[1].address, "192.168.1.2");
        QCOMPARE(near[2].name, "Café");
        const QString hp = "dnssd://HP%20Laser%20(6B)._ipps._tcp.local/?uuid=36d47b8c-4b42-38d7-7749-7c97169fbe6a";
        QStringList asked;
        const auto ask = [&](const QString &host, int port, const QString &path) { asked.append(host + ":" + QString::number(port) + path); return host == "10.0.0.1" ? Reply::Ready : host == "10.0.0.2" ? Reply::Driver : host == "10.0.0.3" ? Reply::Account : Reply::Nothing; };
        const auto usb = [](const QString &uri) { return uri.contains("New") ? "ready" : uri.contains("Off") ? "unplugged" : "driver"; };
        const auto one = [&](const Queue &q, const QList<Service> &around) { const auto all = Computer::printers({q}, around, ask, usb); return all.isEmpty() ? QJsonObject() : all[0].toObject(); };
        const auto state = [&](const QString &uri) { return one({"Q", "My printer", uri}, near)["state"].toString(); };
        const auto uri = [&](const QString &from) { return one({"Q", "My printer", from}, near)["uri"].toString(); };
        // The same printer, in every way that somebody can have set it up.
        for (const char *from : {"dnssd://HP%20Laser%20(6B)._ipp._tcp.local/", "socket://192.168.1.2:9100", "lpd://hp.local/queue", "ipp://192.168.1.2/ipp/print", "hp:/net/HP_Laser?ip=192.168.1.2", "dnssd://Renamed._ipp._tcp.local/?uuid=36d47b8c-4b42-38d7-7749-7c97169fbe6a"})
            QCOMPARE(uri(from), hp);
        QCOMPARE(one({"HP_Laser_6B", "", "implicitclass://HP_Laser_6B/", false, true}, near), (QJsonObject{{"name", "HP_Laser_6B"}, {"state", "ready"}, {"uri", hp}, {"default", true}, {"take", true}}));
        QVERIFY(asked.isEmpty());  // it told that already
        QCOMPARE(state("socket://192.168.1.4"), "driver");
        QCOMPARE(state("ipp://cafe.local/ipp/print"), "account");
        QCOMPARE(state("smb://WORK/server/printer"), "account");
        QCOMPARE(one({"Q", "", "ipp://10.0.0.1/", true}, {})["state"], QJsonValue("account"));
        // One that says nothing about itself is asked.
        QCOMPARE(uri("socket://10.0.0.1:9100"), "ipp://10.0.0.1/ipp/print");
        QCOMPARE(uri("ipps://10.0.0.1:8443/printers/Office"), "ipps://10.0.0.1:8443/printers/Office");
        QCOMPARE(asked, (QStringList{"10.0.0.1:631/ipp/print", "10.0.0.1:8443/printers/Office"}));
        QCOMPARE(state("lpd://10.0.0.2/x"), "driver");
        QVERIFY(uri("lpd://10.0.0.2/x").isEmpty());
        QCOMPARE(state("ipp://10.0.0.3/ipp/print"), "account");
        QCOMPARE(state("socket://10.0.0.9"), "try");
        QCOMPARE(uri("dnssd://Gone%20one._pdl-datastream._tcp.local/"), "dnssd://Gone%20one._ipp._tcp.local/");
        QCOMPARE(state("usb://HP/New"), "ready");
        QCOMPARE(state("hp:/usb/Old"), "driver");
        QCOMPARE(state("usb://HP/Off"), "unplugged");
        for (const char *none : {"cups-pdf:/", "file:///dev/null", "hpfax:/net/x?ip=10.0.0.1"})
            QVERIFY2(Computer::printers({{"Q", "", none}}, {}, ask, usb).isEmpty(), none);
        // Nobody set one up: the one that is near, but not those of a whole office.
        QCOMPARE(one({}, near)["uri"].toString(), hp);
        QCOMPARE(Computer::printers({}, near, ask, usb).size(), 1);
        QList<Service> office;
        for (int i = 0; i < 4; i++) office.append({QString::number(i), "_ipp._tcp", "h", "a", 631, false, {{"pdl", "image/urf"}}});
        QVERIFY(Computer::printers({}, office, ask, usb).isEmpty());
        // In the answers only what Duxova can set up.
        computer({{"printers", QJsonArray{QJsonObject{{"name", "A"}, {"uri", "ipp://a/"}, {"state", "ready"}, {"default", true}, {"take", true}}, QJsonObject{{"name", "B"}, {"uri", "ipp://b/"}, {"state", "try"}, {"take", false}}, QJsonObject{{"name", "C"}, {"state", "driver"}, {"take", true}}}}});
        Liftoff l;
        QCOMPARE(l.build(false)["printers"].toArray(), (QJsonArray{QJsonObject{{"name", "A"}, {"uri", "ipp://a/"}, {"default", true}}}));
        l.take("printers", false);
        QVERIFY(!l.build(false).contains("printers"));
    }
    void asksPrinters()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const auto says = [&](const QByteArray &reply) {
            QByteArray got;
            auto answer = std::async(std::launch::async, [port = server.serverPort()] { return Computer::askPrinter("127.0.0.1", port, "/ipp/print"); });
            if (!server.hasPendingConnections()) server.waitForNewConnection(3000);
            QTcpSocket *client = server.nextPendingConnection();
            while (client && !got.contains("document-format-supported") && client->waitForReadyRead(2000)) got += client->readAll();
            if (!got.startsWith("POST /ipp/print HTTP/1.1")) return Computer::Reply::Nothing;
            client->write(reply);
            client->waitForBytesWritten(1000);
            client->disconnectFromHost();
            delete client;
            return answer.get();
        };
        QCOMPARE(says("HTTP/1.1 200 OK\r\n\r\n..document-format-supported..image/urf"), Computer::Reply::Ready);
        QCOMPARE(says("HTTP/1.1 200 OK\r\n\r\n..document-format-supported..application/postscript"), Computer::Reply::Driver);
        QCOMPARE(says("HTTP/1.1 401 Unauthorized\r\n\r\n"), Computer::Reply::Account);
        QCOMPARE(says("HTTP/1.1 426 Upgrade Required\r\n\r\n"), Computer::Reply::Nothing);
        const quint16 port = server.serverPort();
        server.close();
        QCOMPARE(Computer::askPrinter("127.0.0.1", port, "/ipp/print"), Computer::Reply::Driver);
    }
    void findsExtras()
    {
        const QByteArray home = qgetenv("HOME"), desktop = qgetenv("XDG_CURRENT_DESKTOP"), lang = qgetenv("LANG");
        QTemporaryDir other;
        qputenv("HOME", other.path().toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "test");
        qputenv("LANG", "ko_KR.UTF-8");
        QVERIFY(QDir(other.path()).mkpath(".var/app/com.valvesoftware.Steam") && QDir(other.path()).mkpath(".config/fcitx5"));
        QFile profile(other.filePath(".config/fcitx5/profile"));
        QVERIFY(profile.open(QIODevice::WriteOnly) && profile.write("[Groups/0/Items/1]\nName=mozc\n") > 0);
        profile.close();
        const QJsonArray found = Computer::look()["answers"].toObject()["extras"].toArray();
        qputenv("HOME", home);
        qputenv("XDG_CURRENT_DESKTOP", desktop);
        qputenv("LANG", lang);
        for (const char *extra : {"gaming", "input-ja", "input-ko"})
            QVERIFY2(found.contains(extra), extra);
        QVERIFY(!found.contains("input-zh") && !found.contains("backup"));
    }
    void takesDuxShell()
    {
        const QByteArray home = qgetenv("HOME"), desktop = qgetenv("XDG_CURRENT_DESKTOP");
        QTemporaryDir other;
        const auto write = [&](const QString &name, const QByteArray &text) {
            QFile file(other.filePath(name));
            QVERIFY(QDir().mkpath(QFileInfo(file).path()) && file.open(QIODevice::WriteOnly) && file.write(text) > 0);
        };
        write(".config/dms/settings.json", QJsonDocument(QJsonObject{{"configVersion", 55}, {"acMonitorTimeout", 300}, {"fontScale", 1.1}, {"greeterAutoLogin", true}, {"customThemeFile", other.filePath("t.json")},
            {"barConfigs", QJsonArray{QJsonObject{{"id", "default"}, {"screenPreferences", QJsonArray{"DP-4"}}, {"logo", "/usr/share/duxova/logo.svg"}, {"mine", "/home/me/x.svg"}}, QJsonObject{{"id", "two"}, {"screenPreferences", QJsonArray{"DP-5"}}}}}}).toJson());
        write("t.json", "{\"dark\":{}}");
        write(".local/state/dms/session.json", QJsonDocument(QJsonObject{{"wallpaperPath", "#223344"}, {"locale", "en"}, {"isLightMode", true}, {"vpnLastConnected", "secret"}, {"launcherQueryHistory", QJsonArray{"secret"}}}).toJson());
        write(".config/dms/plugin_settings.json", "{\"weather\":{\"enabled\":true}}");
        write(".config/dms/plugins.lock.json", "{\"plugins\":{}}");
        write(".config/niri/dms/binds.kdl", "binds {}");
        qputenv("HOME", other.path().toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "Hyprland");
        const QJsonObject found = Computer::look();
        qputenv("HOME", home);
        qputenv("XDG_CURRENT_DESKTOP", desktop);
        const QJsonObject shell = found["answers"].toObject()["dux_shell"].toObject(), settings = shell["settings"].toObject();
        QVERIFY(!QJsonDocument(shell).toJson().contains("secret") && !QJsonDocument(shell).toJson().contains(other.path().toUtf8()));
        QVERIFY(settings["acMonitorTimeout"].isNull() && settings["greeterAutoLogin"].isNull());
        QCOMPARE(settings["fontScale"].toDouble(), 1.1);
        QCOMPARE(settings["barConfigs"].toArray(), (QJsonArray{QJsonObject{{"id", "default"}, {"screenPreferences", QJsonArray{"all"}}, {"logo", "/usr/share/duxova/logo.svg"}}, QJsonObject{{"id", "two"}, {"screenPreferences", QJsonArray{"DP-5"}}}}));
        QCOMPARE(shell["session"].toObject()["wallpaperPath"].toString(), "#223344");
        QCOMPARE(shell["files"].toObject(), (QJsonObject{{"niri/dms/binds.kdl", "binds {}"}, {"dms/theme.json", "{\"dark\":{}}"}}));
        QVERIFY(!shell.contains("plugins"));
        QCOMPARE(found["answers"].toObject()["desktop"].toObject()["window_manager"].toString(), "hyprland");
        computer(found["answers"].toObject());
        Liftoff l;
        const auto session = [&] { return l.build(false)["dux_shell"].toObject()["session"].toObject(); };
        QCOMPARE(session()["locale"].toString(), "en");
        QVERIFY(session()["isLightMode"].toBool());
        l.take("theme", false);
        l.set("system.language", "nl_NL");
        QVERIFY(session()["isLightMode"].isNull());
        QVERIFY(!session().contains("locale"));
        l.take("dux_shell", false);
        QVERIFY(!l.build(false).contains("dux_shell"));
    }
    void languagesOfDuxShell()
    {
        const Texts t;
        for (const char *full : {"en_GB", "nl_NL", "de_CH", "pt_PT"})
            QVERIFY2(t.shell(full) >= 80, full);
        QVERIFY(t.shell("sv_SE") > 0 && t.shell("sv_SE") < 80 && t.shell("zh_TW") < t.shell("zh_CN"));
        QCOMPARE(t.shell("da_DK"), 0);
    }
    void builds()
    {
        computer({{"system", QJsonObject{{"language", "nl_NL"}, {"time_zone", "Europe/Amsterdam"}, {"hostname", "pc"}}},
                  {"user", QJsonObject{{"name", "jane"}, {"full_name", "Jane"}}},
                  {"screens", QJsonArray{QJsonObject{{"id", "GSM7707"}, {"name", "LG"}, {"scale", 1.5}}}},
                  {"settings", QJsonObject{{"clock", "24h"}, {"theme", "dark"}}}, {"extras", QJsonArray{"gaming"}},
                  {"wifi", QJsonArray{QJsonObject{{"name", "Old"}, {"used", 1}, {"security", "wpa"}, {"password", "12345678"}}, QJsonObject{{"name", "Home"}, {"used", 9}, {"security", "wpa"}, {"password", "87654321"}}}}});
        Liftoff l;
        QJsonObject a = l.build(false);
        QCOMPARE(a["wifi"].toArray().size(), 1);  // only the network in use
        QCOMPARE(a["wifi"].toArray().first(), QJsonValue(QJsonObject{{"name", "Home"}, {"security", "wpa"}, {"password", "87654321"}}));
        QCOMPARE(a["screens"].toArray().first(), QJsonValue(QJsonObject{{"id", "GSM7707"}, {"scale", 1.5}}));
        QVERIFY(!a["user"].toObject().contains("password_hash"));
        l.setProperty("password", "secret");
        QVERIFY(!a.contains("disk"));
        l.setProperty("passphrase", "open sesame");
        QCOMPARE(l.build(false)["disk"].toObject(), (QJsonObject{{"encrypt", true}, {"passphrase", "open sesame"}}));
        l.set("disk.encrypt", false);
        QVERIFY(!l.build(false)["disk"].toObject().contains("passphrase"));
        l.set("disk.encrypt", true);
        a = l.build(false);
        QVERIFY(a["user"].toObject()["password_hash"].toString().startsWith("$6$"));
        a = l.build(true);
        QCOMPARE(a["disk"].toObject()["passphrase"].toString(), "open sesame");
        QVERIFY(!a.contains("wifi") && !a.contains("screens"));
        QCOMPARE(a["extras"].toArray(), QJsonArray{"gaming"});
        for (const char *key : {"language", "account", "theme", "hostname", "wifi", "screens", "extras"})
            l.take(key, false);
        l.set("disk", {});
        l.setProperty("passphrase", "");
        a = l.build(false);
        QCOMPARE(a.take("came_from").toString(), QSysInfo::productType());
        QCOMPARE(a, (QJsonObject{{"duxova_answers", 1}, {"made_with", "liftoff"}, {"desktop", QJsonObject{{"window_manager", "niri"}}}}));
    }
    void counts()
    {
        QTemporaryDir own;
        qputenv("XDG_CONFIG_HOME", own.path().toUtf8());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QList<QByteArray> came;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [&came, socket, all = std::make_shared<QByteArray>()] {
                *all += socket->readAll();
                if (!all->endsWith('}'))
                    return;
                came.append(*all);
                socket->write("HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
            });
        });
        computer({{"user", QJsonObject{{"name", "jane"}, {"full_name", "Jane Doe"}}}});
        {
            Liftoff l;  // no address: nothing is counted, and nobody is told that it is
            QVERIFY(!l.counts() && !l.build(false).contains("count"));
        }
        qputenv("LIFTOFF_COUNT", QString("http://127.0.0.1:%1/").arg(server.serverPort()).toUtf8());
        {
            Liftoff l;
            QVERIFY(l.counts() && l.counting() && l.build(false)["count"].toBool());
            QTest::qWait(200);
            QCOMPARE(came.size(), 0);  // not by itself
            l.opened();
            l.opened();
            QTRY_COMPARE(came.size(), 1);
            const QJsonObject said = QJsonDocument::fromJson(came[0].mid(came[0].indexOf("\r\n\r\n") + 4)).object();
            QCOMPARE(said.keys(), (QStringList{"language", "system", "version", "what"}));
            QVERIFY(!came[0].contains("ane"));
            QCOMPARE(l.message("made").keys(), (QStringList{"kind", "language", "mode", "system", "version", "what"}));
            l.setCounting(false);
        }
        {
            Liftoff l;  // it is remembered, and goes along
            QVERIFY(l.counts() && !l.counting() && l.build(false)["count"] == QJsonValue(false));
            QSettings("duxova", "liftoff").remove("counted");
            l.opened();
            QTest::qWait(300);
            QCOMPARE(came.size(), 1);
        }
        qunsetenv("LIFTOFF_COUNT");
        qunsetenv("XDG_CONFIG_HOME");
    }
    void picture()
    {
        QImage big(3000, 2000, QImage::Format_RGB32);
        big.fill(Qt::darkCyan);
        big.save(dir.filePath("big.png"));
        const auto back = QImage::fromData(QByteArray::fromBase64(Answers::picture(dir.filePath("big.png"), 512, 1 << 20, true).toLatin1()));
        QCOMPARE(back.size(), QSize(512, 512));
        QVERIFY(Answers::picture(dir.filePath("engine"), 512, 1 << 20, true).isEmpty());
    }
    void makesIso()
    {
        const QString iso = image(dir.filePath("iso")), target = dir.filePath("mine.iso");
        const QByteArray before = bytes(iso);
        Liftoff l;
        QCOMPARE(l.property("image").toString(), iso);
        l.choose("image");
        l.start(QUrl::fromLocalFile(target));
        QTRY_COMPARE(l.property("state").toString(), "done");
        QCOMPARE(bytes(iso), before);
        QVERIFY(bytes(target).contains("DUXOVA-ANSWERS\n"));
        QCOMPARE(l.property("result").toString(), QDir::toNativeSeparators(target));
        QCOMPARE(l.property("resultSize").toLongLong(), QFileInfo(target).size());
        QCOMPARE(l.property("images").toList()[0].toMap()["filled"], QVariant(false));
        QVERIFY(QFile::copy(target, dir.filePath("iso/Duxova-mine.iso")));  // with choices in it
        const QVariantList both = Liftoff().property("images").toList();
        QVERIFY(QFile::remove(dir.filePath("iso/Duxova-mine.iso")));
        QCOMPARE(both.size(), 2);
        for (const QVariant &one : both)
            QCOMPARE(one.toMap()["filled"].toBool(), one.toMap()["file"] == "Duxova-mine.iso");
#ifndef Q_OS_WIN  // there the folder decides who may read it
        QVERIFY(!(QFile::permissions(target) & (QFile::ReadGroup | QFile::ReadOther)));
#endif
        l.home();
        l.start(QUrl::fromLocalFile(iso));  // never over the ISO itself
        QTRY_COMPARE(l.property("problem").toString(), "same");
        QCOMPARE(bytes(iso), before);
    }
    void saysHowFast()
    {
        // LIFTOFF_BIG is a folder with a real ISO: a small one is ready before there is a speed.
        if (!qEnvironmentVariableIsSet("LIFTOFF_BIG"))
            return;
        const QByteArray images = qgetenv("LIFTOFF_IMAGES");
        qputenv("LIFTOFF_IMAGES", qgetenv("LIFTOFF_BIG"));
        Liftoff l;
        qputenv("LIFTOFF_IMAGES", images);
        QStringList said;
        connect(&l, &Liftoff::stateChanged, &l, [&] {
            const QString now = QString("%1/s, %2 min").arg(l.sizeText(l.property("speed").toDouble(), 0)).arg(l.property("minutes").toInt());
            if (l.property("speed").toDouble() > 0 && (said.isEmpty() || said.last() != now))
                said.append(now);
        });
        l.choose("image");
        l.start(QUrl::fromLocalFile(qEnvironmentVariable("LIFTOFF_BIG") + "/made.iso"));
        QTRY_COMPARE_WITH_TIMEOUT(l.property("state").toString(), "done", 60000);
        QFile::remove(qEnvironmentVariable("LIFTOFF_BIG") + "/made.iso");
        qInfo() << said;
        QVERIFY(!said.isEmpty());
    }
    void waitsForPrinters()
    {
        const QString target = dir.filePath("quick.iso");
        image(dir.filePath("iso"));
        computer({{"printers", QJsonArray{QJsonObject{{"name", "A"}, {"uri", "ipp://a/"}, {"state", "ready"}, {"take", true}}}}});
        qputenv("LIFTOFF_SLOW", "500");
        {
            Liftoff l;
            l.choose("image");
            l.start(QUrl::fromLocalFile(target));
            QTest::qWait(200);
            QCOMPARE(l.property("state").toString(), "preparing");
            QTRY_COMPARE(l.property("state").toString(), "done");
            QVERIFY(bytes(target).contains("ipp://a/"));
        }
        {
            Liftoff l;  // nobody has to wait for it to stop
            l.choose("image");
            l.start(QUrl::fromLocalFile(target));
            QTest::qWait(200);
            l.cancel();
            QCOMPARE(l.property("state").toString(), "home");
            QTest::qWait(500);
            QCOMPARE(l.property("state").toString(), "home");
        }
        {
            Liftoff l;  // nor for what stays behind
            l.choose("image");
            l.take("printers", false);
            l.start(QUrl::fromLocalFile(target));
            QTRY_COMPARE_WITH_TIMEOUT(l.property("state").toString(), "done", 450);
        }
        qunsetenv("LIFTOFF_SLOW");
    }
    void writesStick()
    {
        image(dir.filePath("iso"));
        const QByteArray drives = "if [ \"$1\" = drives ]; then echo '{\"drives\":[{\"device\":\"/dev/sdz\",\"name\":\"Stick\",\"size\":8e9,\"labels\":[]}]}'; exit; fi\n";
        engine(drives + "echo \"$@\" > '" + dir.filePath("said").toUtf8() + "'; cp \"$5\" '" + dir.filePath("tail").toUtf8() + "'\necho '{\"step\":\"writing\",\"part\":0.5}'; sleep 0.1; echo '{\"done\":true}'\n");
        Liftoff l;
        QTRY_COMPARE(l.property("drive").toString(), "/dev/sdz");  // the only one is chosen
        QSignalSpy spy(&l, &Liftoff::stateChanged);
        l.start();
        QTRY_COMPARE(l.property("state").toString(), "done");
        QVERIFY(bytes(dir.filePath("tail")).startsWith("DUXOVA-ANSWERS\n"));
        const QString code = l.property("code").toString();
        QVERIFY(QRegularExpression("^[2-9A-HJKMNP-Z]{8}$").match(code).hasMatch());
        QVERIFY(bytes(dir.filePath("tail")).contains("\"sealed\""));
        const QByteArrayList said = bytes(dir.filePath("said")).trimmed().split(' ');
        QCOMPARE(said[2], QByteArray("/dev/sdz"));
        QCOMPARE(said.last(), QByteArray::number(2048 * 512));
        QVERIFY(!QFile::exists(said[4]));  // the secrets are gone
        l.home();
        QCOMPARE(l.property("driveName").toString(), l.property("drives").toList()[0].toMap()["name"].toString());
        // Once from the drive: a helper asks for it, and only then it restarts.
        const auto program = [&](const QString &name, const QByteArray &does) {
            QFile f(dir.filePath("bin/" + name));
            QVERIFY(QDir().mkpath(dir.filePath("bin")) && f.open(QIODevice::WriteOnly));
            f.write("#!/bin/sh\n" + does);
            f.close();
            f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        };
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", dir.filePath("bin").toUtf8() + ":" + path);
        const QString restarted = dir.filePath("restarted");
        program("systemctl", "echo \"$@\" > " + restarted.toUtf8());
        for (const auto &[code, state] : {std::pair<int, const char *>{1, "failed"}, {126, ""}}) {
            program("pkexec", "exit " + QByteArray::number(code));
            l.startFromDrive();
            QCOMPARE(l.property("starting").toString(), "busy");
            QTRY_COMPARE(l.property("starting").toString(), state);
            QVERIFY(!QFile::exists(restarted));
        }
        program("pkexec", "case \"$1 $2\" in */start-from-drive\\ /dev/*) read -r code; echo \"$code\" > " + dir.filePath("code").toUtf8() + "; exit 0 ;; esac; exit 1");
        l.startFromDrive();
        QTRY_COMPARE(bytes(restarted), QByteArray("reboot\n"));
        QCOMPARE(bytes(dir.filePath("code")).trimmed(), code.toLatin1());
        // Done: the drive can be taken out, after its parts are free.
        const QString asked = dir.filePath("asked");
        for (const bool can : {false, true}) {
            program("udisksctl", "echo \"$@\" >> " + asked.toUtf8() + (can ? "" : "; exit 1"));
            QFile::remove(asked);
            l.setProperty("state", "done");
            l.finish();
            QCOMPARE(l.property("state").toString(), "home");
            QTRY_COMPARE(bytes(asked), QByteArray("power-off --no-user-interaction -b /dev/sdz\n"));
            QTRY_COMPARE(l.property("released").toBool(), can);
        }
        QFile::remove(asked);
        l.setProperty("state", "failed");
        l.finish();
        QTest::qWait(100);
        QVERIFY(!QFile::exists(asked));
        qputenv("PATH", path);
        l.setProperty("plain", true);
        l.start();
        QTRY_COMPARE(l.property("state").toString(), "done");
        QCOMPARE(bytes(dir.filePath("tail")), QByteArray(4096 * 512, '\0'));  // nothing of this computer
        l.setProperty("plain", false);
        l.home();
        engine(drives + "echo '{\"error\":\"gone\",\"code\":\"removed\"}'; exit 1\n");
        l.start();
        QTRY_COMPARE(l.property("problem").toString(), "removed");
        l.home();
        engine(drives + "echo '{\"step\":\"writing\",\"part\":0.1}'; cat > /dev/null; echo '{\"error\":\"cancelled\",\"code\":\"cancelled\"}'; exit 3\n");
        l.start();
        QTRY_COMPARE(l.property("part").toDouble(), 0.1);
        l.cancel();
        QTRY_COMPARE(l.property("state").toString(), "home");
    }
    void downloads()
    {
        const QString iso = image(dir.path(), "Duxova-45-20270201-x86_64.iso");
        const auto release = [&](const QByteArray &sum) {
            QFile f(dir.filePath("releases.json"));
            (void)f.open(QIODevice::WriteOnly);
            f.write(QJsonDocument(QJsonObject{{"stable", QJsonObject{{"version", "45"}, {"date", "20270201"}, {"url", QUrl::fromLocalFile(iso).toString()}, {"size", 4 << 20}, {"sha256", QString::fromLatin1(sum)}}}}).toJson());
            f.close();
            qputenv("LIFTOFF_RELEASES", QUrl::fromLocalFile(f.fileName()).toEncoded());
        };
        release(QByteArray(64, '0'));
        qputenv("LIFTOFF_METERED", "1");  // then nothing comes by itself
        {
            Liftoff l;
            QTRY_COMPARE(l.property("image").toString(), "stable");
            l.choose("image");
            l.start(QUrl::fromLocalFile(dir.filePath("out.iso")));
            QTRY_COMPARE(l.property("problem").toString(), "damaged");
            QVERIFY(QDir(dir.filePath("iso")).isEmpty());
        }
        release(QCryptographicHash::hash(bytes(iso), QCryptographicHash::Sha256).toHex());
        Liftoff l;
        QTRY_COMPARE(l.property("image").toString(), "stable");
        l.choose("image");
        l.start(QUrl::fromLocalFile(dir.filePath("out.iso")));
        QTRY_COMPARE(l.property("state").toString(), "done");
        QVERIFY(QFile::exists(dir.filePath("iso/Duxova-45-20270201-x86_64.iso")));
    }
    void saysHowFastItComes()
    {
        QDir(dir.filePath("iso")).removeRecursively();
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const qint64 size = 4 << 20;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            s->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(size) + "\r\n\r\n");
            auto *t = new QTimer(s);
            auto sent = std::make_shared<qint64>(0);
            connect(t, &QTimer::timeout, s, [=] {  // a megabyte each second
                if (*sent >= size) return t->stop();
                s->write(QByteArray(100000, 'x').left(size - *sent));
                *sent += 100000;
            });
            t->start(100);
        });
        QFile f(dir.filePath("releases.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{"stable", QJsonObject{{"version", "45"}, {"date", "20270201"}, {"url", QString("http://127.0.0.1:%1/Duxova-45-20270201-x86_64.iso").arg(server.serverPort())}, {"size", size}, {"sha256", QString(64, '0')}}}}).toJson());
        f.close();
        qputenv("LIFTOFF_RELEASES", QUrl::fromLocalFile(f.fileName()).toEncoded());
        qputenv("LIFTOFF_METERED", "0");
        Liftoff l;
        QTRY_VERIFY(l.property("fetched").toDouble() > 0);
        QCOMPARE(l.property("fetchSpeed").toDouble(), 0.0);  // not yet
        QTRY_VERIFY(l.property("fetchSpeed").toDouble() > 0);
        const double speed = l.property("fetchSpeed").toDouble();
        QVERIFY2(speed > 5e5 && speed < 1.3e6, qPrintable(QString::number(speed)));
        QCOMPARE(l.property("fetchMinutes").toInt(), 0);
        l.stopFetch();
        qputenv("LIFTOFF_METERED", "1");
    }
    void skipsTheCheck()
    {
        image(dir.filePath("iso"));
        engine("if [ \"$1\" = drives ]; then echo '{\"drives\":[{\"device\":\"/dev/sdz\",\"name\":\"Stick\",\"size\":8e9,\"labels\":[]}]}'; exit; fi\n"
               "echo '{\"step\":\"verifying\",\"part\":0.2}'\nif read -r line; then echo '{\"done\":true}'; else echo '{\"error\":\"x\",\"code\":\"cancelled\"}'; exit 3; fi\n");
        Liftoff l;
        QTRY_COMPARE(l.property("drive").toString(), "/dev/sdz");
        l.start();
        QTRY_COMPARE(l.property("state").toString(), "verifying");
        l.skipCheck();
        QTRY_COMPARE(l.property("state").toString(), "done");
    }
    void saysTheMakerOnce()
    {
        engine("echo '{\"drives\":[{\"device\":\"/dev/sdz\",\"name\":\"Samsung SAMSUNG Flash\",\"size\":8e9,\"labels\":[]}]}'\n");
        Liftoff l;
        QTRY_COMPARE(l.property("drives").toList().value(0).toMap()["name"].toString(), "SAMSUNG Flash");
    }
    void showsTimeCalmly()
    {
        QCOMPARE(Liftoff::calmMinutes(-1, 170), 3);
        QCOMPARE(Liftoff::calmMinutes(3, 185), 3);   // a little longer changes nothing
        QCOMPARE(Liftoff::calmMinutes(3, 119), 2);
        QCOMPARE(Liftoff::calmMinutes(2, 300), 5);   // much longer does
        QCOMPARE(Liftoff::calmMinutes(1, 50), 0);
        QCOMPARE(Liftoff::calmMinutes(0, 75), 0);
    }
    void fetchesByItself()
    {
        const QString iso = image(dir.path(), "Duxova-45-20270201-x86_64.iso"), here = dir.filePath("iso/Duxova-45-20270201-x86_64.iso");
        QFile f(dir.filePath("releases.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{"stable", QJsonObject{{"version", "45"}, {"date", "20270201"}, {"url", QUrl::fromLocalFile(iso).toString()}, {"size", 4 << 20},
                {"sha256", QString::fromLatin1(QCryptographicHash::hash(bytes(iso), QCryptographicHash::Sha256).toHex())}}}}).toJson());
        f.close();
        qputenv("LIFTOFF_RELEASES", QUrl::fromLocalFile(f.fileName()).toEncoded());
        qputenv("LIFTOFF_METERED", "1");
        {
            Liftoff l;
            QTRY_COMPARE(l.property("image").toString(), "stable");
            QTest::qWait(100);
            QVERIFY(!QFile::exists(here));
        }
        qputenv("LIFTOFF_METERED", "0");
        {
            Liftoff l;
            QTRY_COMPARE(l.property("fetched").toDouble(), 0.0);
            l.stopFetch();
            QCOMPARE(l.property("fetched").toDouble(), -1.0);
            QCOMPARE(l.property("problem").toString(), "");
            QVERIFY(QDir(dir.filePath("iso")).isEmpty());
            l.fetch("stable");
            QTRY_COMPARE(l.property("image").toString(), here);
            QCOMPARE(l.property("state").toString(), "home");
        }
        QFile::remove(here);
        const QString old = image(dir.filePath("iso"));
        Liftoff l;
        QTRY_VERIFY(!l.property("releases").toMap().isEmpty());
        QCOMPARE(l.property("image").toString(), old);  // what is here is chosen, and nothing is downloaded
        QCOMPARE(l.property("fetched").toDouble(), -1.0);
    }
    void updatesItself()
    {
        const auto put = [](const QString &path, const QByteArray &data) { QFile f(path); return f.open(QIODevice::WriteOnly) && f.write(data) == data.size(); };
        const QString app = dir.filePath("Liftoff.AppImage"), fresh = dir.filePath("fresh");
        QVERIFY(put(fresh, "#!/bin/sh\necho new > \"$0.ran\"\n"));
        const auto offer = [&](const QString &version, const QByteArray &sum) {
            put(app, "old");
            QFile::setPermissions(app, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            put(dir.filePath("releases.json"), QJsonDocument(QJsonObject{{"liftoff", QJsonObject{{"version", version},
                {"linux-" + QSysInfo::buildCpuArchitecture(), QJsonObject{{"url", QUrl::fromLocalFile(fresh).toString()}, {"size", bytes(fresh).size()}, {"sha256", QString::fromLatin1(sum)}}}}}}).toJson());
            qputenv("LIFTOFF_RELEASES", QUrl::fromLocalFile(dir.filePath("releases.json")).toEncoded());
        };
        const auto state = [](const Liftoff &l) { return l.property("update").toMap()["state"].toString(); };
        const QByteArray sum = QCryptographicHash::hash(bytes(fresh), QCryptographicHash::Sha256).toHex();
        const QByteArray metered = qgetenv("LIFTOFF_METERED");
        qputenv("LIFTOFF_METERED", "1");  // then it only offers
        const auto offered = [&] { Liftoff l; QTest::qWait(150); return !l.property("update").toMap().isEmpty(); };
        offer("99.0", sum);
        QVERIFY(!offered());  // installed by a package
        qputenv("APPIMAGE", app.toUtf8());
        QVERIFY(offered());
        offer(LIFTOFF_VERSION, sum);
        QVERIFY(!offered());
        offer("0.0.9", sum);
        QVERIFY(!offered());  // never back to an older one
        offer("99.0", QByteArray(64, '0'));
        {
            Liftoff l;
            QTRY_VERIFY(!l.property("update").toMap().isEmpty());
            l.fetchUpdate();
            QTRY_COMPARE(state(l), "failed");
        }
        QCOMPARE(bytes(app), "old");
        QVERIFY(!QFile::exists(app + ".new") && !QFile::exists(app + ".new.part"));
        offer("99.0", sum);
        {
            Liftoff l;
            QTRY_VERIFY(!l.property("update").toMap().isEmpty());
            l.fetchUpdate();
            QTRY_COMPARE(state(l), "ready");
            QCOMPARE(bytes(app), "old");  // until it closes
            l.reopen();
            QCOMPARE(bytes(app), bytes(fresh));
            QTRY_VERIFY(QFile::exists(app + ".ran"));
        }
        offer("99.0", sum);
        {
            Liftoff l;
            QTRY_VERIFY(!l.property("update").toMap().isEmpty());
            l.fetchUpdate();
            QTRY_COMPARE(state(l), "ready");
        }
        QCOMPARE(bytes(app), bytes(fresh));  // also without opening it again
        // Without a limit it goes by itself: at once, or when it closes for who is busy already. And each version once.
        qputenv("LIFTOFF_METERED", "0");
        QSettings settings("duxova", "liftoff");
        for (const bool busy : {false, true}) {
            settings.remove("update");
            settings.sync();
            QFile::remove(app + ".ran");
            offer("99.0", sum);
            {
                Liftoff l;
                QEvent press(QEvent::MouseButtonPress);
                if (busy)
                    l.eventFilter(&l, &press);
                if (busy) {
                    QTRY_COMPARE(state(l), "ready");
                    QCOMPARE(bytes(app), "old");
                } else {
                    QTRY_VERIFY(QFile::exists(app + ".ran"));
                }
            }
            QCOMPARE(bytes(app), bytes(fresh));
            QCOMPARE(QFile::exists(app + ".ran"), !busy);
        }
        offer("99.0", sum);
        {
            Liftoff l;
            QTRY_VERIFY(!l.property("update").toMap().isEmpty());
            QTest::qWait(200);
            QCOMPARE(state(l), "");
        }
        QCOMPARE(bytes(app), "old");
        // One that is not right changes nothing, and does not bother anybody.
        offer("99.1", QByteArray(64, '0'));
        {
            Liftoff l;
            QTRY_VERIFY(!l.property("update").toMap().isEmpty());
            QTRY_COMPARE(state(l), "");
            QVERIFY(!QFile::exists(app + ".new"));
        }
        QCOMPARE(bytes(app), "old");
        settings.remove("update");
        metered.isNull() ? qunsetenv("LIFTOFF_METERED") : qputenv("LIFTOFF_METERED", metered);
        qunsetenv("APPIMAGE");
    }
    void licenses()
    {
        // Every text that the About window names is in the app.
        QFile screen(QFINDTESTDATA("../qml/About.qml"));
        QVERIFY(screen.open(QIODevice::ReadOnly));
        Liftoff l;
        int found = 0;
        static const QRegularExpression name("\"(LICENSE(?:S/[^\"]+)?)\"");
        for (auto all = name.globalMatch(QString::fromUtf8(screen.readAll())); all.hasNext(); ++found) {
            const QString file = all.next().captured(1);
            QVERIFY2(l.license({file}).size() > 1000, qPrintable(file));
        }
        QCOMPARE(found, 7);
    }
    void texts()
    {
        QFile f(":/i18n/texts.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject all = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = all.begin(); it != all.end(); ++it)
            for (const char *language : {"en", "nl", "de", "fr", "es", "it", "pt", "pl", "ru", "uk", "sv", "hu", "vi", "ja", "ko", "zh"}) {
                const QString text = it->toObject()[language].toString();
                QVERIFY2(!text.isEmpty(), qPrintable(it.key() + " " + language));
                QVERIFY2(text.count("%1") == it->toObject()["en"].toString().count("%1"), qPrintable(it.key() + " " + language));
            }
    }
};
QTEST_MAIN(Core)
#include "core.moc"
