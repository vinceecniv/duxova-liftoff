#include "on_windows.h"
#include <QAbstractNativeEventFilter>
#include <QOperatingSystemVersion>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QScreen>
#include <QWindow>
#include <algorithm>
#include <QtEndian>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <thread>
#include <vector>

#include <windows.h>
#include <objbase.h>
#include <bcrypt.h>
#include <dwmapi.h>
#include <sddl.h>
#include <shellapi.h>
#include <winioctl.h>
#include <winnetwk.h>
#include <initguid.h>
#include <setupapi.h>
#include <cfgmgr32.h>

static constexpr QSize smallest(940, 660);  // as in Main.qml

static int fail(const char *why)
{
    fprintf(stderr, "%s\n", why);
    return 1;
}

static std::wstring wide(const std::string &text)
{
    std::wstring out(size_t(MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), int(out.size()));
    return out;
}

// ---------------------------------------------------------------- as administrator

// As CommandLineToArgvW takes it apart again.
static std::wstring quoted(const std::wstring &argument)
{
    std::wstring out = L"\"";
    size_t slashes = 0;
    for (const wchar_t c : argument) {
        if (c == L'"') out.append(slashes + 1, L'\\');
        slashes = c == L'\\' ? slashes + 1 : 0;
        out += c;
    }
    return out.append(slashes, L'\\') + L"\"";
}

// An administrator does not see the network drives of the user, so those get their full name.
static std::wstring everywhere(const std::wstring &argument)
{
    std::wstring path = argument;
    for (wchar_t &c : path)
        if (c == L'/') c = L'\\';
    if (path.size() < 4 || path[1] != L':' || path[2] != L'\\' || GetDriveTypeW(path.substr(0, 3).c_str()) != DRIVE_REMOTE)
        return argument;
    alignas(UNIVERSAL_NAME_INFOW) BYTE data[4096];
    DWORD size = sizeof data;
    return WNetGetUniversalNameW(path.c_str(), UNIVERSAL_NAME_INFO_LEVEL, data, &size) == NO_ERROR ? reinterpret_cast<UNIVERSAL_NAME_INFOW *>(data)->lpUniversalName : argument;
}

static HANDLE pipe(const std::wstring &name, DWORD direction)
{
    // For this user and for administrators, who can be somebody else: not everybody may install something at home.
    HANDLE token = nullptr, made = INVALID_HANDLE_VALUE;
    BYTE data[256];
    DWORD size = sizeof data;
    wchar_t *sid = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) && GetTokenInformation(token, TokenUser, data, size, &size) && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(data)->User.Sid, &sid)) {
        SECURITY_ATTRIBUTES who = {sizeof who, nullptr, FALSE};
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW((L"D:P(A;;GA;;;BA)(A;;GA;;;" + std::wstring(sid) + L")").c_str(), SDDL_REVISION_1, &who.lpSecurityDescriptor, nullptr)) {
            made = CreateNamedPipeW(name.c_str(), direction | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1 << 16, 1 << 16, 0, &who);
            LocalFree(who.lpSecurityDescriptor);
        }
        LocalFree(sid);
    }
    if (token)
        CloseHandle(token);
    return made;
}

// Wait for an overlapped operation, or until the other program is gone.
static bool finished(HANDLE file, OVERLAPPED &operation, bool started, HANDLE program, DWORD *size)
{
    if (!started && GetLastError() == ERROR_IO_PENDING) {
        const HANDLE both[2] = {operation.hEvent, program};
        if (WaitForMultipleObjects(program ? 2 : 1, both, FALSE, INFINITE) != WAIT_OBJECT_0 && !HasOverlappedIoCompleted(&operation)) {
            CancelIoEx(file, &operation);
            GetOverlappedResult(file, &operation, size, TRUE);
            return false;
        }
    } else if (!started && GetLastError() != ERROR_PIPE_CONNECTED) {
        return false;
    } else if (!started) {
        return true;
    }
    return GetOverlappedResult(file, &operation, size, TRUE);
}

