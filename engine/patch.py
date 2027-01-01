#!/usr/bin/env python3
"""Make the engine from the source of Raspberry Pi Imager. Usage: patch.py <source of Imager>

Each change looks for exact text, so a new version of Imager that moves something stops the build here.
"""
import shutil, sys
from pathlib import Path

here, source = Path(__file__).parent, Path(sys.argv[1]) / "src"


def change(name, *pairs):
    path = source / name; text = path.read_text()
    for old, new in pairs:
        if text.count(old) != 1: sys.exit(f"{name}: found {text.count(old)} times: {old[:70]!r}")
        text = text.replace(old, new)
    path.write_text(text)


shutil.copy(here / "cli.cpp", source / "cli.cpp")
# The answers go in after the image is verified and before the partition table makes the drive visible.
change("downloadthread.h", ("    virtual ~DownloadThread();\n", "    virtual ~DownloadThread();\n\n    // Duxova Liftoff: written at this place in the image once that is verified\n    static inline QByteArray tail;\n    static inline quint64 tailOffset = 0;\n"))
change("downloadthread.cpp", ("    if (_firstBlock)\n    {\n        qDebug() << \"Writing first block (which we skipped at first)\";\n", '''    if (!tail.isEmpty())
    {
        bool same = false;
        try
        {
            DeviceWrapper place(_file.get());
            place.pwrite(tail.constData(), tail.size(), tailOffset);
            place.sync();
            DeviceWrapper again(_file.get());
            QByteArray back(tail.size(), 0);
            again.pread(back.data(), back.size(), tailOffset);
            same = back == tail;
        }
        catch (std::runtime_error &err) { qDebug() << "tail:" << err.what(); }
        if (!same)
        {
            DownloadThread::_onDownloadError(tr("The answers could not be written."));
            return;
        }
    }

    if (_firstBlock)
    {
        qDebug() << "Writing first block (which we skipped at first)";
'''))
# The quick check by the helper does not listen to "skip"; only the slow one does.
change("downloadthread.cpp", ("            _onVerifyProgress();\n            return !_cancelled;\n", "            _onVerifyProgress();\n            return !_cancelled && _verifyEnabled;\n"))
# Imager reports each download to Raspberry Pi. We report nothing to anybody.
change("imagewriter.cpp", ("static QByteArray telemetryEndpoint()\n{\n", "static QByteArray telemetryEndpoint()\n{\n    return {};\n"))
change("CMakeLists.txt", ('OUTPUT_NAME "rpi-imager-cli"', 'OUTPUT_NAME "liftoff-engine"'))
# Imager puts the labels around the name of a drive. We want the bare name, as the boot menu shows it, and the labels apart.
change("drivelist/drivelist_linux.cpp",
       ('    addIfNotEmpty(bdev["label"].toString());\n', ''),
       ('        descParts.append("(" + labels.join(", ") + ")");\n', '        device.mountpointLabels.clear();\n        for (const QString &label : labels)\n            device.mountpointLabels.push_back(label.toStdString());\n'))
