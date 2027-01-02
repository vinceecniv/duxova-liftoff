#include "answers.h"
#include "computer.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimeZone>
#include <QUrl>
#include <functional>
#include <mutex>

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <lm.h>
#include <powrprof.h>
#include <sddl.h>
#include <shellscalingapi.h>
#include <windns.h>
#include <winspool.h>
#include <wlanapi.h>

static QString text(const wchar_t *value) { return value ? QString::fromWCharArray(value) : QString(); }
static const wchar_t *wide(const QString &value) { return reinterpret_cast<const wchar_t *>(value.utf16()); }

// ---------------------------------------------------------------- the registry

static QByteArray value(HKEY root, const QString &key, const char *name, DWORD kinds)
{
    DWORD size = 0;
    const QString n = QString::fromLatin1(name);
    if (RegGetValueW(root, wide(key), wide(n), kinds | RRF_SUBKEY_WOW6464KEY, nullptr, nullptr, &size) != ERROR_SUCCESS || size > (4 << 20))
        return {};
    QByteArray data(size, '\0');
    if (RegGetValueW(root, wide(key), wide(n), kinds | RRF_SUBKEY_WOW6464KEY, nullptr, data.data(), &size) != ERROR_SUCCESS)
        return {};
    return data.left(size);
}

static QString words(HKEY root, const QString &key, const char *name)
{
    const QByteArray data = value(root, key, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_RT_REG_MULTI_SZ);
    return QString::fromWCharArray(reinterpret_cast<const wchar_t *>(data.constData()), data.size() / 2).section(QChar(0), 0, 0).trimmed();
}

static qint64 number(HKEY root, const QString &key, const char *name, qint64 other = -1)
{
    const QByteArray data = value(root, key, name, RRF_RT_REG_DWORD);
    return data.size() == 4 ? qint64(*reinterpret_cast<const DWORD *>(data.constData())) : other;
}

static QStringList children(HKEY root, const QString &key)
{
    QStringList out;
    HKEY open;
    if (RegOpenKeyExW(root, wide(key), 0, KEY_READ | KEY_WOW64_64KEY, &open) != ERROR_SUCCESS)
        return out;
    wchar_t name[256];
    for (DWORD i = 0, size = 256; RegEnumKeyExW(open, i, name, &size, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; i++, size = 256)
        out.append(text(name));
    RegCloseKey(open);
    return out;
}

static bool there(HKEY root, const QString &key)
{
    HKEY open;
    if (RegOpenKeyExW(root, wide(key), 0, KEY_READ | KEY_WOW64_64KEY, &open) != ERROR_SUCCESS)
        return false;
    RegCloseKey(open);
    return true;
}

// ---------------------------------------------------------------- language and keyboard

// "nl-NL", "zh-Hans-CN" and "sr-Latn-RS" as Linux writes them.
static QString locale(const QString &name)
{
    static const QRegularExpression parts("^([a-z]{2,3})(?:-[A-Z][a-z]{3})?-([A-Z]{2})\\b");
    const auto match = parts.match(name);
    return match.hasMatch() ? match.captured(1) + "_" + match.captured(2) : QString();
}

static QString displayLanguage()
{
    ULONG count = 0, size = 0;
    GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size);
    QString names(size, QChar(0));
    if (!size || !GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, reinterpret_cast<wchar_t *>(names.data()), &size))
        return {};
    const QString first = names.section(QChar(0), 0, 0);
    // "en-GB" and "nl-BE" say enough; the region of the formats makes it more precise when it is of the same language.
    wchar_t region[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(region, LOCALE_NAME_MAX_LENGTH);
    const QString formats = locale(text(region)), language = locale(first).isEmpty() ? locale(QLocale(first).name().replace('_', '-')) : locale(first);
    return formats.section('_', 0, 0) == language.section('_', 0, 0) ? formats : language;
}

