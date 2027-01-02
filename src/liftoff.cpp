#include "liftoff.h"
#include "answers.h"
#include "computer.h"
#include "download.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkInformation>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QEvent>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThreadPool>
#include <QTimeZone>
#include <QUrl>
#include <QVersionNumber>
#include <cmath>
#include <filesystem>
#include <utility>
#ifdef Q_OS_WIN
#include "on_windows.h"
#include <windows.h>
#include <shellapi.h>
#endif

static const QStringList channels = {"stable", "testing"};

Liftoff::Liftoff(QObject *parent) : QObject(parent)
{
#ifdef Q_OS_LINUX
    m_canRestart = QDir("/sys/firmware/efi").exists() && !QStandardPaths::findExecutable("systemctl").isEmpty();
    m_canStart = m_canRestart && QFile::exists(starter()) && !QStandardPaths::findExecutable("pkexec").isEmpty()
        && !QStandardPaths::findExecutable("efibootmgr", {"/usr/sbin", "/usr/bin", "/sbin"}).isEmpty();
#elif defined(Q_OS_WIN)
    m_canRestart = m_canStart = Windows::uefi();
#endif
    if (!self().isEmpty())
        QTimer::singleShot(updated() ? 5000 : 0, this, [] { QFile::remove(self() + ".old"); });  // Windows keeps the running one until it is closed
    m_poll.setInterval(2000);
    connect(&m_poll, &QTimer::timeout, this, &Liftoff::findDrives);
    m_poll.start();
    findDrives();
    // Linux and Windows both know whether a connection has a limit, such as that of a phone.
    if (QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Metered)) {
        m_metered = QNetworkInformation::instance()->isMetered();
        connect(QNetworkInformation::instance(), &QNetworkInformation::isMeteredChanged, this, [this](bool metered) { m_metered = metered; emit changed(); });
    }
    if (const QString other = qEnvironmentVariable("LIFTOFF_METERED"); !other.isEmpty())
        m_metered = other == "1";
    m_counting = QSettings("duxova", "liftoff").value("count", true).toBool();
    findImages();
    findReleases();
    look();
}

Liftoff::~Liftoff()
{
    QThreadPool::globalInstance()->waitForDone();  // what still looks around, such as for printers, answers this object
    delete m_download;
    delete m_updating;
    if (m_writer) {
        m_writer->disconnect(this);
        m_writer->closeWriteChannel();
        if (!m_writer->waitForFinished(5000))
            m_writer->kill();
    }
    useUpdate();  // for the next time
}

// Next to the engine: the small program that talks to the firmware.
QString Liftoff::starter() const { return QFileInfo(engine()).absolutePath() + "/start-from-drive"; }

QString Liftoff::engine() const
{
    const QString other = qEnvironmentVariable("LIFTOFF_ENGINE");
    if (!other.isEmpty())
        return other;
#ifdef Q_OS_WIN
    return QCoreApplication::applicationFilePath();  // it is in the app itself
#endif
    for (const QString &path : {QCoreApplication::applicationDirPath() + "/liftoff-engine", QCoreApplication::applicationDirPath() + "/../libexec/duxova-liftoff/liftoff-engine"})
        if (QFileInfo(path).isFile())
            return path;
    return "liftoff-engine";
}

// Only Windows asks for an administrator here; on Linux the engine has a helper that asks.
QStringList Liftoff::engineArguments(const QStringList &arguments, bool administrator) const
{
#ifdef Q_OS_WIN
    if (!qEnvironmentVariableIsSet("LIFTOFF_ENGINE"))
        return (administrator ? QStringList{"--elevated", "--engine"} : QStringList{"--engine"}) + arguments;
#else
    Q_UNUSED(administrator);
#endif
    return arguments;
}

// ---------------------------------------------------------------- counting

QUrl Liftoff::countAddress()
{
    if (qEnvironmentVariableIsSet("LIFTOFF_COUNT"))
        return QUrl(qEnvironmentVariable("LIFTOFF_COUNT"));
    return qEnvironmentVariableIsSet("LIFTOFF_COMPUTER") ? QUrl() : QUrl(countUrl);  // tests and pictures are no users
}

void Liftoff::setCounting(bool on)
{
    m_counting = on;
    QSettings("duxova", "liftoff").setValue("count", on);
    emit changed();
}

QVariantMap Liftoff::message(const QString &what) const
{
    QVariantMap said{{"what", what}, {"system", QSysInfo::productType().toLower()}, {"language", QLocale::system().language() == QLocale::C ? "en" : QLocale::system().name().section('_', 0, 0)}, {"version", m_version}};
    if (what != "opened") {
        said["kind"] = m_drive == "image" ? "image" : "stick";
        said["mode"] = m_plain ? "plain" : m_mode == "fine" ? "fine" : "simple";
    }
    return said;
}

void Liftoff::count(const QString &what)
{
    if (!counts() || !m_counting)
        return;
    QNetworkRequest request(countAddress());
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader, "Duxova Liftoff");
    request.setTransferTimeout(10000);
    QNetworkReply *reply = m_net.post(request, QJsonDocument(QJsonObject::fromVariantMap(message(what))).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);  // it is no problem of anybody when this fails
}

