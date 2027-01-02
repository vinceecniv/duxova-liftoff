#include "answers.h"
#include "computer.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimeZone>
#include <QUrl>
#include <QUrlQuery>
#include <future>
#include <pwd.h>
#include <unistd.h>

static QByteArray slurp(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(4 << 20) : QByteArray();
}

static QByteArray ask(const QString &program, const QStringList &arguments, int wait = 3000)
{
    const QString path = QStandardPaths::findExecutable(program);
    if (path.isEmpty())
        return {};
    QProcess process;
    process.setProcessEnvironment([] { auto e = QProcessEnvironment::systemEnvironment(); e.insert("LC_ALL", "C.UTF-8"); return e; }());
    process.start(path, arguments, QIODevice::ReadOnly);
    if (!process.waitForFinished(wait)) {
        process.kill();
        process.waitForFinished(500);
        return {};
    }
    return process.exitCode() ? QByteArray() : process.readAllStandardOutput().trimmed();
}

static QJsonValue json(const QByteArray &data)
{
    const auto document = QJsonDocument::fromJson(data);
    return document.isArray() ? QJsonValue(document.array()) : QJsonValue(document.object());
}

// A value of GNOME, without the quotes. Only asked where GNOME (or a desktop with its settings) runs.
static QString gnome(const QString &schema, const QString &key)
{
    QString value = QString::fromUtf8(ask("gsettings", {"get", schema, key}));
    static const QRegularExpression kind("^(uint32|int32|int64) ");
    value.remove(kind);
    return value.startsWith('\'') && value.endsWith('\'') ? value.mid(1, value.size() - 2) : value;
}

static QString config(const QString &name) { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/" + name; }

// A value from a file of KDE: [group] and key=value.
static QString kde(const QString &file, const QString &group, const QString &key)
{
    bool inside = false;
    for (const QByteArray &raw : slurp(config(file)).split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith('['))
            inside = line == group;
        else if (inside && line.section('=', 0, 0) == key)
            return line.section('=', 1);
    }
    return {};
}

static QJsonObject keyboard(const QString &desktop)
{
    QString layout, variant;
    if (desktop.contains("GNOME") || desktop.contains("Unity")) {
        static const QRegularExpression source("\\('xkb', '([a-z]+)(?:\\+([^']+))?'\\)");
        const auto match = source.match(gnome("org.gnome.desktop.input-sources", "sources"));
        layout = match.captured(1);
        variant = match.captured(2);
    } else if (desktop.contains("KDE")) {
        layout = kde("kxkbrc", "[Layout]", "LayoutList").section(',', 0, 0);
        variant = kde("kxkbrc", "[Layout]", "VariantList").section(',', 0, 0);
    }
    if (layout.isEmpty()) {
        const QString all = QString::fromUtf8(ask("localectl", {"status"}));
        static const QRegularExpression l("X11 Layout: ([a-z]+)"), v("X11 Variant: ([A-Za-z0-9_-]+)");
        layout = l.match(all).captured(1);
        variant = v.match(all).captured(1);
    }
    return layout.isEmpty() ? QJsonObject() : QJsonObject{{"layout", layout}, {"variant", variant}};
}

