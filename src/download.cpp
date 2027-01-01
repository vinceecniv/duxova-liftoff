#include "download.h"
#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace {
class Worker : public QObject
{
public:
    Worker(Download *owner, const QUrl &url, const QString &path, double size, const QByteArray &sha256)
        : m_owner(owner), m_url(url), m_path(path), m_size(size), m_wanted(sha256), m_file(path + ".part") { }
    ~Worker() override
    {
        if (m_reply) {
            m_reply->disconnect(this);
            m_reply->abort();
        }
        if (m_started && !m_whole)
            m_file.remove();
    }
    void start()
    {
        if (!m_file.open(QIODevice::WriteOnly)) {
            emit m_owner->done("save");
            return;
        }
        m_started = true;
        m_net = new QNetworkAccessManager(this);
        m_reply = m_net->get(QNetworkRequest(m_url));
        m_reply->setReadBufferSize(8 << 20);  // or everything the disk cannot keep up with stays in memory
        connect(m_reply, &QNetworkReply::readyRead, this, &Worker::store);
        connect(m_reply, &QNetworkReply::finished, this, &Worker::finish);
    }

private:
    void store()
    {
        const QByteArray data = m_reply->readAll();
        m_sum.addData(data);
        m_had += data.size();
        if (!m_full && (m_file.write(data) != data.size() || m_had > m_size)) {
            m_full = true;
            m_reply->abort();
            return;
        }
        if (const int now = int(m_had / m_size * 1000); now != m_last) {
            m_last = now;
            emit m_owner->progress(qMin(1.0, m_had / m_size));
        }
    }
    void finish()
    {
        if (!m_full)
            store();
        const bool came = m_reply->error() == QNetworkReply::NoError;
        m_reply->deleteLater();
        m_reply = nullptr;
        const bool saved = m_file.flush() && !m_full;
        m_file.close();
        QString problem = m_full ? "save" : !came ? "download" : !saved ? "save" : m_sum.result().toHex() != m_wanted ? "damaged" : "";
        if (problem.isEmpty()) {
            QFile::remove(m_path);
            m_whole = m_file.rename(m_path);
            if (!m_whole)
                problem = "save";
        }
        if (!m_whole)
            m_file.remove();
        m_started = false;
        emit m_owner->done(problem);
    }

    Download *m_owner;
    QUrl m_url;
    QString m_path;
    double m_size, m_had = 0;
    QByteArray m_wanted;
    QFile m_file;
    QCryptographicHash m_sum{QCryptographicHash::Sha256};
    QNetworkAccessManager *m_net = nullptr;
    QNetworkReply *m_reply = nullptr;
    int m_last = -1;
    bool m_started = false, m_whole = false, m_full = false;
};
}

Download::Download(const QUrl &url, const QString &path, double size, const QByteArray &sha256, QObject *parent) : QObject(parent)
{
    auto *worker = new Worker(this, url, path, size, sha256);
    worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::started, worker, [worker] { worker->start(); });
    connect(&m_thread, &QThread::finished, worker, &QObject::deleteLater);
    m_thread.start();
}

Download::~Download()
{
    m_thread.quit();
    m_thread.wait();
}