static int elevated(int argc, char **argv)
{
    UCHAR random[16];
    if (BCryptGenRandom(nullptr, random, sizeof random, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return fail("no random number");
    std::wstring name = L"\\\\.\\pipe\\duxova-liftoff-";
    for (const UCHAR c : random) {
        name += L"0123456789abcdef"[c >> 4];
        name += L"0123456789abcdef"[c & 15];
    }
    // One for each direction: reading and writing on the same one would wait for each other.
    const HANDLE in = pipe(name + L"-in", PIPE_ACCESS_OUTBOUND), out = pipe(name + L"-out", PIPE_ACCESS_INBOUND);
    if (in == INVALID_HANDLE_VALUE || out == INVALID_HANDLE_VALUE)
        return fail("no pipe");
    std::wstring arguments = L"--pipe " + name;
    for (int i = 2; i < argc; i++)
        arguments += L" " + quoted(everywhere(wide(argv[i])));
    wchar_t self[32768];
    GetModuleFileNameW(nullptr, self, 32768);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SHELLEXECUTEINFOW run = {};
    run.cbSize = sizeof run;
    run.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    run.hwnd = GetForegroundWindow();  // our own, where somebody just pressed the button: then the question comes in front
    run.lpVerb = L"runas";
    run.lpFile = self;
    run.lpParameters = arguments.c_str();
    run.nShow = SW_HIDE;
    if (!ShellExecuteExW(&run) || !run.hProcess) {
        const bool refused = GetLastError() == ERROR_CANCELLED;
        printf("{\"error\":\"%s\",\"code\":\"permission\"}\n", refused ? "no permission" : "cannot run as administrator");
        fflush(stdout);
        return refused ? 126 : 1;
    }
    OVERLAPPED first = {}, second = {};
    first.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    second.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    DWORD size = 0;
    ULONG client = 0;
    for (const auto &[file, operation] : {std::pair{in, &first}, std::pair{out, &second}})
        if (!finished(file, *operation, ConnectNamedPipe(file, operation), run.hProcess, &size) || !GetNamedPipeClientProcessId(file, &client) || client != GetProcessId(run.hProcess))
            return fail("the other side does not answer");

    std::thread([in] {
        char data[4096];
        OVERLAPPED operation = {};
        operation.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        DWORD had = 0, wrote = 0;
        while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), data, sizeof data, &had, nullptr) && had) {
            operation.Offset = operation.OffsetHigh = 0;
            if (!finished(in, operation, WriteFile(in, data, had, nullptr, &operation), nullptr, &wrote))
                return;
        }
        FlushFileBuffers(in);
        CloseHandle(in);  // that is the end of its stdin too, and it stops
    }).detach();
    char data[4096];
    while (finished(out, second, ReadFile(out, data, sizeof data, nullptr, &second), nullptr, &size) && size) {
        fwrite(data, 1, size, stdout);
        fflush(stdout);
    }
    WaitForSingleObject(run.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(run.hProcess, &code);
    fflush(stdout);
    _Exit(int(code));  // the thread above still waits for stdin
}