void Liftoff::opened()
{
    if (!counts() || !m_counting)
        return;
    // The day stays on this computer.
    QSettings settings("duxova", "liftoff");
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    if (settings.value("counted").toString() == today)
        return;
    settings.setValue("counted", today);
    count("opened");
}

// ---------------------------------------------------------------- this computer

void Liftoff::look()
{
    m_looking = m_searching = true;
    emit changed();
    const auto done = [this](const QJsonObject &found) {
        m_answers = found["answers"].toObject();
        if (!m_printers.isEmpty())
            m_answers["printers"] = m_printers;
        m_files = found["files"].toObject();
        m_facts = found["facts"].toObject();
        // The network in use last goes along; the others are there to choose.
        QJsonArray networks = m_answers["wifi"].toArray();
        QList<QJsonObject> order;
        for (const auto n : networks)
            order.append(n.toObject());
        std::sort(order.begin(), order.end(), [](const QJsonObject &a, const QJsonObject &b) { return a["used"].toDouble() > b["used"].toDouble(); });
        networks = {};
        for (int i = 0; i < order.size(); i++) {
            order[i]["take"] = i == 0;
            networks.append(order[i]);
        }
        m_answers["wifi"] = networks;
        // The desktop of Duxova itself, so that nobody needs to know what a window manager is.
        if (QJsonObject desktop = m_answers["desktop"].toObject(); !desktop.contains("window_manager")) {
            desktop["window_manager"] = "niri";
            m_answers["desktop"] = desktop;
        }
        // From one Duxova to the next: two computers with the same name would be confusing.
        if (m_facts["duxova"].toBool() && !m_off.contains("hostname"))
            m_off.append("hostname");
        m_looking = false;
        emit changed();
    };
    const QString file = qEnvironmentVariable("LIFTOFF_COMPUTER");  // for the tests and the pictures
    if (!file.isEmpty()) {
        QFile f(file);
        QJsonObject found = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        const int slow = qEnvironmentVariableIntValue("LIFTOFF_SLOW");  // the printers come later, as on a real network
        if (slow) {
            QJsonObject answers = found["answers"].toObject();
            QTimer::singleShot(slow, this, [this, late = answers.take("printers").toArray()] { foundPrinters(late); });
            found["answers"] = answers;
        } else {
            m_searching = false;
        }
        done(found);
        return;
    }
    QThreadPool::globalInstance()->start([this, done] {
        const QJsonObject found = Computer::look();
        QMetaObject::invokeMethod(this, [done, found] { done(found); });
    });
    QThreadPool::globalInstance()->start([this] {
        const QJsonArray found = Computer::printersHere();
        QMetaObject::invokeMethod(this, [this, found] { foundPrinters(found); });
    });
}

void Liftoff::foundPrinters(const QJsonArray &found)
{
    m_printers = found;
    m_searching = false;
    if (!m_looking && !found.isEmpty())
        m_answers["printers"] = found;
    emit changed();
    if (std::exchange(m_prepared, false))
        prepared();
}

void Liftoff::take(const QString &key, bool on)
{
    m_off.removeAll(key);
    if (!on)
        m_off.append(key);
    emit changed();
}

static QJsonObject changedAt(QJsonObject object, const QStringList &path, const QVariant &value)
{
    const QString key = path.first();
    if (path.size() > 1)
        object[key] = changedAt(object[key].toObject(), path.mid(1), value);
    else if (value.isValid() && !value.isNull())
        object[key] = QJsonValue::fromVariant(value);
    else
        object.remove(key);
    return object;
}

void Liftoff::set(const QString &path, const QVariant &value)
{
    m_answers = changedAt(m_answers, path.split('.'), value);
    if (path == "system.language")  // the language of Dux Shell itself was chosen for the old one
        m_answers = changedAt(m_answers, {"dux_shell", "session", "locale"}, {});
    emit changed();
}

void Liftoff::setFile(const QString &key, const QUrl &file)
{
    m_files[key] = file.toLocalFile();
    take(key, true);
}

void Liftoff::setNetwork(int index, const QString &key, const QVariant &value)
{
    QJsonArray networks = m_answers["wifi"].toArray();
    if (index == networks.size())
        networks.append(QJsonObject{{"name", ""}, {"security", "wpa"}, {"take", true}});
    if (index < 0 || index >= networks.size())
        return;
    QJsonObject network = networks[index].toObject();
    network[key] = QJsonValue::fromVariant(value);
    networks[index] = network;
    m_answers["wifi"] = networks;
    emit changed();
}

QString Liftoff::license(const QStringList &files) const
{
    QStringList texts;
    for (const QString &name : files)
        if (QFile file(":/" + name); file.open(QIODevice::ReadOnly))
            texts.append(QString::fromUtf8(file.readAll()).trimmed());
    return texts.join("\n\n\n");
}

QString Liftoff::localeName(const QString &code) const
{
    const QLocale locale(code);
    QString language = locale.nativeLanguageName();
    if (!language.isEmpty())
        language[0] = language[0].toUpper();
    return language + " (" + locale.nativeTerritoryName() + ")";
}

QVariantList Liftoff::bootKeys() const { return Computer::bootKeys(); }