// The layouts of Windows by their number, with the names of XKB. What is not here gets that of its country.
static const struct { quint32 id; const char *layout, *variant; } layouts[] = {
    {0x00000409, "us", ""}, {0x00020409, "us", "intl"}, {0x00010409, "us", "dvorak"}, {0x00030409, "us", "dvorak-l"}, {0x00040409, "us", "dvorak-r"}, {0x00060409, "us", "colemak"},
    {0x00000809, "gb", ""}, {0x00000452, "gb", "extd"}, {0x00001809, "ie", ""}, {0x00000413, "nl", ""}, {0x0000080c, "be", ""}, {0x0001080c, "be", ""}, {0x00000813, "be", ""},
    {0x0000040c, "fr", ""}, {0x0001040c, "fr", "afnor"}, {0x0002040c, "fr", "bepo_afnor"}, {0x0000100c, "ch", "fr"}, {0x00000807, "ch", ""}, {0x0000046e, "ch", "fr"},
    {0x00001009, "ca", ""}, {0x00000c0c, "ca", "fr-legacy"}, {0x00011009, "ca", "multix"}, {0x00000407, "de", ""}, {0x00010407, "de", ""}, {0x00020407, "de", "e1"}, {0x00030407, "de", "e2"},
    {0x0000040a, "es", ""}, {0x0001040a, "es", ""}, {0x0000080a, "latam", ""}, {0x00000410, "it", ""}, {0x00010410, "it", "ibm"}, {0x00000416, "br", ""}, {0x00010416, "br", ""}, {0x00000816, "pt", ""},
    {0x00000415, "pl", ""}, {0x00010415, "pl", "qwertz"}, {0x00000419, "ru", ""}, {0x00010419, "ru", "typewriter"}, {0x00020419, "ru", "phonetic_winkeys"}, {0x00000422, "ua", ""}, {0x00020422, "ua", "winkeysenhanced"},
    {0x0000041d, "se", ""}, {0x0000083b, "se", "smi"}, {0x0000043b, "no", "smi"}, {0x0001083b, "fi", "smi"}, {0x0000040b, "fi", ""}, {0x00000414, "no", ""}, {0x00000406, "dk", ""}, {0x0000040f, "is", ""}, {0x00000438, "fo", ""},
    {0x0000040e, "hu", ""}, {0x0001040e, "hu", "101_qwertz_comma_dead"}, {0x0000042a, "vn", ""}, {0x00000411, "jp", ""}, {0x00000412, "kr", ""}, {0x00000404, "us", ""}, {0x00000804, "us", ""},
    {0x00000408, "gr", ""}, {0x00000405, "cz", ""}, {0x00010405, "cz", "qwerty"}, {0x0000041b, "sk", ""}, {0x0001041b, "sk", "qwerty"}, {0x0000041a, "hr", ""}, {0x00000424, "si", ""}, {0x0000041c, "al", ""},
    {0x00000418, "ro", "winkeys"}, {0x00010418, "ro", "std"}, {0x00020418, "ro", ""}, {0x00000402, "bg", ""}, {0x00030402, "bg", ""}, {0x00020402, "bg", "phonetic"}, {0x00040402, "bg", "phonetic"},
    {0x0000041f, "tr", ""}, {0x0001041f, "tr", "f"}, {0x0000040d, "il", ""}, {0x0002040d, "il", "si2"}, {0x00000401, "ara", ""}, {0x00000429, "ir", ""}, {0x00000425, "ee", ""}, {0x00000426, "lv", ""}, {0x00020426, "lv", "modern"},
    {0x00000427, "lt", ""}, {0x0000042f, "mk", ""}, {0x0000081a, "rs", "latin"}, {0x00000c1a, "rs", ""}, {0x0000042b, "am", ""}, {0x00000437, "ge", ""}, {0x0000043f, "kz", ""}, {0x0000041e, "th", ""}, {0x00000423, "by", ""}};

static QJsonObject keyboard()
{
    // What somebody chose as the default, or else the first of the list: "0409:00020409", "00000409", or "d0010409" for one that is replaced.
    QString id = words(HKEY_CURRENT_USER, "Control Panel\\International\\User Profile", "InputMethodOverride").section(':', 1);
    static const QRegularExpression good("^[0-9a-f]{8}$", QRegularExpression::CaseInsensitiveOption);
    if (!good.match(id).hasMatch())
        id = words(HKEY_CURRENT_USER, "Keyboard Layout\\Preload", "1");
    if (const QString other = words(HKEY_CURRENT_USER, "Keyboard Layout\\Substitutes", id.toLatin1().constData()); !other.isEmpty())
        id = other;
    bool is = false;
    const quint32 wanted = id.toUInt(&is, 16);
    if (!is)
        return {};
    for (const auto &l : layouts)
        if (l.id == wanted)
            return {{"layout", l.layout}, {"variant", l.variant}};
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
    LCIDToLocaleName(wanted & 0xffff, name, LOCALE_NAME_MAX_LENGTH, 0);
    const QString country = locale(text(name)).section('_', 1).toLower();
    QFile known(":/assets/keyboards.tsv");
    return !country.isEmpty() && known.open(QIODevice::ReadOnly) && ("\n" + known.readAll()).contains("\n" + country.toLatin1() + "+\t") ? QJsonObject{{"layout", country}, {"variant", ""}} : QJsonObject();
}