static bool connect(const std::wstring &name, DWORD access, FILE *stream, DWORD standard, int flags)
{
    // The other side may know who this is, but not act as this administrator.
    const HANDLE file = CreateFileW(name.c_str(), access, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    if (_fileno(stream) < 0 && !freopen("NUL", access == GENERIC_READ ? "rb" : "wb", stream))  // a program with a window has none at the start
        return false;
    const int number = _open_osfhandle(intptr_t(file), flags | _O_BINARY);
    if (number < 0 || _dup2(number, _fileno(stream)) != 0)
        return false;
    _close(number);
    _setmode(_fileno(stream), _O_BINARY);
    SetStdHandle(standard, HANDLE(_get_osfhandle(_fileno(stream))));
    return true;
}

// ---------------------------------------------------------------- start from the drive, once

namespace {
constexpr auto global = L"{8be4df61-93ca-11d2-aa0d-00e098032b8c}", ours = L"{3b2f7c64-9a1e-4d0b-8c55-d0c0a7a45001}";
const QByteArray answers = QByteArray::fromHex("647c2f3b1e9a0b4d8c55d0c0a7a45001"), efi = QByteArray::fromHex("28732ac11ff8d211ba4b00a0c93ec93b");

QByteArray variable(const std::wstring &name)
{
    QByteArray data(4096, '\0');
    return data.left(GetFirmwareEnvironmentVariableW(name.c_str(), global, data.data(), DWORD(data.size())));
}
// It stays when the power goes off, and the system and the firmware can both read it. Nothing removes it.
bool store(const std::wstring &name, const wchar_t *space, QByteArray data) { return SetFirmwareEnvironmentVariableExW(name.c_str(), space, data.isEmpty() ? nullptr : data.data(), DWORD(data.size()), 7); }

std::wstring entry(int number)
{
    wchar_t name[16];
    swprintf(name, 16, L"Boot%04X", number);
    return name;
}

template <typename T> void add(QByteArray &to, T value)
{
    value = qToLittleEndian(value);
    to.append(reinterpret_cast<const char *>(&value), sizeof value);
}
}

static int startFromDrive(const std::string &device)
{
    // The same as linux/start-from-drive does; the firmware knows no difference.
    char code[64] = {};
    if (!fgets(code, sizeof code, stdin))
        code[0] = 0;
    const QByteArray secret = QByteArray(code).trimmed();
    HANDLE token;
    TOKEN_PRIVILEGES may = {1, {{{}, SE_PRIVILEGE_ENABLED}}};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &token) || !LookupPrivilegeValueW(nullptr, L"SeSystemEnvironmentPrivilege", &may.Privileges[0].Luid)
        || !AdjustTokenPrivileges(token, FALSE, &may, 0, nullptr, nullptr) || GetLastError() != ERROR_SUCCESS)
        return fail("not an administrator");
    if (!Windows::uefi())
        return fail("no UEFI");
    if (device.rfind("\\\\.\\PhysicalDrive", 0) != 0)
        return fail("not a drive");
    const HANDLE drive = CreateFileW(wide(device).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (drive == INVALID_HANDLE_VALUE)
        return fail("not a drive");
    STORAGE_PROPERTY_QUERY query = {StorageDeviceProperty, PropertyStandardQuery, {}};
    alignas(STORAGE_DEVICE_DESCRIPTOR) BYTE about[1024] = {};
    DWORD size = 0;
    const auto *what = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR *>(about);
    if (!DeviceIoControl(drive, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof query, about, sizeof about, &size, nullptr) || (!what->RemovableMedia && what->BusType != BusTypeUsb))
        return fail("not a removable drive");
    // The partition table: its header is in the second sector and the list follows, at most 128 of 128 bytes here.
    QByteArray table(1 << 16, '\0');
    if (!ReadFile(drive, table.data(), DWORD(table.size()), &size, nullptr) || size != DWORD(table.size()) || table.mid(512, 8) != "EFI PART")
        return fail("no Duxova on this drive");
    CloseHandle(drive);
    const quint64 start = qFromLittleEndian<quint64>(table.constData() + 512 + 72);
    const quint32 count = qFromLittleEndian<quint32>(table.constData() + 512 + 80), each = qFromLittleEndian<quint32>(table.constData() + 512 + 84);
    int part = 0;
    bool duxova = false;
    QByteArray found;
    for (quint32 i = 0; i < count && each >= 128 && each <= 4096 && start < 64 && start * 512 + quint64(i + 1) * each <= quint64(table.size()); i++) {
        const QByteArray one = table.mid(qsizetype(start * 512 + quint64(i) * each), each);
        duxova = duxova || one.startsWith(answers);
        if (one.startsWith(efi) && !part) {
            part = int(i) + 1;
            found = one;
        }
    }
    if (!duxova || !part)
        return fail("no Duxova on this drive");

    static const QRegularExpression right("^([2-9A-HJKMNP-Z]{4}){2,3}$");
    const bool good = right.match(QString::fromLatin1(secret)).hasMatch();
    if (!store(L"DuxovaLiftoffCode", ours, good ? secret : QByteArray()) && good)
        fprintf(stderr, "the firmware does not keep the code\n");  // then Duxova asks for it
    const QString label = "Duxova Liftoff";
    const QByteArray title(reinterpret_cast<const char *>(label.utf16()), (label.size() + 1) * 2);
    int free = -1;
    const auto clean = [&] {
        free = -1;
        for (int i = 0; i < 0x200; i++) {
            const QByteArray had = variable(entry(i));
            if (had.mid(6, title.size()) == title)
                store(entry(i), global, {});
            if (free < 0 && (had.isEmpty() || had.mid(6, title.size()) == title))
                free = i;
        }
    };
    clean();
    // The drive by the number that its partition has, and the file on it (UEFI, "EFI Device Path Protocol").
    QByteArray path;
    add<quint8>(path, 4); add<quint8>(path, 1); add<quint16>(path, 42);
    add<quint32>(path, quint32(part));
    const quint64 from = qFromLittleEndian<quint64>(found.constData() + 32), to = qFromLittleEndian<quint64>(found.constData() + 40);
    add<quint64>(path, from); add<quint64>(path, to - from + 1);
    path += found.mid(16, 16);
    add<quint8>(path, 2); add<quint8>(path, 2);
    const QString file = "\\EFI\\BOOT\\BOOTX64.EFI";
    add<quint8>(path, 4); add<quint8>(path, 4); add<quint16>(path, quint16(4 + (file.size() + 1) * 2));
    path.append(reinterpret_cast<const char *>(file.utf16()), (file.size() + 1) * 2);
    path += QByteArray::fromHex("7fff0400");
    QByteArray option, next;
    add<quint32>(option, 1);  // in use
    add<quint16>(option, quint16(path.size()));
    option += title + path;
    add<quint16>(next, quint16(free));
    // Not in the boot order: after this once everything is as before.
    if (free < 0 || !store(entry(free), global, option))
        return fail("the firmware takes no entry");
    if (!store(L"BootNext", global, next) || variable(L"BootNext") != next || variable(entry(free)) != option) {
        clean();
        return fail("the firmware does not remember it");
    }
    return 0;
}