bool Liftoff::tiling() const
{
#ifdef Q_OS_WIN
    return Windows::roundCorners();
#endif
    static const QStringList known{"niri", "hyprland", "sway", "mango", "scroll", "miracle-wm", "river", "umbriel"};
    const QStringList names = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(QChar(':'));
    return std::any_of(names.begin(), names.end(), [](const QString &name) { return known.contains(name); });
}

int Liftoff::calmMinutes(int shown, double seconds)
{
    const int now = seconds < 55 ? 0 : int(std::ceil(seconds / 60));
    return shown < 0 || now < shown || seconds > (shown + 1.5) * 60 ? now : shown;
}

QString Liftoff::sizeText(double bytes, int decimals) const { return QLocale().formattedDataSize(qint64(bytes), bytes < 10e9 ? decimals : 0, QLocale::DataSizeSIFormat); }

QStringList Liftoff::languages() const
{
    QStringList out;
    for (const QLocale &locale : QLocale::matchingLocales(QLocale::AnyLanguage, QLocale::AnyScript, QLocale::AnyTerritory)) {
        static const QRegularExpression good("^[a-z]{2,3}_[A-Z]{2}$");
        if (good.match(locale.name()).hasMatch() && !locale.nativeLanguageName().isEmpty() && !out.contains(locale.name()))
            out.append(locale.name());
    }
    std::sort(out.begin(), out.end(), [this](const QString &a, const QString &b) { return localeName(a).localeAwareCompare(localeName(b)) < 0; });
    return out;
}

QStringList Liftoff::timeZones() const
{
    QStringList out;
    for (const QByteArray &zone : QTimeZone::availableTimeZoneIds())
        if (zone.contains('/') && !zone.startsWith("Etc/"))
            out.append(QString::fromLatin1(zone));
    return out;
}

QString Liftoff::accountName(const QString &name) const { return Answers::accountName(name); }

bool Liftoff::goodAccountName(const QString &name) const
{
    static const QRegularExpression good("^[a-z_][a-z0-9_-]{0,30}$");
    return good.match(name).hasMatch() && name != "root";
}

// ---------------------------------------------------------------- the answers

QJsonObject Liftoff::build(bool image) const
{
    const auto takes = [this](const char *key) { return !m_off.contains(key); };
    QJsonObject out{{"duxova_answers", 1}, {"made_with", "liftoff"}}, system = m_answers["system"].toObject(), user = m_answers["user"].toObject(), settings = m_answers["settings"].toObject();
    if (!takes("language")) { system.remove("language"); system.remove("time_zone"); for (const char *key : {"clock", "temperature", "first_day_of_week"}) settings.remove(key); }
    if (!takes("keyboard")) system.remove("keyboard");
    if (!takes("hostname")) system.remove("hostname");
    if (!takes("account")) user = {};
    else if (!m_password.isEmpty()) user["password_hash"] = QString::fromLatin1(Answers::hash(m_password));
    if (!takes("power")) settings.remove("power");
    if (!takes("theme")) settings.remove("theme");
    if (takes("picture"))
        if (const QString data = Answers::picture(m_files["picture"].toString(), 512, 1 << 20, true); !data.isEmpty())
            user["picture"] = data;
    QJsonObject desktop = m_answers["desktop"].toObject(), disk = m_answers["disk"].toObject();
    if (takes("wallpaper"))
        if (const QString data = Answers::picture(m_files["wallpaper"].toString(), 3840, 8 << 20, false); !data.isEmpty())
            desktop["wallpaper"] = data;
    // Who gives a passphrase wants the encryption, unless it is off.
    if (!m_passphrase.isEmpty() && disk["encrypt"].toBool(true)) {
        disk["encrypt"] = true;
        disk["passphrase"] = m_passphrase;
    }
    const auto add = [&out](const char *key, const QJsonObject &value) { if (!value.isEmpty()) out[key] = value; };
    add("system", system); add("user", user); add("desktop", desktop); add("disk", disk); add("settings", settings);
    if (const QJsonArray extras = m_answers["extras"].toArray(); takes("extras") && !extras.isEmpty())
        out["extras"] = extras;
    if (QJsonObject shell = m_answers["dux_shell"].toObject(); takes("dux_shell") && !shell.isEmpty()) {
        // What stays behind elsewhere, or was changed there, does not come along this way.
        QJsonObject shellSettings = shell["settings"].toObject(), session = shell["session"].toObject();
        if (!takes("wallpaper")) session["wallpaperPath"] = QJsonValue::Null;
        if (!takes("wallpaper") || desktop.contains("wallpaper")) session.remove("materialWallpapers");
        if (!takes("theme")) for (const QString &key : session.keys()) if (key == "isLightMode" || key.startsWith("themeMode")) session[key] = QJsonValue::Null;
        if (!takes("language")) {
            for (const char *key : {"locale", "timeLocale"}) session.remove(key);
            for (const char *key : {"clockFormat", "useFahrenheit", "firstDayOfWeek"}) shellSettings[key] = QJsonValue::Null;
        }
        shell["settings"] = shellSettings;
        shell["session"] = session;
        out["dux_shell"] = shell;
    }
    if (takes("printers")) {
        QJsonArray printers;
        for (const auto value : m_answers["printers"].toArray()) {
            QJsonObject printer = value.toObject();
            if (!printer["take"].toBool() || printer["uri"].toString().isEmpty())  // one on a USB port is found by itself
                continue;
            printer.remove("take");
            printer.remove("state");
            printers.append(printer);
        }
        if (!printers.isEmpty())
            out["printers"] = printers;
    }
    // For the certificate of who made the journey: "windows", "duxova", or the ID of another Linux.
    static const QRegularExpression known("^[a-z0-9][a-z0-9._-]{0,39}$");
    if (const QString from = QSysInfo::productType().toLower(); from != "unknown" && known.match(from).hasMatch())
        out["came_from"] = from;
    // The choice made here is also that of the new Duxova, which says once that it started.
    if (counts())
        out["count"] = m_counting;
    // A virtual machine has neither the screens nor the Wi-Fi of this computer.
    if (image) {
        if (m_answers["unattended"].toBool())
            out["unattended"] = true;
        return out;
    }
    if (takes("screens")) {
        QJsonArray screens;
        for (const auto value : m_answers["screens"].toArray()) {
            QJsonObject screen = value.toObject();
            screen.remove("name");
            screens.append(screen);
        }
        if (!screens.isEmpty())
            out["screens"] = screens;
    }
    if (takes("wifi")) {
        QJsonArray networks;
        for (const auto value : m_answers["wifi"].toArray()) {
            QJsonObject network = value.toObject();
            const bool open = network["security"] == "open";
            if (!network["take"].toBool() || network["name"].toString().isEmpty() || (!open && network["password"].toString().size() < 8))
                continue;
            network.remove("take");
            network.remove("used");
            if (open)
                network.remove("password");
            networks.append(network);
        }
        if (!networks.isEmpty())
            out["wifi"] = networks;
    }
    return out;
}

