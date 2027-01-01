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
            // In large pieces: a stick needs seconds for thousands of small ones. Whole blocks, as direct access asks for.
            const quint64 from = tailOffset / 4096 * 4096, before = tailOffset - from;
            const std::size_t room = (before + tail.size() + 4095) / 4096 * 4096, piece = 4 << 20;
            const std::unique_ptr<std::uint8_t, void (*)(void *)> memory(static_cast<std::uint8_t *>(qMallocAligned(room, 4096)), qFreeAligned);
            std::uint8_t *data = memory.get();
            const auto good = [](rpi_imager::FileError result) { if (result != rpi_imager::FileError::kSuccess) throw std::runtime_error("no access to the drive"); };
            const auto read = [&] {
                good(_file->Seek(from));
                for (std::size_t at = 0, got = 0; at < room; at += got)
                {
                    good(_file->ReadSequential(data + at, std::min(piece, room - at), got));
                    if (!got) throw std::runtime_error("the drive ends too soon");
                }
            };
            if (!data) throw std::runtime_error("no memory");
            if (before || room != std::size_t(tail.size())) read();  // what is around it stays
            memcpy(data + before, tail.constData(), tail.size());
            good(_file->Seek(from));
            for (std::size_t at = 0; at < room; at += piece)
                good(_file->WriteSequential(data + at, std::min(piece, room - at)));
            good(_file->ForceSync());
            memset(data, 0, room);
            read();
            same = !memcmp(data + before, tail.constData(), tail.size());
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