std::optional<int> Windows::task(int argc, char **argv, int (*engine)(int argc, char **argv))
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "--elevated" && argc > 2)
        return elevated(argc, argv);
    if (what == "--pipe" && argc > 3) {
        const std::wstring name = wide(argv[2]);
        if (name.rfind(L"\\\\.\\pipe\\duxova-liftoff-", 0) != 0 || !connect(name + L"-in", GENERIC_READ, stdin, STD_INPUT_HANDLE, _O_RDONLY) || !connect(name + L"-out", GENERIC_WRITE, stdout, STD_OUTPUT_HANDLE, _O_WRONLY))
            return 1;
        if (std::string(argv[3]) == "--pipe" || std::string(argv[3]) == "--elevated")
            return 2;
        return task(argc - 2, argv + 2, engine);
    }
    if (what == "--engine") {
        // No windows of Windows about a drive without a card in it.
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
        argv[1] = argv[0];
        return engine(argc - 1, argv + 1);
    }
    if (what == "--start-from-drive" && argc == 3)
        return startFromDrive(argv[2]);
    return {};
}

bool Windows::uefi()
{
    FIRMWARE_TYPE type = FirmwareTypeUnknown;
    return GetFirmwareType(&type) && type == FirmwareTypeUefi;
}

// ---------------------------------------------------------------- the window

namespace {
struct Frame : QAbstractNativeEventFilter {
    HWND window;
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *result) override
    {
        const MSG *m = static_cast<MSG *>(message);
        if (m->hwnd != window)
            return false;
        if (m->message == WM_NCCALCSIZE && m->wParam) {
            // All of it is ours. Only a maximised window gets a piece beside the screen, for an edge that we do not have.
            if (IsZoomed(window)) {
                MONITORINFO info = {};
                info.cbSize = sizeof info;
                GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info);
                reinterpret_cast<NCCALCSIZE_PARAMS *>(m->lParam)->rgrc[0] = info.rcWork;
            }
            *result = 0;
            return true;
        }
        if (m->message == WM_NCACTIVATE) {  // or it draws the title bar of old times
            *result = DefWindowProcW(window, WM_NCACTIVATE, m->wParam, -1);
            return true;
        }
        return false;
    }
};
}

bool Windows::roundCorners() { return QOperatingSystemVersion::current() >= QOperatingSystemVersion::Windows11; }