// ---------------------------------------------------------------- drives and images

void Liftoff::findDrives()
{
    if (m_state != "home" || findChild<QProcess *>("drives"))
        return;
    auto *process = new QProcess(this);
    process->setObjectName("drives");
    connect(process, &QProcess::errorOccurred, process, &QObject::deleteLater);
    connect(process, &QProcess::finished, this, [this, process] {
        QVariantList found = QJsonDocument::fromJson(process->readAllStandardOutput()).object()["drives"].toArray().toVariantList();
        static const QRegularExpression twice("^(\\S+) (?=\\1\\b)", QRegularExpression::CaseInsensitiveOption);  // many makers put their name in both parts
        static const QRegularExpression usb(" USB Device$");  // Windows puts that behind all of them
        for (QVariant &d : found) {
            QVariantMap drive = d.toMap();
            drive["name"] = drive["name"].toString().remove(twice).remove(usb);
            d = drive;
        }
        process->setObjectName({});
        process->deleteLater();
        if (found == m_drives)
            return;
        m_drives = found;
        bool there = m_drive == "image";
        for (const QVariant &d : found)
            there = there || d.toMap()["device"] == m_drive;
        // With one stick there is nothing to choose.
        if (!there)
            m_drive = found.size() == 1 ? found[0].toMap()["device"].toString() : QString();
        emit drivesChanged();
    });
    process->start(engine(), engineArguments({"drives"}, false), QIODevice::ReadOnly);
}

void Liftoff::choose(const QString &drive)
{
    m_drive = drive;
    emit drivesChanged();
}

static QVariantMap imageInfo(const QString &path)
{
    if (!Answers::place(path))
        return {};
    static const QRegularExpression version("(\\d+)-(\\d{4})(\\d{2})(\\d{2})");
    const auto match = version.match(QFileInfo(path).fileName());
    // Somebody's choices are in it already: a plain copy of it is not the same.
    QFile file(path);
    const bool filled = file.open(QIODevice::ReadOnly) && file.seek(Answers::place(path)->offset) && file.read(16).startsWith("DUXOVA-ANSWERS");
    return {{"path", path}, {"filled", filled}, {"file", QFileInfo(path).fileName()}, {"size", double(QFileInfo(path).size())},
            {"version", match.hasMatch() ? match.captured(1) : QString()}, {"date", match.hasMatch() ? match.captured(2) + match.captured(3) + match.captured(4) : QString()}};
}

void Liftoff::findImages()
{
    QStringList folders = QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
    if (const QString other = qEnvironmentVariable("LIFTOFF_IMAGES"); !other.isEmpty())
        folders = {other};
    m_images.clear();
    for (const QString &folder : folders)
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*uxova*.iso"}, QDir::Files, QDir::Time))
            if (const QVariantMap info = imageInfo(file.filePath()); !info.isEmpty())
                m_images.append(info);
    if (m_image.isEmpty() && !m_images.isEmpty())
        m_image = m_images[0].toMap()["path"].toString();
    emit changed();
}

