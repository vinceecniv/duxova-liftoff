// SPDX-License-Identifier: Apache-2.0
// The engine of Duxova Liftoff: Raspberry Pi Imager without its interface. Replaces cli.cpp of Imager.
//
//   liftoff-engine drives                                    the drives to write to
//   liftoff-engine write SOURCE DEVICE [--sha256 HASH] [--tail FILE OFFSET]
//
// Everything it says is one JSON object per line on stdout. --tail puts a file at a place in the image, after the
// image is verified. Closing stdin cancels. On Windows it is a part of the app itself: see src/on_windows.h.
#include "cli.h"
#include "curlnetworkconfig.h"
#include "devicewrapper.h"
#include "downloadthread.h"
#include "drivelist/drivelist.h"
#include "imagewriter.h"
#include "drivelistmodel.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <algorithm>
#include <cstdio>
#include <thread>

static void say(const QJsonObject &object)
{
    const QByteArray line = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
    fwrite(line.constData(), 1, line.size(), stdout);
    fflush(stdout);
}

static void quiet(QtMsgType, const QMessageLogContext &, const QString &message)
{
    if (qEnvironmentVariableIsSet("LIFTOFF_DEBUG"))
        fprintf(stderr, "%s\n", qPrintable(message));
}

Cli::Cli(int &argc, char *argv[]) : QObject(nullptr), _imageWriter(nullptr), _lastPercent(-1), _quiet(false)
{
    _app = new QCoreApplication(argc, argv);
    // Its own settings, not those of an Imager that is also installed.
    _app->setOrganizationName("Duxova");
    _app->setApplicationName("Liftoff engine");
    qInstallMessageHandler(quiet);
}

Cli::~Cli()
{
    delete _imageWriter;
    delete _app;
}

static bool usable(const Drivelist::DeviceDescriptor &drive)
{
    return !drive.isSystem && !drive.isVirtual && !drive.isReadOnly && drive.size > 0 && (drive.isRemovable || drive.isUSB || drive.isCard);
}

static int drives()
{
    QJsonArray found;
    for (const auto &drive : Drivelist::ListStorageDevices()) {
        if (!usable(drive))
            continue;
        QJsonArray labels;
        for (const auto &label : drive.mountpointLabels)
            if (!label.empty())
                labels.append(QString::fromStdString(Drivelist::sanitizeForDisplay(label)));
        found.append(QJsonObject{{"device", QString::fromStdString(drive.device)},
                                 {"name", QString::fromStdString(Drivelist::sanitizeForDisplay(drive.description)).simplified()},
                                 {"size", double(drive.size)}, {"labels", labels}});
    }
    say({{"drives", found}});
    return 0;
}

static QString target;  // the drive that is written
static double speed = 0;  // bytes per second in this step, as the writer measures it, without the jumps