// ---------------------------------------------------------------- the user

static QString sid()
{
    HANDLE token;
    QString out;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return out;
    BYTE data[256];
    DWORD size = sizeof data;
    wchar_t *said = nullptr;
    if (GetTokenInformation(token, TokenUser, data, size, &size) && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(data)->User.Sid, &said)) {
        out = text(said);
        LocalFree(said);
    }
    CloseHandle(token);
    return out;
}

static QJsonObject user()
{
    wchar_t name[UNLEN + 1] = {};
    DWORD size = UNLEN + 1;
    if (!GetUserNameW(name, &size))
        return {};
    const QString login = text(name);
    QString full;
    USER_INFO_10 *info = nullptr;
    if (NetUserGetInfo(nullptr, name, 10, reinterpret_cast<BYTE **>(&info)) == NERR_Success) {
        full = text(info->usri10_full_name);
        NetApiBufferFree(info);
    }
    if (full.isEmpty())  // of a company, as it was at the last time of logging in
        full = words(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI", "LastLoggedOnDisplayName");
    full = full.remove(':').trimmed();
    // With an account of Microsoft the name is the first five letters of somebody's address: "vince" for Vincent.
    const QString first = Answers::accountName(full), short_ = Answers::accountName(login);
    return {{"name", short_.size() == 5 && first.startsWith(short_) ? first : short_}, {"full_name", full.isEmpty() ? login : full}};
}

static QString picture()
{
    const QString key = "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\AccountPicture\\Users\\" + sid();
    for (const char *size : {"Image1080", "Image448", "Image424", "Image240", "Image208"})
        if (const QString file = words(HKEY_LOCAL_MACHINE, key, size); QFileInfo(file).isFile())
            return QDir::fromNativeSeparators(file);
    return {};
}

static QString wallpaper()
{
    wchar_t path[1024] = {};
    if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, 1024, path, 0) || !path[0])
        return {};  // a colour
    // What came with Windows nobody chose, and it is of Microsoft.
    wchar_t windows[MAX_PATH] = {};
    GetWindowsDirectoryW(windows, MAX_PATH);
    const auto own = [&](const QString &file) { return file.startsWith(text(windows) + "\\", Qt::CaseInsensitive); };
    const QString now = text(path), copy = qEnvironmentVariable("APPDATA") + "\\Microsoft\\Windows\\Themes\\TranscodedWallpaper";
    if (own(now))
        return {};
    return QFileInfo(now).isFile() ? QDir::fromNativeSeparators(now) : QFileInfo(copy).isFile() ? QDir::fromNativeSeparators(copy) : QString();
}

// ---------------------------------------------------------------- screens, energy and the rest