void Liftoff::findReleases()
{
    const QString where = qEnvironmentVariable("LIFTOFF_RELEASES", releasesUrl);
    if (where.isEmpty())
        return;
    QNetworkReply *reply = m_net.get(QNetworkRequest(QUrl(where)));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QJsonObject all = QJsonDocument::fromJson(reply->readAll()).object();
        static const QRegularExpression sum("^[0-9a-f]{64}$"), name("^[A-Za-z0-9._-]+\\.iso$");
        for (const QString &channel : channels) {
            const QJsonObject r = all[channel].toObject();
            const QUrl url(r["url"].toString());
            if ((url.scheme() == "https" || qEnvironmentVariableIsSet("LIFTOFF_RELEASES")) && sum.match(r["sha256"].toString()).hasMatch() && name.match(url.fileName()).hasMatch() && r["size"].toDouble() > 0)
                m_releases[channel] = r.toVariantMap();
        }
        findUpdate(all["liftoff"].toObject());
        if (m_images.isEmpty() && m_releases.contains("stable"))
            m_image = "stable";
        // First this app itself, which is small. Each version once: a mistake in the list must not open it again and again.
        if (!m_update.isEmpty() && !m_metered && QSettings("duxova", "liftoff").value("update").toString() != m_update["version"].toString()) {
            m_ownUpdate = true;
            fetchUpdate();
        } else {
            fetchNewest();
        }
        emit changed();
    });
}

// What is here already is good to go; otherwise the download starts while somebody looks around.
void Liftoff::fetchNewest()
{
    if (m_image == "stable" && m_images.isEmpty() && !m_metered && !m_download)
        fetch("stable");
}

// ---------------------------------------------------------------- a newer version of this app

// The one file that this app is. Nothing when a package installed it: then the system updates it.
QString Liftoff::self()
{
#ifdef Q_OS_WIN
    return QCoreApplication::applicationFilePath();
#else
    return qEnvironmentVariable("APPIMAGE");
#endif
}

void Liftoff::findUpdate(const QJsonObject &newest)
{
    static const QRegularExpression sum("^[0-9a-f]{64}$"), number("^[0-9]+([.][0-9]+){1,3}$");
    const QString version = newest["version"].toString();
    const QJsonObject file = newest[(QSysInfo::kernelType() == "winnt" ? "windows-" : QSysInfo::kernelType() + "-") + QSysInfo::buildCpuArchitecture()].toObject();
    if (self().isEmpty() || !number.match(version).hasMatch() || QVersionNumber::fromString(version) <= QVersionNumber::fromString(LIFTOFF_VERSION)
        || (QUrl(file["url"].toString()).scheme() != "https" && !qEnvironmentVariableIsSet("LIFTOFF_RELEASES")) || !sum.match(file["sha256"].toString()).hasMatch() || file["size"].toDouble() <= 0)
        return;
    m_updateFile = file.toVariantMap();
    m_update = {{"version", version}, {"state", ""}, {"part", 0.0}};
}

void Liftoff::fetchUpdate()
{
    if (m_updating || m_update.isEmpty() || m_update["state"] == "ready")
        return;
    const auto say = [this](const QString &state, double part) {
        m_update["state"] = state;
        m_update["part"] = part;
        emit changed();
    };
    say("busy", 0);
    m_updating = new Download(QUrl(m_updateFile["url"].toString()), self() + ".new", m_updateFile["size"].toDouble(), m_updateFile["sha256"].toString().toLatin1(), this);
    connect(m_updating, &Download::progress, this, [say](double part) { say("busy", part); });
    connect(m_updating, &Download::done, this, [this, say](const QString &problem) {
        m_updating->disconnect(this);
        std::exchange(m_updating, nullptr)->deleteLater();
        const bool own = std::exchange(m_ownUpdate, false);
        say(problem.isEmpty() ? "ready" : own ? "" : "failed", 1);  // who did not ask for it has no use for an error
        if (!own)
            return;
        if (problem.isEmpty() && !m_touched && m_state == "home")
            reopen();
        if (!m_closing)
            fetchNewest();
    });
}

bool Liftoff::updated() { return QCoreApplication::arguments().contains("--updated"); }

// Opening it again would take away what somebody chose, so then the new version waits until this one closes.
bool Liftoff::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::KeyPress || event->type() == QEvent::TouchBegin)
        m_touched = true;
    return QObject::eventFilter(watched, event);
}

// Not earlier than when this one closes: until then its parts belong together.
bool Liftoff::useUpdate()
{
    if (m_update["state"] != "ready")
        return false;
    const QVariant version = m_update["version"];
    m_update.clear();
    const QString fresh = self() + ".new";
    std::error_code error;
#ifdef Q_OS_WIN
    std::filesystem::rename(self().toStdU16String(), (self() + ".old").toStdU16String(), error);
#else
    QFile::setPermissions(fresh, QFile::permissions(self()));
#endif
    if (!error) {
        std::filesystem::rename(fresh.toStdU16String(), self().toStdU16String(), error);  // in one step
#ifdef Q_OS_WIN
        std::error_code back;
        if (error)
            std::filesystem::rename((self() + ".old").toStdU16String(), self().toStdU16String(), back);
#endif
    }
    if (error)
        QFile::remove(fresh);
    else
        QSettings("duxova", "liftoff").setValue("update", version);
    return !error;
}

void Liftoff::reopen()
{
    if (m_state != "home")
        return;
    if (!useUpdate()) {
        emit changed();
        return;
    }
    m_closing = true;
    QProcess::startDetached(self(), {"--updated"});
    QCoreApplication::quit();
}

void Liftoff::chooseImage(const QString &image)
{
    m_image = image;
    emit changed();
}