// The screens as the compositor arranged them, with the identity from their EDID.
static QJsonArray screens()
{
    struct Seen { double scale; QPoint position; QSize size; int rotation; bool main; };
    QMap<QString, Seen> seen;
    const auto turned = [](const QString &name) { const int n = name.section('-', -1).remove("Flipped").toInt(); return n == 90 || n == 180 || n == 270 ? n : 0; };
    const QJsonObject niri = json(ask("niri", {"msg", "-j", "outputs"})).toObject();
    for (auto it = niri.begin(); it != niri.end(); ++it) {
        const QJsonObject o = it->toObject(), logical = o["logical"].toObject();
        if (logical.isEmpty())
            continue;
        const double scale = logical["scale"].toDouble(1);
        seen[it.key()] = {scale, {qRound(logical["x"].toDouble() * scale), qRound(logical["y"].toDouble() * scale)},
                          {qRound(logical["width"].toDouble() * scale), qRound(logical["height"].toDouble() * scale)}, turned(logical["transform"].toString()), false};
    }
    if (seen.isEmpty()) {
        for (const auto value : json(ask("hyprctl", {"monitors", "-j"})).toArray()) {
            const QJsonObject o = value.toObject();
            const int transform = o["transform"].toInt() % 4;
            QSize size(o["width"].toInt(), o["height"].toInt());
            const double scale = o["scale"].toDouble(1);
            seen[o["name"].toString()] = {scale, {qRound(o["x"].toDouble() * scale), qRound(o["y"].toDouble() * scale)}, transform % 2 ? size.transposed() : size, transform * 90, false};
        }
    }
    if (seen.isEmpty()) {
        // Any other desktop, as Qt sees it: the positions are those of the desktop, the size is that of the screen.
        for (const QScreen *s : QGuiApplication::screens()) {
            const double scale = s->devicePixelRatio();
            const QRect r = s->geometry();
            seen[s->name()] = {scale, {qRound(r.x() * scale), qRound(r.y() * scale)}, {qRound(r.width() * scale), qRound(r.height() * scale)}, 0, s == QGuiApplication::primaryScreen()};
        }
    }
    QJsonArray out;
    for (const QFileInfo &card : QDir("/sys/class/drm").entryInfoList({"card*-*"})) {
        const QString connector = card.fileName().section('-', 1);
        if (!seen.contains(connector))
            continue;
        QJsonObject screen = Computer::edid(slurp(card.filePath() + "/edid"));
        if (screen.isEmpty())
            continue;
        const Seen &s = seen[connector];
        screen["scale"] = s.scale;
        screen["position"] = QJsonArray{s.position.x(), s.position.y()};
        screen["size"] = QJsonArray{s.size.width(), s.size.height()};
        screen["rotation"] = s.rotation;
        if (s.main)
            screen["main"] = true;
        out.append(screen);
    }
    return out;
}

static QJsonArray networks()
{
    QJsonArray out;
    for (const QByteArray &line : ask("nmcli", {"-t", "-e", "no", "-f", "TYPE,UUID", "connection", "show"}).split('\n')) {
        if (!line.startsWith("802-11-wireless:"))
            continue;
        const QString id = QString::fromUtf8(line.mid(16));
        const QStringList values = QString::fromUtf8(ask("nmcli", {"-e", "no", "-g", "802-11-wireless.ssid,802-11-wireless.hidden,802-11-wireless-security.key-mgmt,connection.timestamp,802-11-wireless.mode", "connection", "show", id})).split('\n');
        if (values.size() < 4 || values[0].isEmpty() || values.value(4) == "ap")
            continue;
        const QString key = values[2];
        // A company or a school, with an account of its own: no password that we can pass on.
        if (!key.isEmpty() && key != "wpa-psk" && key != "sae")
            continue;
        out.append(QJsonObject{{"name", values[0]}, {"hidden", values[1] == "yes"}, {"security", key.isEmpty() ? "open" : key == "sae" ? "wpa3" : "wpa"}, {"used", values[3].toDouble()}});
    }
    return out;
}

QString Computer::wifiPassword(const QString &name)
{
    for (const QByteArray &line : ask("nmcli", {"-t", "-e", "no", "-f", "TYPE,UUID", "connection", "show"}).split('\n')) {
        const QString id = QString::fromUtf8(line.mid(16));
        if (line.startsWith("802-11-wireless:") && QString::fromUtf8(ask("nmcli", {"-e", "no", "-g", "802-11-wireless.ssid", "connection", "show", id})) == name)
            return QString::fromUtf8(ask("nmcli", {"-s", "-e", "no", "-g", "802-11-wireless-security.psk", "connection", "show", id}, 60000));
    }
    return {};
}