// A laptop of 1920x1080 at 175% has room for 1097x569 and not for our smallest window.
void Windows::fit()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // as Qt does later, or the numbers are not those of the screen
    RECT room;
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &room, 0) || qEnvironmentVariableIsSet("QT_SCALE_FACTOR"))
        return;
    const double scale = GetDpiForSystem() / 96.0, part = std::min((room.right - room.left) / scale / smallest.width(), (room.bottom - room.top) / scale / smallest.height());
    if (part < 1)
        qputenv("QT_SCALE_FACTOR", QByteArray::number(std::max(part, 0.5), 'f', 3));
}

void Windows::frame(QWindow *window)
{
    const QRect room = window->screen()->availableGeometry();
    window->resize(window->size().boundedTo(room.size()));
    window->setPosition(room.center() - QRect({}, window->size()).center());
    static Frame filter;
    filter.window = reinterpret_cast<HWND>(window->winId());
    QCoreApplication::instance()->installNativeEventFilter(&filter);
    SetWindowLongPtrW(filter.window, GWL_STYLE, GetWindowLongPtrW(filter.window, GWL_STYLE) | WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SYSMENU);
    const MARGINS shadow = {0, 0, 0, 1};
    DwmExtendFrameIntoClientArea(filter.window, &shadow);
    const int round = 2;  // DWMWCP_ROUND
    DwmSetWindowAttribute(filter.window, 33, &round, sizeof round);  // DWMWA_WINDOW_CORNER_PREFERENCE; Windows 10 does not know it
    SetWindowPos(filter.window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static std::optional<DWORD> diskNumber(const wchar_t *path)
{
    const HANDLE disk = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (disk == INVALID_HANDLE_VALUE)
        return {};
    STORAGE_DEVICE_NUMBER number;
    DWORD size;
    const bool there = DeviceIoControl(disk, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0, &number, sizeof number, &size, nullptr);
    CloseHandle(disk);
    return there ? std::optional(number.DeviceNumber) : std::nullopt;
}

bool Windows::release(const QString &device)
{
    const auto wanted = diskNumber(reinterpret_cast<const wchar_t *>(device.utf16()));
    const HDEVINFO disks = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISK, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (!wanted || disks == INVALID_HANDLE_VALUE)
        return false;
    DEVINST found = 0;
    SP_DEVICE_INTERFACE_DATA one = {.cbSize = sizeof one};
    for (DWORD i = 0; !found && SetupDiEnumDeviceInterfaces(disks, nullptr, &GUID_DEVINTERFACE_DISK, i, &one); i++) {
        alignas(SP_DEVICE_INTERFACE_DETAIL_DATA_W) char room[2048];
        auto *detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W *>(room);
        detail->cbSize = sizeof *detail;
        SP_DEVINFO_DATA info = {.cbSize = sizeof info};
        if (SetupDiGetDeviceInterfaceDetailW(disks, &one, detail, sizeof room, nullptr, &info) && diskNumber(detail->DevicePath) == wanted)
            found = info.DevInst;
    }
    SetupDiDestroyDeviceInfoList(disks);
    // The disk itself is not what goes, but the first above it that can: the USB drive. Never anything else than that.
    for (ULONG status, problem; found; ) {
        DEVINST above;
        if (CM_Get_Parent(&above, found, 0) != CR_SUCCESS)
            return false;
        found = above;
        wchar_t id[MAX_DEVICE_ID_LEN];
        if (CM_Get_Device_IDW(found, id, MAX_DEVICE_ID_LEN, 0) != CR_SUCCESS || wcsncmp(id, L"USB\\", 4) != 0)
            return false;
        if (CM_Get_DevNode_Status(&status, &problem, found, 0) == CR_SUCCESS && (status & DN_REMOVABLE))
            break;
    }
    for (int i = 0; found && i < 6; i++) {  // a virus scanner or the Explorer may still look at it
        PNP_VETO_TYPE veto = PNP_VetoTypeUnknown;
        wchar_t who[MAX_PATH] = {};
        if (CM_Request_Device_EjectW(found, &veto, who, MAX_PATH, 0) == CR_SUCCESS && veto == PNP_VetoTypeUnknown)
            return true;
        Sleep(500);
    }
    return false;
}