void Liftoff::addImage(const QUrl &file)
{
    const QVariantMap info = imageInfo(file.toLocalFile());
    m_problem = info.isEmpty() ? "image" : QString();
    emit stateChanged();
    if (info.isEmpty())
        return;
    if (!m_images.contains(info))
        m_images.prepend(info);
    chooseImage(info["path"].toString());
}

// ---------------------------------------------------------------- the work

void Liftoff::go(const QString &state, double part)
{
    m_state = state;
    m_part = part;
    emit stateChanged();
}

void Liftoff::fail(const QString &code)
{
    m_tail.reset();
    if (m_cancelled || code == "cancelled") {
        home();
        return;
    }
    count("failed");
    m_problem = code;
    go("failed");
}

void Liftoff::home()
{
    m_problem.clear();
    go("home");
    findDrives();
}

// As "safely remove" of the desktop: the USB device goes, and not only its medium. Without its medium a drive that stays in is
// not there for the firmware either, and this one may still have to start the computer.
static bool release(const QString &device)
{
#ifdef Q_OS_WIN
    return Windows::release(device);
#else
    return QProcess::execute("sh", {"-c", "for part in \"$1\" \"$1\"[0-9]* \"$1\"p[0-9]*; do [ -e \"$part\" ] && udisksctl unmount --no-user-interaction -b \"$part\"; done > /dev/null 2>&1\n"
                                          "exec udisksctl power-off --no-user-interaction -b \"$1\" > /dev/null 2>&1", "sh", device}) == 0;
#endif
}

void Liftoff::showFile(const QString &path) const
{
    if (path.isEmpty())
        return;
#ifdef Q_OS_WIN
    const std::wstring file = (QDir(qEnvironmentVariable("SystemRoot")).filePath("explorer.exe")).toStdWString(), what = ("/select,\"" + QDir::toNativeSeparators(path) + '"').toStdWString();
    ShellExecuteW(nullptr, L"open", file.c_str(), what.c_str(), nullptr, SW_SHOWNORMAL);
#else
    // With the file selected, where the file manager can do that; otherwise its folder.
    const QUrl folder = QUrl::fromLocalFile(QFileInfo(path).path());
    QString file = QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded());
    file.replace('\'', "%27");
    auto *ask = new QProcess(QCoreApplication::instance());
    const auto ended = [ask, folder](bool good) {
        ask->disconnect();
        ask->deleteLater();
        if (!good)
            QDesktopServices::openUrl(folder);
    };
    connect(ask, &QProcess::finished, ask, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit && code == 0); });
    connect(ask, &QProcess::errorOccurred, ask, [ended](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) ended(false); });
    ask->start("gdbus", {"call", "--session", "--timeout", "5", "--dest", "org.freedesktop.FileManager1", "--object-path", "/org/freedesktop/FileManager1",
                         "--method", "org.freedesktop.FileManager1.ShowItems", "['" + file + "']", ""});
#endif
}

void Liftoff::finish()
{
    const bool stick = m_state == "done" && m_result.isEmpty() && !m_made.isEmpty() && m_made != "image";
    home();
    if (!stick)
        return;
    QThreadPool::globalInstance()->start([this, device = m_made] {
        const bool gone = release(device);
        QMetaObject::invokeMethod(this, [this, gone] {
            m_released = gone;
            emit stateChanged();
            findDrives();
        });
    });
}

void Liftoff::start(const QUrl &target)
{
    if ((m_state != "home" && m_state != "failed") || m_drive.isEmpty() || m_image.isEmpty())
        return;
    m_target = target.toLocalFile();
    if (m_drive == "image" && m_target.isEmpty())
        return;
    m_cancelled = false;
    m_problem.clear();
    opened();
    go("preparing");
    // The passwords of the chosen networks: now, and not at the start, so nobody is asked for what stays here.
    QStringList names;
    if (!m_plain && m_drive != "image" && !m_off.contains("wifi") && !qEnvironmentVariableIsSet("LIFTOFF_COMPUTER"))
        for (const auto n : m_answers["wifi"].toArray())
            if (const QJsonValue v = n; v["take"].toBool() && v["security"] != "open" && v["password"].toString().isEmpty())
                names.append(v["name"].toString());
    QThreadPool::globalInstance()->start([this, names] {
        QHash<QString, QString> passwords;
        for (const QString &name : names)
            passwords[name] = Computer::wifiPassword(name);
        QMetaObject::invokeMethod(this, [this, passwords] {
            if (m_cancelled)
                return fail("cancelled");
            QJsonArray networks = m_answers["wifi"].toArray();
            for (int i = 0; i < networks.size(); i++) {
                QJsonObject n = networks[i].toObject();
                if (const QString password = passwords.value(n["name"].toString()); !password.isEmpty())
                    n["password"] = password;
                networks[i] = n;
            }
            m_answers["wifi"] = networks;
            emit changed();
            // Who was quicker than the search for printers does not lose them.
            m_prepared = m_searching && !m_plain && !m_off.contains("printers");
            if (!m_prepared)
                prepared();
        });
    });
}

void Liftoff::prepared()
{
    if (channels.contains(m_image)) {
        m_waiting = true;
        go("downloading", qMax(0.0, m_fetched));
        fetch(m_image);  // unless it is on its way already
    } else {
        withImage(m_image);
    }
}