static BOOL CALLBACK oneScreen(HMONITOR monitor, HDC, RECT *, LPARAM list)
{
    MONITORINFOEXW info = {};
    info.cbSize = sizeof info;
    DEVMODEW mode = {};
    mode.dmSize = sizeof mode;
    DISPLAY_DEVICEW device = {};
    device.cb = sizeof device;
    if (!GetMonitorInfoW(monitor, &info) || !EnumDisplaySettingsExW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0) || !EnumDisplayDevicesW(info.szDevice, 0, &device, EDD_GET_DEVICE_INTERFACE_NAME))
        return TRUE;
    // \\?\DISPLAY#GSM7707#5&2f0c149&0&UID4352#{e6f07b5f-ee97-4a90-b076-33f57bf4eaa7}
    const QStringList path = text(device.DeviceID).split('#');
    QJsonObject screen;
    if (path.size() > 2)
        screen = Computer::edid(value(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Enum\\DISPLAY\\" + path[1] + "\\" + path[2] + "\\Device Parameters", "EDID", RRF_RT_REG_BINARY));
    static const QRegularExpression known("^[A-Z]{3}[0-9A-F]{4}$");
    if (screen.isEmpty() && path.size() > 1 && known.match(path[1].toUpper()).hasMatch())
        screen["id"] = path[1].toUpper();
    if (screen.isEmpty())
        return TRUE;
    UINT dpi = 96, same = 96;
    GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi, &same);
    screen["scale"] = dpi / 96.0;
    screen["position"] = QJsonArray{int(mode.dmPosition.x), int(mode.dmPosition.y)};
    screen["size"] = QJsonArray{int(mode.dmPelsWidth), int(mode.dmPelsHeight)};
    screen["rotation"] = int(mode.dmDisplayOrientation) * 90;
    if (info.dwFlags & MONITORINFOF_PRIMARY)
        screen["main"] = true;
    reinterpret_cast<QJsonArray *>(list)->append(screen);
    return TRUE;
}

static QJsonObject power()
{
    // The minutes that the settings of Windows show, for the plan in use.
    static const GUID video = {0x7516b95f, 0xf776, 0x4464, {0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99}}, off = {0x3c0bc021, 0xc8a8, 0x4e07, {0xa9, 0x73, 0x6b, 0x14, 0xcb, 0xcb, 0x2b, 0x7e}},
                      sleep = {0x238c9fa8, 0x0aad, 0x41ed, {0x83, 0xf4, 0x97, 0xbe, 0x24, 0x2c, 0x8f, 0x20}}, idle = {0x29f6c1db, 0x86da, 0x48c5, {0x9f, 0xdb, 0xf2, 0xb6, 0x7b, 0x1f, 0x44, 0xda}};
    GUID *plan = nullptr;
    if (PowerGetActiveScheme(nullptr, &plan) != ERROR_SUCCESS)
        return {};
    SYSTEM_POWER_CAPABILITIES can = {};
    GetPwrCapabilities(&can);  // spare2[2] is AoAc, "modern standby": this header is older than that
    // With a password on the screen saver the computer locks by then. Otherwise it locks with sleeping, which newer laptops do together with the screen.
    const QString desktop = "Control Panel\\Desktop";
    const bool saver = words(HKEY_CURRENT_USER, desktop, "ScreenSaveActive") == "1" && words(HKEY_CURRENT_USER, desktop, "ScreenSaverIsSecure") == "1" && !words(HKEY_CURRENT_USER, desktop, "SCRNSAVE.EXE").isEmpty();
    const double saving = words(HKEY_CURRENT_USER, desktop, "ScreenSaveTimeOut").toDouble() / 60;
    QJsonObject out;
    for (const bool battery : {false, true}) {
        const auto minutes = [&](const GUID &group, const GUID &what) {
            DWORD seconds = 0;
            return (battery ? PowerReadDCValueIndex(nullptr, plan, &group, &what, &seconds) : PowerReadACValueIndex(nullptr, plan, &group, &what, &seconds)) == ERROR_SUCCESS ? seconds / 60.0 : -1;
        };
        const double screen = minutes(video, off), sleeps = minutes(sleep, idle);
        if (screen < 0 || sleeps < 0)
            continue;
        out[battery ? "battery" : "plugged_in"] = QJsonObject{{"screen_off", screen}, {"lock", saver && saving > 0 ? saving : can.spare2[2] ? screen : sleeps}, {"sleep", sleeps}};
    }
    LocalFree(plan);
    return out;
}