// What this computer is used for, as far as Duxova has an extra for it. Nothing of it leaves the computer, except in the answers.
static QJsonArray extras(const QString &language, const QString &desktop)
{
    QJsonArray out;
    const auto any = [](const QStringList &paths) { return std::any_of(paths.begin(), paths.end(), [](const QString &p) { return QFileInfo::exists(p.startsWith('/') ? p : QDir::homePath() + "/" + p); }); };
    if (any({".local/share/Steam", ".steam/steam", ".var/app/com.valvesoftware.Steam", "snap/steam", ".local/share/lutris", ".var/app/net.lutris.Lutris", ".config/heroic", ".var/app/com.heroicgameslauncher.hgl"}))
        out.append("gaming");
    // The methods to type with, by name: those of IBus in GNOME and elsewhere, and those of Fcitx.
    QString methods = QString::fromUtf8(slurp(config("fcitx5/profile")));
    if (desktop.contains("GNOME") || desktop.contains("Unity"))
        methods += gnome("org.gnome.desktop.input-sources", "sources");
    else if (!QStandardPaths::findExecutable("ibus").isEmpty())
        methods += gnome("org.freedesktop.ibus.general", "preload-engines");
    static const std::pair<const char *, QRegularExpression> typing[] = {
        {"zh", QRegularExpression("pinyin|chewing|rime|wubi|shuangpin|cangjie|bopomofo|table:")}, {"ja", QRegularExpression("mozc|anthy|kkc|skk")}, {"ko", QRegularExpression("hangul")}};
    for (const auto &[code, names] : typing)
        if (language.startsWith(QLatin1String(code) + "_") || names.match(methods).hasMatch())
            out.append(QString("input-") + code);
    if (any({"/etc/systemd/system/multi-user.target.wants/tailscaled.service"}))
        out.append("tailscale");
    if (any({".var/app/org.gnome.World.PikaBackup", ".config/pika-backup"}))
        out.append("backup");
    return out;
}

