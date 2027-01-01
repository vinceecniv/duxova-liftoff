// One download to a file, in a thread of its own: the disk can be slower than the network, and the window keeps moving.
#pragma once
#include <QObject>
#include <QThread>
#include <QUrl>

class Download : public QObject
{
    Q_OBJECT
public:
    // Lands in path + ".part", and gets its name when it is whole and the checksum is right.
    Download(const QUrl &url, const QString &path, double size, const QByteArray &sha256, QObject *parent = nullptr);
    ~Download() override;  // stops it; half a download is of no use and goes away

signals:
    void progress(double part);
    void done(const QString &problem);  // empty when it is there

private:
    QThread m_thread;
};