int Cli::run()
{
    QStringList arguments = _app->arguments().mid(1);
    const QString command = arguments.isEmpty() ? QString() : arguments.takeFirst();
    if (command == "drives")
        return drives();
    if (command != "write" || arguments.size() < 2) {
        fprintf(stderr, "liftoff-engine drives | write SOURCE DEVICE [--sha256 HASH] [--tail FILE OFFSET]\n");
        return 2;
    }

    const QString source = arguments[0], device = arguments[1];
    QByteArray hash;
    for (int i = 2; i < arguments.size(); i++) {
        if (arguments[i] == "--sha256" && i + 1 < arguments.size()) {
            hash = arguments[++i].toLatin1();
        } else if (arguments[i] == "--tail" && i + 2 < arguments.size()) {
            QFile file(arguments[++i]);
            bool number = false;
            DownloadThread::tailOffset = arguments[++i].toULongLong(&number);
            if (!number || !file.open(QIODevice::ReadOnly)) {
                say({{"error", "cannot read the answers"}});
                return 1;
            }
            DownloadThread::tail = file.readAll();
        } else {
            say({{"error", "unknown option " + arguments[i]}});
            return 2;
        }
    }

    // Once more here, whatever the interface showed: never a drive of this system.
    bool allowed = false;
    for (const auto &drive : Drivelist::ListStorageDevices())
        allowed = allowed || (usable(drive) && QString::fromStdString(drive.device) == device);
    if (!allowed) {
        say({{"error", "this drive cannot be written"}, {"code", "drive"}});
        return 1;
    }

    _imageWriter = new ImageWriter(nullptr);
    connect(_imageWriter, &ImageWriter::success, this, &Cli::onSuccess);
    connect(_imageWriter, &ImageWriter::error, this, &Cli::onError);
    connect(_imageWriter, &ImageWriter::preparationStatusUpdate, this, &Cli::onPreparationStatusUpdate);
    connect(_imageWriter, &ImageWriter::downloadProgress, this, &Cli::onDownloadProgress);
    connect(_imageWriter, &ImageWriter::verifyProgress, this, &Cli::onVerifyProgress);
    connect(_imageWriter, &ImageWriter::bottleneckStatusChanged, this, [](const QVariant &, const QVariant &measured) {
        const double kilobytes = measured.toDouble();
        if (kilobytes > 0)  // it says 0 when it did not measure
            speed = speed > 0 ? speed * 0.9 + kilobytes * 1024.0 * 0.1 : kilobytes * 1024.0;
    });
    connect(_imageWriter, &ImageWriter::cancelled, this, [this] { say({{"error", "cancelled"}, {"code", "cancelled"}}); _app->exit(3); });
    connect(_imageWriter, &ImageWriter::writeCancelledDueToDeviceRemoval, this, [this] { say({{"error", "the drive was removed"}, {"code", "removed"}}); _app->exit(1); });

    const QUrl url = source.startsWith("https://") ? QUrl(source) : QUrl::fromLocalFile(QFileInfo(source).absoluteFilePath());
    if (url.isLocalFile() && !QFileInfo(source).isFile()) {
        say({{"error", "no such file"}, {"code", "source"}});
        return 1;
    }
    _imageWriter->setSrc(url, url.isLocalFile() ? QFileInfo(source).size() : 0, 0, hash);
    _imageWriter->setDst(device);
    target = device;
    _imageWriter->setVerifyEnabled(true);
#ifdef Q_OS_WIN
    _imageWriter->setEjectEnabled(false);  // a drive that is ejected there is gone for the firmware too, until somebody pulls it out
#else
    _imageWriter->setEjectEnabled(true);
#endif

    std::thread([this] {
        // A line skips the check of what was written; the end of the input stops everything.
        for (int c = getchar(); c != EOF; c = getchar())
            if (c == '\n')
                QMetaObject::invokeMethod(_imageWriter, [this] { _imageWriter->skipCurrentVerification(); }, Qt::QueuedConnection);
        QMetaObject::invokeMethod(_imageWriter, [this] { _imageWriter->cancelWrite(); }, Qt::QueuedConnection);
    }).detach();
    QTimer::singleShot(1, _imageWriter, &ImageWriter::startWrite);
    const int result = _app->exec();
    fflush(stdout);
    _Exit(result);  // the thread above still waits for stdin
}

void Cli::onSuccess()
{
    say({{"done", true}});
    _app->exit(0);
}

void Cli::onError(QVariant message)
{
    static const QRegularExpression tags("<[^>]*>");
    const QString text = message.toString().replace("<br>", "\n").remove(tags);
    // Most often it cannot be written because somebody pulled it out.
    const auto drives = Drivelist::ListStorageDevices();
    const bool there = drives.empty() || std::any_of(drives.begin(), drives.end(), [](const auto &drive) { return drive.device == target.toStdString(); });
    say({{"error", text}, {"code", !there ? "removed" : text.contains("not given permission") ? "permission" : "write"}});
    _app->exit(1);
}

void Cli::onDownloadProgress(QVariant now, QVariant total) { _printProgress("writing", now, total); }
void Cli::onVerifyProgress(QVariant now, QVariant total) { _printProgress("verifying", now, total); }
void Cli::onPreparationStatusUpdate(QVariant) { say({{"step", "preparing"}}); }

void Cli::_printProgress(const QByteArray &step, QVariant now, QVariant total)
{
    const double part = total.toDouble() > 0 ? now.toDouble() / total.toDouble() : 0;
    const int thousandth = int(part * 1000);
    if (thousandth == _lastPercent && step == _lastMsg)
        return;
    if (step != _lastMsg)
        speed = 0;
    _lastPercent = thousandth;
    _lastMsg = step;
    QJsonObject line{{"step", QString::fromLatin1(step)}, {"part", part}};
    if (speed > 0) {
        line["speed"] = speed;
        line["left"] = (total.toDouble() - now.toDouble()) / speed;  // seconds
    }
    say(line);
}

void Cli::_clearLine() { }

#ifdef Q_OS_WIN
int liftoffEngine(int argc, char **argv)
{
    CurlNetworkConfig::ensureInitialized();
    Cli cli(argc, argv);
    return cli.run();
}
#endif