// A printer on USB that needs no driver has an interface for it (class 7, subclass 1, protocol 4: IPP over USB).
static QString onUsb(const QString &uri)
{
    const QString serial = QUrlQuery(QUrl(uri)).queryItemValue("serial", QUrl::FullyDecoded);
    const auto read = [](const QString &path) { return QString::fromUtf8(slurp(path)).trimmed(); };
    const QDir devices("/sys/bus/usb/devices");
    QString state = "unplugged";
    for (const QString &name : devices.entryList({"*:*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString one = devices.filePath(name);
        if (read(one + "/bInterfaceClass") != "07" || (!serial.isEmpty() && read(devices.filePath(name.section(':', 0, 0)) + "/serial").compare(serial, Qt::CaseInsensitive) != 0))
            continue;
        if (read(one + "/bInterfaceSubClass") == "01" && read(one + "/bInterfaceProtocol") == "04")
            return "ready";
        state = "driver";
    }
    return state;
}

QJsonArray Computer::printersHere()
{
    if (QStandardPaths::findExecutable("lpstat").isEmpty())
        return {};
    // A second or two, and more than five when one of them has just been turned off.
    auto safe = std::async(std::launch::async, [] { return ask("avahi-browse", {"-rpt", "_ipps._tcp"}, 8000); });
    auto plain = std::async(std::launch::async, [] { return ask("avahi-browse", {"-rpt", "_ipp._tcp"}, 8000); });
    const QString main = QString::fromUtf8(ask("lpstat", {"-d"})).section(": ", 1).trimmed();
    QList<Computer::Queue> queues;
    static const QRegularExpression device("^device for (.+?): (.+)$", QRegularExpression::MultilineOption), option("([\\w-]+)=(?:'((?:[^'\\\\]|\\\\.)*)'|(\\S*))");
    for (auto all = device.globalMatch(QString::fromUtf8(ask("lpstat", {"-v"}))); all.hasNext() && queues.size() < 12;) {
        const auto one = all.next();
        Computer::Queue q{one.captured(1), {}, one.captured(2).trimmed(), false, one.captured(1) == main};
        for (auto options = option.globalMatch(QString::fromUtf8(ask("lpoptions", {"-p", q.name}))); options.hasNext();) {
            const auto o = options.next();
            const QString value = o.captured(2).isEmpty() ? o.captured(3) : o.captured(2).remove('\\');
            if (o.captured(1) == "printer-info") q.info = value;
            if (o.captured(1) == "auth-info-required") q.account = value != "none" && !value.isEmpty();
        }
        queues.append(q);
    }
    QByteArray near = safe.get() + "\n" + plain.get();
    // Without the program of Avahi, CUPS itself knows the ones that need no driver.
    if (near.trimmed().isEmpty()) {
        static const QRegularExpression found("^\\S+ network \\S+ (dnssd://\\S+)", QRegularExpression::MultilineOption);
        static const QRegularExpression parts("^dnssd://(.+)\\.(_ipps?\\._tcp)\\.");
        for (auto all = found.globalMatch(QString::fromUtf8(ask("lpstat", {"-l", "-e"}, 5000))); all.hasNext();) {
            const auto one = parts.match(all.next().captured(1));
            near += "=;net;IPv4;" + QUrl::fromPercentEncoding(one.captured(1).toUtf8()).toUtf8().replace('\\', "\\\\").replace(';', "\\059") + ";" + one.captured(2).toUtf8() + ";local;;;631;\"pdl=image/urf\"\n";
        }
    }
    return Computer::printers(queues, Computer::services(near), Computer::askPrinter, onUsb);
}

// Without paths to files that only this computer has. What belongs to Duxova is there too.
static QJsonValue withoutFiles(const QJsonValue &value)
{
    static const QRegularExpression path("^(~/|file:|/[\\w.-]+/)"), ours("^/usr/share/(duxova|backgrounds/duxova)/");
    if (value.isString())
        return path.match(value.toString()).hasMatch() && !ours.match(value.toString()).hasMatch() ? QJsonValue(QJsonValue::Undefined) : value;
    if (value.isArray()) {
        QJsonArray out;
        for (const auto item : value.toArray())
            if (const QJsonValue kept = withoutFiles(item); !kept.isUndefined())
                out.append(kept);
        return out;
    }
    if (value.isObject()) {
        QJsonObject out;
        const QJsonObject all = value.toObject();
        for (auto it = all.begin(); it != all.end(); ++it)
            if (const QJsonValue kept = withoutFiles(it.value()); !kept.isUndefined())
                out[it.key()] = kept;
        return out;
    }
    return value;
}

// What somebody made of Dux Shell, for another computer with it. Dux Shell has such a list for its own profiles; ours leaves out
// less, because a mouse, a place and a night light are about a person. The screens and the energy settings have answers of their own.
static QJsonObject duxShell(const QJsonObject &settings, const QJsonObject &session)
{
    static const QStringList here = QString(
        "screenshotDir batteryScaleToChargeLimit batteryScaleAlertThresholds greeterWidgetInstances displayNameMode "
        "greeterRememberLastSession greeterRememberLastUser greeterEnableFprint greeterEnableU2f dmsWindowsFloatingSeeded "
        "niriFocusFollowsMouseOutputsOnly niriTabletMapToFocusedWindow niriTabletMapToOutput niriTabletLeftHanded "
        "touchscreenMapToOutput keyboardLayouts keyboardVariants keyboardModel keyboardKeymapFile keyboardTrackLayout "
        "greeterAutoLogin greeterFollowLockScreen greeterPamExternallyManaged acMonitorTimeout acLockTimeout acSuspendTimeout "
        "acSuspendBehavior acProfileName acPostLockMonitorTimeout batteryMonitorTimeout batteryLockTimeout "
        "batterySuspendTimeout batterySuspendBehavior batteryProfileName batteryPostLockMonitorTimeout batteryChargeLimit "
        "batteryNotifyChargeLimit batteryCriticalThreshold batteryCriticalAnimation batteryNotifyCritical batteryLowThreshold "
        "batteryNotifyLow batteryChargeLimitNotificationType batteryLowNotificationType batteryCriticalNotificationType "
        "batteryAutoPowerSaver lowerDisplayRefreshRateOnBattery loginctlLockIntegration lockAtStartup enableFprint "
        "maxFprintTries enableU2f u2fMode lockPamPath lockScreenSecurityKeyShortcut lockScreenSecurityKeyShortcutEnabled "
        "lockPamInlineFprint lockPamInlineU2f lockPamExternallyManaged lockU2fPamPath displayProfiles displayProfileAutoSelect "
        "displayShowDisconnected displaySnapToEdge matugenTargetMonitor lockScreenPowerOffMonitorsOnLock networkPreference "
        "firewallInterfaceNames calendarBackend defaultTaskCalendarId launchPrefix muxType muxUseCustomCommand muxCustomCommand "
        "updaterUseCustomCommand updaterCustomCommand updaterTerminalAdditionalParams "
        "updaterIncludeHomebrew updaterAllowAUR lockScreenVideoPath customPowerActionLock customPowerActionLogout "
        "customPowerActionSuspend customPowerActionHibernate customPowerActionReboot customPowerActionPowerOff "
        "customPowerButtons powerMenuBootEntries updaterIgnoredPackages "
        "qmlCacheEnabled "
        "renderControlEnabled screenPreferences showOnLastDisplay frameScreenPreferences ").split(' ', Qt::SkipEmptyParts);
    static const QStringList personal = QString(
        "materialWallpapers materialWallpaperProfiles wallpaperTransition wallpaperTransitionDuration includedTransitions "
        "isLightMode themeModeAutoEnabled themeModeAutoMode themeModeStartHour themeModeStartMinute themeModeEndHour "
        "themeModeEndMinute themeModeShareGammaSettings barPinnedApps hiddenTrayIds trayItemOrder islandFreePositions dockPins "
        "desktopWidgetInstancePositions desktopWidgetGridSettings lockScreenAutoPositions lockScreenWidgetGridSettings "
        "weatherLocation weatherCoordinates latitude longitude nightModeEnabled nightModeTemperature nightModeHighTemperature "
        "nightModeAutoEnabled nightModeAutoMode nightModeStartHour nightModeStartMinute nightModeEndHour nightModeEndMinute "
        "nightModeTransitionMinutes nightModeUseIPLocation nightModeLocationName terminalOverride hiddenApps appOverrides "
        "launcherFolders searchAppActions locale timeLocale configVersion ").split(' ', Qt::SkipEmptyParts);
    if (settings.isEmpty())
        return {};
    QJsonObject all = withoutFiles(settings).toObject(), state;
    // Null: Duxova keeps its own. What is missing is at the default of Dux Shell.
    for (const QString &key : here)
        all[key] = QJsonValue::Null;
    // The first bar is on every screen, or a computer with other screens could have none.
    if (QJsonArray bars = all["barConfigs"].toArray(); !bars.isEmpty()) {
        QJsonObject bar = bars[0].toObject();
        bar["screenPreferences"] = QJsonArray{"all"};
        bars[0] = bar;
        all["barConfigs"] = bars;
    }
    for (const QString &key : personal)
        if (const QJsonValue value = withoutFiles(session[key]); session.contains(key) && !value.isUndefined())
            state[key] = value;
    // A colour or nothing; an image comes along as the wallpaper.
    if (const QString wallpaper = session["wallpaperPath"].toString(); wallpaper.contains('/'))
        state["wallpaperPath"] = QJsonValue::Null;
    else if (!wallpaper.isEmpty())
        state["wallpaperPath"] = wallpaper;
    QJsonObject out{{"settings", all}, {"session", state}}, files;
    const auto known = [](const QString &name) { return json(slurp(config("dms/" + name))).toObject(); };
    if (const QJsonObject plugins = withoutFiles(known("plugin_settings.json")).toObject(); !plugins.isEmpty())
        out["plugin_settings"] = plugins;
    if (const QJsonObject lock = known("plugins.lock.json"); !lock["plugins"].toObject().isEmpty())
        out["plugins"] = lock;
    // Dux Shell makes the other files of Niri again from its settings. The main one starts programs, so only between two Duxovas.
    QStringList names{"niri/dms/binds.kdl", "niri/dms/windowrules.kdl"};
    if (QSysInfo::productType() == "duxova")
        names.append("niri/config.kdl");
    for (const QString &name : names)
        if (const QByteArray text = slurp(config(name)); !text.isEmpty() && text.size() < 400000)
            files[name] = QString::fromUtf8(text);
    const QString theme = settings["customThemeFile"].toString();
    if (const QByteArray text = theme.isEmpty() ? QByteArray() : slurp(theme); json(text).toObject().size() && text.size() < 400000)
        files["dms/theme.json"] = QString::fromUtf8(text);
    if (!files.isEmpty())
        out["files"] = files;
    return out;
}

static QString local(const QString &path)
{
    const QString file = path.startsWith("file:") ? QUrl(path).toLocalFile() : path;
    return file.startsWith('/') && QFileInfo(file).isFile() ? file : QString();
}

QJsonObject Computer::look()
{
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    const bool gnomeLike = desktop.contains("GNOME") || desktop.contains("Unity") || desktop.contains("Budgie");
    const QLocale locale = QLocale::system();
    const QJsonObject dux = json(slurp(config("dms/settings.json"))).toObject();
    const QJsonObject duxState = json(slurp(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/dms/session.json")).toObject();

    QJsonObject system{{"time_zone", QString::fromLatin1(QTimeZone::systemTimeZoneId())}};
    static const QRegularExpression language("^([a-z]{2,3}_[A-Z]{2})");
    QString lang = language.match(qEnvironmentVariable("LC_ALL", qEnvironmentVariable("LC_MESSAGES", qEnvironmentVariable("LANG")))).captured(1);
    if (lang.isEmpty())
        lang = language.match(locale.name()).captured(1);
    if (!lang.isEmpty())
        system["language"] = lang;
    const QString host = Answers::hostName(QSysInfo::machineHostName());
    if (!host.isEmpty() && host != "localhost" && host != "fedora")
        system["hostname"] = host;
    if (const auto keys = keyboard(desktop); !keys.isEmpty())
        system["keyboard"] = keys;

    QJsonObject user, files;
    if (const passwd *me = getpwuid(getuid())) {
        const QString name = QString::fromLocal8Bit(me->pw_name), full = QString::fromUtf8(me->pw_gecos).section(',', 0, 0).remove(':').trimmed();
        user["name"] = Answers::accountName(name);
        user["full_name"] = full.isEmpty() ? name : full;
        for (const QString &path : {"/var/lib/AccountsService/icons/" + name, QDir::homePath() + "/.face", QDir::homePath() + "/.face.icon"})
            if (QFileInfo(path).isFile()) { files["picture"] = path; break; }
    }

    QString wallpaper, theme, clock;
    if (!dux.isEmpty() || !duxState.isEmpty()) {
        if (duxState["materialWallpapers"].toObject().isEmpty())  // or it is drawn, and comes with the settings
            wallpaper = duxState["wallpaperPath"].toString();
        theme = duxState["themeModeAutoEnabled"].toBool() ? "auto" : duxState["isLightMode"].toBool() ? "light" : "dark";  // dark is what it starts with, and then it says nothing
        clock = dux["clockFormat"].toString();
    } else if (gnomeLike) {
        theme = gnome("org.gnome.desktop.interface", "color-scheme") == "prefer-dark" ? "dark" : "light";
        wallpaper = gnome("org.gnome.desktop.background", theme == "dark" ? "picture-uri-dark" : "picture-uri");
        clock = gnome("org.gnome.desktop.interface", "clock-format");
    } else if (desktop.contains("KDE")) {
        theme = kde("kdeglobals", "[KDE]", "AutomaticLookAndFeel") == "true" ? "auto" : kde("kdeglobals", "[General]", "ColorScheme").contains("Dark") ? "dark" : "light";
        static const QRegularExpression image("\\nImage=([^\\n]+)");
        wallpaper = image.match(QString::fromUtf8(slurp(config("plasma-org.kde.plasma.desktop-appletsrc")))).captured(1);
    }
    wallpaper = local(wallpaper);
    if (!wallpaper.isEmpty())
        files["wallpaper"] = wallpaper;

    QJsonObject settings{{"first_day_of_week", QStringList{"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"}.at(locale.firstDayOfWeek() - 1)},
                         {"temperature", locale.measurementSystem() == QLocale::ImperialUSSystem ? "fahrenheit" : "celsius"}};
    settings["clock"] = clock == "12h" || clock == "24h" ? clock : locale.timeFormat(QLocale::ShortFormat).contains("AP", Qt::CaseInsensitive) ? QString("12h") : QString("24h");
    if (!theme.isEmpty())
        settings["theme"] = theme;
    QJsonObject power;
    if (!dux.isEmpty()) {
        for (const auto &[from, to] : {std::pair{"ac", "plugged_in"}, std::pair{"battery", "battery"}}) {
            QJsonObject part;
            for (const auto &[key, name] : {std::pair{"MonitorTimeout", "screen_off"}, std::pair{"LockTimeout", "lock"}, std::pair{"SuspendTimeout", "sleep"}})
                if (dux.contains(QString(from) + key))
                    part[name] = dux[QString(from) + key].toDouble() / 60;
            if (!part.isEmpty())
                power[to] = part;
        }
    } else if (gnomeLike) {
        bool known = false;
        const double idle = gnome("org.gnome.desktop.session", "idle-delay").toDouble(&known) / 60;
        const bool locks = gnome("org.gnome.desktop.screensaver", "lock-enabled") == "true";
        for (const auto &[from, to] : {std::pair{"ac", "plugged_in"}, std::pair{"battery", "battery"}}) {
            if (!known)
                break;
            const QString plugin = "org.gnome.settings-daemon.plugins.power", key = QString("sleep-inactive-") + from;
            const bool sleeps = gnome(plugin, key + "-type") == "suspend";
            power[to] = QJsonObject{{"screen_off", idle}, {"lock", locks ? idle : 0}, {"sleep", sleeps ? gnome(plugin, key + "-timeout").toDouble() / 60 : 0}};
        }
    }
    if (!power.isEmpty())
        settings["power"] = power;

    const auto dmi = [](const char *name) { return QString::fromUtf8(slurp(QString("/sys/class/dmi/id/") + name)).trimmed(); };
    // A computer that somebody built has the name of its main board.
    QString vendor = dmi("sys_vendor"), product = dmi("product_name");
    static const QRegularExpression nothing("to be filled|system manufacturer|default string|system product", QRegularExpression::CaseInsensitiveOption);
    if (vendor.isEmpty() || nothing.match(vendor).hasMatch())
        vendor = dmi("board_vendor");
    if (product.isEmpty() || nothing.match(product).hasMatch())
        product = dmi("board_name");
    const QByteArray secure = slurp("/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c");
    bool nvidia = false, battery = false;
    for (const QFileInfo &device : QDir("/sys/bus/pci/devices").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
        nvidia = nvidia || (slurp(device.filePath() + "/vendor").trimmed() == "0x10de" && slurp(device.filePath() + "/class").startsWith("0x03"));
    for (const QFileInfo &supply : QDir("/sys/class/power_supply").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
        battery = battery || (slurp(supply.filePath() + "/type").trimmed() == "Battery" && slurp(supply.filePath() + "/scope").trimmed() != "Device");
    static const QRegularExpression total("MemTotal:\\s+(\\d+)");
    const double memory = total.match(QString::fromLatin1(slurp("/proc/meminfo"))).captured(1).toDouble() * 1024;
    const QJsonObject facts{{"vendor", vendor}, {"product", product}, {"uefi", QDir("/sys/firmware/efi").exists()},
                            {"secure_boot", secure.size() > 4 && secure[4] == 1}, {"tpm", QFileInfo::exists("/sys/class/tpm/tpm0")}, {"nvidia", nvidia},
                            {"laptop", battery}, {"memory", memory}, {"x86_64", QSysInfo::currentCpuArchitecture() == "x86_64"}, {"system", QSysInfo::prettyProductName()},
                            {"boot_key", bootKey(vendor, product)}, {"duxova", QSysInfo::productType() == "duxova"}};
    QJsonObject answers{{"system", system}, {"user", user}, {"screens", screens()}, {"wifi", networks()}, {"settings", settings}, {"extras", extras(lang, desktop)}};
    if (const QJsonObject shell = duxShell(dux, duxState); !shell.isEmpty()) {
        answers["dux_shell"] = shell;
        // Who has Dux Shell already, chose this desktop too.
        for (const char *name : {"niri", "hyprland", "mango", "sway", "labwc", "scroll", "miracle", "umbriel"})
            if (desktop.contains(QLatin1String(name), Qt::CaseInsensitive))
                answers["desktop"] = QJsonObject{{"window_manager", name}};
    }
    return {{"answers", answers}, {"files", files}, {"facts", facts}};
}