void Liftoff::fetch(const QString &channel)
{
    const QVariantMap release = m_releases[channel].toMap();
    if (m_download || release.isEmpty())
        return;
    const QString folder = qEnvironmentVariable("LIFTOFF_IMAGES", QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    const QUrl url(release["url"].toString());
    const QString path = folder + "/" + url.fileName();
    QDir().mkpath(folder);
    if (QStorageInfo(folder).bytesAvailable() < release["size"].toDouble())
        return fetchFailed("space");
    m_problem.clear();
    m_image = channel;
    m_fetched = m_fetchSpeed = m_fetchBefore = 0;
    m_fetchMinutes = -1;
    m_fetchMeasured.start();
    emit changed();
    emit stateChanged();
    m_download = new Download(url, path, release["size"].toDouble(), release["sha256"].toString().toLatin1(), this);
    // Both come from the thread of the download, so they wait for the window; what was stopped says nothing any more.
    connect(m_download, &Download::progress, this, [this, size = release["size"].toDouble()](double part) {
        m_fetched = part;
        // The first number soon, and then calmly: one that keeps changing nobody reads.
        if (const qint64 passed = m_fetchMeasured.elapsed(); passed >= (m_fetchSpeed > 0 ? 3000 : 1500)) {
            const double now = (part - m_fetchBefore) * size * 1000 / passed;
            m_fetchSpeed = m_fetchSpeed > 0 ? 0.6 * m_fetchSpeed + 0.4 * now : now;
            m_fetchMinutes = m_fetchSpeed > 0 ? calmMinutes(m_fetchMinutes, (1 - part) * size / m_fetchSpeed) : -1;
            m_fetchBefore = part;
            m_fetchMeasured.start();
        }
        emit changed();
        if (m_state == "downloading")
            go("downloading", part);
    });
    connect(m_download, &Download::done, this, [this, path](const QString &problem) {
        dropDownload();
        if (!problem.isEmpty()) {
            emit changed();
            return fetchFailed(problem);
        }
        m_images.prepend(imageInfo(path));
        m_image = path;
        emit changed();
        if (std::exchange(m_waiting, false))
            withImage(path);
    });
}

// Somebody who waits for it gets the whole story, and otherwise it is a line in the bar.
void Liftoff::fetchFailed(const QString &code)
{
    if (std::exchange(m_waiting, false))
        return fail(code);
    m_problem = code;
    emit stateChanged();
}

void Liftoff::dropDownload()
{
    if (m_download) {
        m_download->disconnect(this);
        std::exchange(m_download, nullptr)->deleteLater();
    }
    m_fetched = -1;
}

void Liftoff::stopFetch()
{
    delete std::exchange(m_download, nullptr);  // at once: its half file is gone when this returns
    m_fetched = -1;
    emit changed();
    if (std::exchange(m_waiting, false))
        fail("cancelled");
}

void Liftoff::withImage(const QString &image)
{
    if (!Answers::place(image))
        return fail("image");
    if (m_drive == "image")
        writeImage(image);
    else
        writeDrive(image);
}

void Liftoff::writeDrive(const QString &image)
{
    const auto place = Answers::place(image);
    // Without answers the place is written too, but empty: an ISO that somebody filled before stays a plain one.
    const QJsonObject open = m_plain ? QJsonObject() : build(false);
    m_code = m_plain ? QString() : Answers::newCode(open["disk"]["passphrase"].isString());
    const QJsonObject answers = m_plain ? QJsonObject() : Answers::seal(open, m_code);
    if (!m_plain && answers.isEmpty())
        return fail("save");
    const QByteArray data = Answers::pack(answers, place->size);
    m_tail = std::make_unique<QTemporaryFile>();  // only this user can read it
    if (data.isEmpty() || !m_tail->open() || m_tail->write(data) != data.size() || !m_tail->flush())
        return fail("save");
    m_driveName.clear();
    m_made = m_drive;
    m_released = false;
    m_starting.clear();
    for (const QVariant &d : std::as_const(m_drives))
        if (d.toMap()["device"] == m_drive)
            m_driveName = d.toMap()["name"].toString();
    m_speed = 0;
    m_minutes = -1;
    m_writer = new QProcess(this);
    auto last = std::make_shared<QString>("write");
    connect(m_writer, &QProcess::readyReadStandardOutput, this, [this, last] {
        while (m_writer && m_writer->canReadLine()) {
            const QJsonObject line = QJsonDocument::fromJson(m_writer->readLine()).object();
            if (line.contains("error")) {
                *last = line["code"].toString("write");
                qWarning("%s", qPrintable(line["error"].toString()));
            } else if (line.contains("step")) {
                if (line["step"].toString() != m_state) {
                    m_speed = 0;
                    m_minutes = -1;
                    m_measured.start();
                } else if (line.contains("speed") && m_measured.hasExpired(3000)) {  // the first seconds say little, and a number that keeps changing nobody reads
                    m_measured.start();
                    m_speed = line["speed"].toDouble();
                    m_minutes = calmMinutes(m_minutes, line["left"].toDouble());
                }
                go(line["step"].toString(), line["part"].toDouble(-1));
            }
        }
    });
    const auto ended = [this, last](bool good) {
        if (!m_writer)
            return;
        m_writer->deleteLater();
        m_writer = nullptr;
        m_tail.reset();
        m_result.clear();
        if (good) {
            count("made");
            go("done", 1);
        }
        else
            fail(*last);
    };
    connect(m_writer, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit && code == 0); });
    connect(m_writer, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) ended(false); });
    m_writer->start(engine(), engineArguments({"write", image, m_drive, "--tail", m_tail->fileName(), QString::number(place->offset)}, true));
}