// What this computer is used for, as far as Duxova has an extra for it. Nothing of it leaves the computer, except in the answers.
static QJsonArray extras(const QString &language)
{
    QJsonArray out;
    if (!words(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath").isEmpty() || there(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Epic Games\\EpicGamesLauncher")
        || there(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\GOG.com\\GalaxyClient") || there(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Blizzard Entertainment\\Battle.net"))
        out.append("gaming");
    HKL typed[64];
    const int count = GetKeyboardLayoutList(64, typed);
    for (const auto &[code, id] : {std::pair{"zh", LANG_CHINESE}, std::pair{"ja", LANG_JAPANESE}, std::pair{"ko", LANG_KOREAN}})
        if (language.startsWith(QLatin1String(code) + "_") || std::any_of(typed, typed + count, [id](HKL l) { return PRIMARYLANGID(LOWORD(quintptr(l))) == id; }))
            out.append(QString("input-") + code);
    if (there(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tailscale"))
        out.append("tailscale");
    if (QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Microsoft/Windows/FileHistory/Configuration/Config1.xml"))
        out.append("backup");
    return out;
}

// ---------------------------------------------------------------- Wi-Fi

namespace {
// Not every Windows has this, so it is looked up instead of linked: without it the app would not even start.
struct Wlan {
    decltype(&WlanOpenHandle) open = nullptr;
    decltype(&WlanCloseHandle) close = nullptr;
    decltype(&WlanEnumInterfaces) cards = nullptr;
    decltype(&WlanGetProfileList) list = nullptr;
    decltype(&WlanGetProfile) profile = nullptr;
    decltype(&WlanFreeMemory) free = nullptr;
    HANDLE handle = nullptr;

    Wlan()
    {
        const HMODULE library = LoadLibraryExW(L"wlanapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto find = [library](auto &to, const char *name) { to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(reinterpret_cast<void *>(library ? GetProcAddress(library, name) : nullptr)); return to != nullptr; };
        DWORD version = 0;
        if (!find(open, "WlanOpenHandle") || !find(close, "WlanCloseHandle") || !find(cards, "WlanEnumInterfaces") || !find(list, "WlanGetProfileList") || !find(profile, "WlanGetProfile") || !find(free, "WlanFreeMemory")
            || open(2, nullptr, &version, &handle) != ERROR_SUCCESS)
            handle = nullptr;
    }
    ~Wlan() { if (handle) close(handle, nullptr); }

    // Every known network, until `seen` says that it is enough.
    void each(bool secrets, const std::function<bool(const QJsonObject &)> &seen)
    {
        WLAN_INTERFACE_INFO_LIST *all = nullptr;
        if (!handle || cards(handle, nullptr, &all) != ERROR_SUCCESS)
            return;
        bool going = true;
        for (DWORD i = 0; i < all->dwNumberOfItems && going; i++) {
            const GUID &card = all->InterfaceInfo[i].InterfaceGuid;
            WLAN_PROFILE_INFO_LIST *names = nullptr;
            if (list(handle, &card, nullptr, &names) != ERROR_SUCCESS)
                continue;
            for (DWORD j = 0; j < names->dwNumberOfItems && going; j++) {
                wchar_t *xml = nullptr;
                DWORD flags = secrets ? WLAN_PROFILE_GET_PLAINTEXT_KEY : 0, access = 0;
                if (profile(handle, &card, names->ProfileInfo[j].strProfileName, nullptr, &xml, &flags, &access) != ERROR_SUCCESS)
                    continue;
                QJsonObject network = Computer::network(text(xml).toUtf8());
                SecureZeroMemory(xml, wcslen(xml) * sizeof *xml);
                free(xml);
                network["profile"] = text(names->ProfileInfo[j].strProfileName);
                going = seen(network);
            }
            free(names);
        }
        free(all);
    }
};
}

static QJsonArray networks()
{
    // When each was used last. Asking which one is in use now needs the permission for the location of somebody.
    QHash<QString, double> used;
    const QString known = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkList\\Profiles";
    for (const QString &id : children(HKEY_LOCAL_MACHINE, known)) {
        const QByteArray date = value(HKEY_LOCAL_MACHINE, known + "\\" + id, "DateLastConnected", RRF_RT_REG_BINARY);
        if (date.size() != sizeof(SYSTEMTIME))
            continue;
        const auto *t = reinterpret_cast<const SYSTEMTIME *>(date.constData());
        const double when = double(QDateTime(QDate(t->wYear, t->wMonth, t->wDay), QTime(t->wHour, t->wMinute, t->wSecond)).toSecsSinceEpoch());
        const QString name = words(HKEY_LOCAL_MACHINE, known + "\\" + id, "ProfileName");
        used[name] = qMax(used.value(name), when);
    }
    QJsonArray out;
    QStringList seen;
    Wlan().each(false, [&](QJsonObject network) {
        const QString name = network["name"].toString(), profile = network.take("profile").toString();
        if (!name.isEmpty() && !seen.contains(name)) {
            seen.append(name);
            network["used"] = used.value(profile, used.value(name));
            network.remove("password");
            network.remove("locked");
            out.append(network);
        }
        return true;
    });
    return out;
}

QString Computer::wifiPassword(const QString &name)
{
    QString password;
    Wlan().each(true, [&](const QJsonObject &network) {
        if (network["name"] != name || network["locked"].toBool())
            return true;
        password = network["password"].toString();
        return password.isEmpty();
    });
    return password;
}

// ---------------------------------------------------------------- printers

// What makes itself known on the network, in the two seconds that somebody waits for it.
namespace {
struct Browse {
    std::mutex lock;
    QStringList names;
    QList<Computer::Service> found;
};
}

static void WINAPI browsed(DWORD status, void *context, DNS_RECORD *records)
{
    auto *all = static_cast<Browse *>(context);
    const std::lock_guard guard(all->lock);
    if (status == ERROR_SUCCESS)
        for (const DNS_RECORD *r = records; r; r = r->pNext)
            if (r->wType == DNS_TYPE_PTR)
                if (const QString name = text(r->Data.PTR.pNameHost); !all->names.contains(name))
                    all->names.append(name);
    if (records)
        DnsRecordListFree(records, DnsFreeRecordList);
}

static void WINAPI resolved(DWORD status, void *context, DNS_SERVICE_INSTANCE *instance)
{
    auto *all = static_cast<Browse *>(context);
    const std::lock_guard guard(all->lock);
    if (status == ERROR_SUCCESS && instance) {
        static const QRegularExpression parts("^(.+)\\.(_ipps?\\._tcp)\\.local\\.?$");
        const auto match = parts.match(text(instance->pszInstanceName));
        // Windows writes a dot in the name of a printer as "\.".
        static const QRegularExpression escape("\\\\(.)");
        Computer::Service s{match.captured(1).replace(escape, "\\1"), match.captured(2), text(instance->pszHostName), {}, instance->wPort, false, {}};
        if (instance->ip4Address) {
            const auto *ip = reinterpret_cast<const BYTE *>(instance->ip4Address);
            s.address = QString("%1.%2.%3.%4").arg(ip[0]).arg(ip[1]).arg(ip[2]).arg(ip[3]);
        }
        for (DWORD i = 0; i < instance->dwPropertyCount; i++)
            s.about[text(instance->keys[i]).toLower()] = text(instance->values[i]);
        if (match.hasMatch())
            all->found.append(s);
    }
    if (instance)
        DnsServiceFreeInstance(instance);
}

static QList<Computer::Service> nearby()
{
    // It lives on: an answer that comes too late still has a place to go.
    static auto *all = new Browse;
    {
        const std::lock_guard guard(all->lock);
        all->names.clear();
        all->found.clear();
    }
    const auto wait = [](const std::function<bool()> &ready, int least, int most) { for (int i = 0; i < most && (i < least || !ready()); i += 50) Sleep(50); };
    DNS_SERVICE_CANCEL stop[2] = {};
    bool started[2] = {};
    const wchar_t *kinds[2] = {L"_ipps._tcp.local", L"_ipp._tcp.local"};
    for (int i = 0; i < 2; i++) {
        DNS_SERVICE_BROWSE_REQUEST request = {};
        request.Version = DNS_QUERY_REQUEST_VERSION1;
        request.QueryName = kinds[i];
        request.pBrowseCallback = browsed;
        request.pQueryContext = all;
        started[i] = DnsServiceBrowse(&request, &stop[i]) == DNS_REQUEST_PENDING;
    }
    wait([] { return false; }, 2500, 2500);
    for (int i = 0; i < 2; i++)
        if (started[i])
            DnsServiceBrowseCancel(&stop[i]);
    QStringList names;
    {
        const std::lock_guard guard(all->lock);
        names = all->names.mid(0, 40);
    }
    QList<DNS_SERVICE_CANCEL> asked(names.size());
    for (int i = 0; i < names.size(); i++) {
        DNS_SERVICE_RESOLVE_REQUEST request = {};
        request.Version = DNS_QUERY_REQUEST_VERSION1;
        request.QueryName = const_cast<wchar_t *>(wide(names[i]));
        request.pResolveCompletionCallback = resolved;
        request.pQueryContext = all;
        DnsServiceResolve(&request, &asked[i]);
    }
    wait([&] { const std::lock_guard guard(all->lock); return all->found.size() >= names.size(); }, 0, 3000);
    const std::lock_guard guard(all->lock);
    return all->found;
}

// A printer on USB that needs no driver has an interface for it (class 7, subclass 1, protocol 4: IPP over USB).
static QString onUsb(const QString &)
{
    QString state = "unplugged";
    const QString all = "SYSTEM\\CurrentControlSet\\Enum\\USB";
    for (const QString &device : children(HKEY_LOCAL_MACHINE, all))
        for (const QString &one : children(HKEY_LOCAL_MACHINE, all + "\\" + device)) {
            const QByteArray data = value(HKEY_LOCAL_MACHINE, all + "\\" + device + "\\" + one, "CompatibleIDs", RRF_RT_REG_MULTI_SZ);
            const QString kinds = QString::fromWCharArray(reinterpret_cast<const wchar_t *>(data.constData()), data.size() / 2);
            if (kinds.contains("Class_07&SubClass_01&Prot_04", Qt::CaseInsensitive))
                return "ready";
            if (kinds.contains("Class_07", Qt::CaseInsensitive))
                state = "driver";
        }
    return state;
}

QJsonArray Computer::printersHere()
{
    DWORD size = 0, count = 0;
    EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, nullptr, 2, nullptr, 0, &size, &count);
    QByteArray data(size, '\0');
    if (!size || !EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, nullptr, 2, reinterpret_cast<BYTE *>(data.data()), size, &size, &count))
        count = 0;
    wchar_t chosen[256] = {};
    DWORD length = 256;
    GetDefaultPrinterW(chosen, &length);
    const auto *all = reinterpret_cast<const PRINTER_INFO_2W *>(data.constData());
    static const QRegularExpression nothing("^(nul|file|portprompt|shrfax|xpsport|microsoft\\.|onenote|pdf|documents\\\\|[a-z]:\\\\)|\\.pdf$|fax", QRegularExpression::CaseInsensitiveOption), address("https?://(\\[[^\\]]+\\]|[^:/]+)");
    QList<Queue> queues;
    for (DWORD i = 0; i < count && queues.size() < 12; i++) {
        const QString name = text(all[i].pPrinterName), port = text(all[i].pPortName).section(',', 0, 0), where = text(all[i].pLocation);
        Queue q{name, name, {}, false, name == text(chosen)};
        const QString tcp = "SYSTEM\\CurrentControlSet\\Control\\Print\\Monitors\\Standard TCP/IP Port\\Ports\\" + port;
        QString host = words(HKEY_LOCAL_MACHINE, tcp, "HostName");
        if (host.isEmpty())
            host = words(HKEY_LOCAL_MACHINE, tcp, "IPAddress");
        if (nothing.match(port).hasMatch())
            continue;
        if (all[i].Attributes & PRINTER_ATTRIBUTE_NETWORK && name.startsWith("\\\\") && !port.startsWith("http"))
            q.account = true, q.uri = "smb:" + QString(name).replace('\\', '/');  // of the server of an office
        else if (!host.isEmpty())
            q.uri = "socket://" + host;
        else if (port.startsWith("http"))
            q.uri = port;
        else if (port.startsWith("USB", Qt::CaseInsensitive) || port.startsWith("DOT4", Qt::CaseInsensitive))
            q.uri = "usb://" + QString::fromLatin1(QUrl::toPercentEncoding(name));
        else if (const auto at = address.match(where); at.hasMatch())  // found by Windows itself, and then the address is here
            q.uri = "socket://" + at.captured(1);
        else if (port.startsWith("WSD", Qt::CaseInsensitive) || port.startsWith("IPP", Qt::CaseInsensitive))
            q.name = queueName(name), q.uri = "implicitclass://" + q.name;
        else
            q.uri = "parallel:" + port;
        queues.append(q);
    }
    WSADATA started;
    WSAStartup(MAKEWORD(2, 2), &started);
    return printers(queues, nearby(), askPrinter, onUsb);
}

// ---------------------------------------------------------------- everything

QJsonObject Computer::look()
{
    const QLocale formats = QLocale::system();
    QJsonObject system{{"time_zone", QString::fromLatin1(QTimeZone::systemTimeZoneId())}};
    const QString language = displayLanguage();
    if (!language.isEmpty())
        system["language"] = language;
    // Windows makes up DESKTOP-4F2K9QX by itself.
    static const QRegularExpression invented("^(desktop|laptop|win|windows)-[a-z0-9]{5,}$");
    if (const QString host = Answers::hostName(QSysInfo::machineHostName()); !host.isEmpty() && !invented.match(host).hasMatch())
        system["hostname"] = host;
    if (const QJsonObject keys = keyboard(); !keys.isEmpty())
        system["keyboard"] = keys;

    QJsonObject files;
    if (const QString file = picture(); !file.isEmpty())
        files["picture"] = file;
    if (const QString file = wallpaper(); !file.isEmpty())
        files["wallpaper"] = file;

    QJsonObject settings{{"first_day_of_week", QStringList{"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"}.at(formats.firstDayOfWeek() - 1)},
                         {"temperature", formats.measurementSystem() == QLocale::ImperialUSSystem ? "fahrenheit" : "celsius"},
                         {"clock", formats.timeFormat(QLocale::ShortFormat).contains("AP", Qt::CaseInsensitive) ? "12h" : "24h"},
                         {"theme", number(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", "AppsUseLightTheme", 1) ? "light" : "dark"}};
    if (const QJsonObject energy = power(); !energy.isEmpty())
        settings["power"] = energy;
    QJsonArray screens;
    EnumDisplayMonitors(nullptr, nullptr, oneScreen, reinterpret_cast<LPARAM>(&screens));

    // A computer that somebody built has the name of its main board.
    const QString bios = "HARDWARE\\DESCRIPTION\\System\\BIOS";
    QString vendor = words(HKEY_LOCAL_MACHINE, bios, "SystemManufacturer"), product = words(HKEY_LOCAL_MACHINE, bios, "SystemProductName");
    static const QRegularExpression nothing("to be filled|system manufacturer|default string|system product", QRegularExpression::CaseInsensitiveOption);
    if (vendor.isEmpty() || nothing.match(vendor).hasMatch())
        vendor = words(HKEY_LOCAL_MACHINE, bios, "BaseBoardManufacturer");
    if (product.isEmpty() || nothing.match(product).hasMatch())
        product = words(HKEY_LOCAL_MACHINE, bios, "BaseBoardProduct");
    // Lenovo has a number there, and the name that is on the laptop in the version.
    if (const QString name = words(HKEY_LOCAL_MACHINE, bios, "SystemVersion"); vendor.startsWith("lenovo", Qt::CaseInsensitive) && name.contains(' '))
        product = name;
    FIRMWARE_TYPE firmware = FirmwareTypeUnknown;
    GetFirmwareType(&firmware);
    MEMORYSTATUSEX memory = {};
    memory.dwLength = sizeof memory;
    GlobalMemoryStatusEx(&memory);
    SYSTEM_POWER_STATUS supply = {};
    const bool battery = GetSystemPowerStatus(&supply) && supply.BatteryFlag != 255 && !(supply.BatteryFlag & 128);
    bool nvidia = false;
    const QString cards = "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
    for (const QString &card : children(HKEY_LOCAL_MACHINE, cards))
        nvidia = nvidia || words(HKEY_LOCAL_MACHINE, cards + "\\" + card, "MatchingDeviceId").contains("ven_10de", Qt::CaseInsensitive);
    const bool tpm = number(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\TPM\\Enum", "Count", 0) > 0;
    const QJsonObject facts{{"vendor", vendor}, {"product", product}, {"uefi", firmware == FirmwareTypeUefi}, {"secure_boot", number(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", "UEFISecureBootEnabled", 0) == 1},
                            {"tpm", tpm}, {"nvidia", nvidia}, {"laptop", battery}, {"memory", double(memory.ullTotalPhys)}, {"x86_64", QSysInfo::currentCpuArchitecture() == "x86_64"},
                            {"system", QSysInfo::prettyProductName()}, {"boot_key", bootKey(vendor, product)}, {"duxova", false}};
    const QJsonObject answers{{"system", system}, {"user", user()}, {"screens", screens}, {"wifi", networks()}, {"settings", settings}, {"extras", extras(language)}};
    return {{"answers", answers}, {"files", files}, {"facts", facts}};
}