void Liftoff::writeImage(const QString &image)
{
    if (QFileInfo(image).canonicalFilePath() == QFileInfo(m_target).canonicalFilePath())
        return fail("same");
    if (QStorageInfo(QFileInfo(m_target).path()).bytesAvailable() < QFileInfo(image).size())
        return fail("space");
    m_speed = m_written = 0;
    m_minutes = -1;
    m_measured.start();
    go("writing", 0);
    QThreadPool::globalInstance()->start([this, image, target = m_target, answers = m_plain ? QJsonObject() : build(true)] {
        QString code;
        QFile from(image), to(target + ".part");
        to.remove();
        if (!from.open(QIODevice::ReadOnly) || !to.open(QIODevice::WriteOnly)) {
            code = "save";
        } else {
            to.setPermissions(QFile::ReadOwner | QFile::WriteOwner);  // it holds the answers
            const qint64 all = from.size();
            for (qint64 done = 0; done < all && code.isEmpty();) {
                const QByteArray data = from.read(8 << 20);
                if (m_cancelled)
                    code = "cancelled";
                else if (data.isEmpty() || to.write(data) != data.size())
                    code = "save";
                done += data.size();
                QMetaObject::invokeMethod(this, [this, done, all] {
                    if (m_state != "writing")
                        return;
                    // A fast drive is ready in seconds, so the first number comes soon.
                    if (const qint64 passed = m_measured.elapsed(); passed >= (m_speed > 0 ? 1500 : 600)) {
                        const double now = (done - std::exchange(m_written, done)) * 1000.0 / passed;
                        m_speed = m_speed > 0 ? 0.5 * m_speed + 0.5 * now : now;
                        m_minutes = m_speed > 0 ? calmMinutes(m_minutes, (all - done) / m_speed) : -1;
                        m_measured.start();
                    }
                    go("writing", double(done) / all);
                });
            }
            to.close();
            if (code.isEmpty() && !Answers::put(to.fileName(), answers).isEmpty())
                code = "save";
            if (code.isEmpty()) {
                QFile::remove(target);
                if (!to.rename(target))
                    code = "save";
            }
            if (!code.isEmpty())
                to.remove();
        }
        QMetaObject::invokeMethod(this, [this, code, target] {
            if (!code.isEmpty())
                return fail(code);
            m_result = QDir::toNativeSeparators(target);
            m_resultSize = QFileInfo(target).size();
            count("made");
            go("done", 1);
        });
    });
}

void Liftoff::skipCheck()
{
    if (m_writer && m_state == "verifying")
        m_writer->write("\n");
}

void Liftoff::cancel()
{
    m_cancelled = true;
    if (std::exchange(m_prepared, false))
        return fail("cancelled");
    if (m_waiting)
        stopFetch();
    if (m_writer)
        m_writer->closeWriteChannel();
}

// The firmware gets a note to start from the drive the next time, and only then.
void Liftoff::startFromDrive()
{
    if (m_starting == "busy" || m_made.isEmpty())
        return;
    m_starting = "busy";
    emit changed();
    auto *process = new QProcess(this);
    const auto ended = [this, process](int code) {
        if (m_starting != "busy")
            return;
        process->deleteLater();
        const bool refused = code == 126 || code == 127;  // no password given: then nothing happens
        m_starting = code == 0 || refused ? "" : "failed";
        if (code == 0)
#ifdef Q_OS_WIN
            QProcess::startDetached("shutdown", {"/r", "/t", "0"});
#else
            QProcess::startDetached("systemctl", {"reboot"});
#endif
        else
            qWarning("%s", process->readAllStandardError().trimmed().constData());
        emit changed();
    };
    connect(process, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit ? code : 1); });
    connect(process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) ended(1); });
#ifdef Q_OS_WIN
    process->start(self(), {"--elevated", "--start-from-drive", m_made});
#else
    // The system cannot look inside a running AppImage as administrator, so that starts itself again.
    process->start("pkexec", self().isEmpty() ? QStringList{starter(), m_made} : QStringList{self(), "--start-from-drive", m_made});
#endif
    process->write(m_code.toLatin1() + "\n");  // not as an argument: everybody can see those
    process->closeWriteChannel();
}

void Liftoff::restart()
{
#ifdef Q_OS_LINUX
    // Into the settings of the computer itself, where somebody chooses the stick.
    QProcess::startDetached("systemctl", {"reboot", "--firmware-setup"});
#elif defined(Q_OS_WIN)
    ShellExecuteW(nullptr, L"runas", L"shutdown.exe", L"/r /fw /t 0", nullptr, SW_HIDE);  // only an administrator may ask for it
#endif
}
