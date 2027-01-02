// What the interface talks to: what goes along, where it goes, and the work itself.
#pragma once
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <atomic>
#include <memory>

// The name is only here and in CMakeLists.txt.
inline constexpr auto appName = "Duxova Liftoff";
// The list with the newest versions, of Duxova and of this app; empty until the first public ISO.
inline constexpr auto releasesUrl = "";
// Where is counted how often this app is used (functions/api/count.js of duxova-website). Empty until that is online: then
// nothing is sent, and the interface does not speak of it.
inline constexpr auto countUrl = "";

class Download;

class Liftoff : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString theme READ theme CONSTANT)                     // only for the pictures
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY changed)
    Q_PROPERTY(bool searching MEMBER m_searching NOTIFY changed)      // for printers, which takes longer than the rest
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY changed)
    Q_PROPERTY(QVariantMap answers READ answers NOTIFY changed)
    Q_PROPERTY(QVariantMap files READ files NOTIFY changed)
    Q_PROPERTY(QString password MEMBER m_password NOTIFY changed)      // of the account
    Q_PROPERTY(QString passphrase MEMBER m_passphrase NOTIFY changed)  // of the disk
    Q_PROPERTY(QStringList off MEMBER m_off NOTIFY changed)           // what stays behind
    Q_PROPERTY(bool plain MEMBER m_plain NOTIFY changed)              // a drive without any answers
    Q_PROPERTY(QString mode MEMBER m_mode NOTIFY changed)             // plain, simple or fine
    Q_PROPERTY(bool counts READ counts CONSTANT)                      // there is something that counts
    Q_PROPERTY(bool counting READ counting WRITE setCounting NOTIFY changed)  // and it may count this computer
    Q_PROPERTY(QVariantList drives MEMBER m_drives NOTIFY drivesChanged)
    Q_PROPERTY(QString drive MEMBER m_drive NOTIFY drivesChanged)     // a device, "image" for a virtual machine, or nothing
    Q_PROPERTY(QVariantList images MEMBER m_images NOTIFY changed)    // ISOs of Duxova on this computer, newest first
    Q_PROPERTY(QString image MEMBER m_image NOTIFY changed)           // the chosen one, or the channel to download
    Q_PROPERTY(QVariantMap releases MEMBER m_releases NOTIFY changed)
    Q_PROPERTY(double fetched MEMBER m_fetched NOTIFY changed)        // how far the download is, -1 without one
    Q_PROPERTY(double fetchSpeed MEMBER m_fetchSpeed NOTIFY changed)  // bytes per second of the download, 0 when it is not known
    Q_PROPERTY(int fetchMinutes MEMBER m_fetchMinutes NOTIFY changed)  // until it is here, as minutes
    Q_PROPERTY(bool metered MEMBER m_metered NOTIFY changed)          // this connection costs money or has a limit
    Q_PROPERTY(QString state MEMBER m_state NOTIFY stateChanged)      // home, preparing, downloading, writing, verifying, done, failed
    Q_PROPERTY(QVariantList bootKeys READ bootKeys CONSTANT)
    Q_PROPERTY(QString code MEMBER m_code NOTIFY stateChanged)        // opens the answers on the drive that is made
    Q_PROPERTY(bool canStart MEMBER m_canStart CONSTANT)              // from the drive, once, without a key
    Q_PROPERTY(QString starting MEMBER m_starting NOTIFY changed)     // "", busy or failed
    Q_PROPERTY(QString driveName MEMBER m_driveName NOTIFY stateChanged)  // of the drive that is made; it is gone from the list once it is ejected
    Q_PROPERTY(double speed MEMBER m_speed NOTIFY stateChanged)       // bytes per second while writing, 0 when it is not known
    Q_PROPERTY(int minutes MEMBER m_minutes NOTIFY stateChanged)      // until this step is over: 0 is less than one, -1 is not known
    Q_PROPERTY(double part MEMBER m_part NOTIFY stateChanged)
    Q_PROPERTY(QString problem MEMBER m_problem NOTIFY stateChanged)
    Q_PROPERTY(QString result MEMBER m_result NOTIFY stateChanged)    // the ISO that was made
    Q_PROPERTY(double resultSize MEMBER m_resultSize NOTIFY stateChanged)
    Q_PROPERTY(bool updated READ updated CONSTANT)                    // this one was opened by the version before it
    Q_PROPERTY(QVariantMap update MEMBER m_update NOTIFY changed)     // of this app: version, state ("", busy, ready or failed) and part; empty without one
    Q_PROPERTY(bool released MEMBER m_released NOTIFY stateChanged)    // the drive that was made can be taken out
    Q_PROPERTY(bool canRestart MEMBER m_canRestart CONSTANT)
    Q_PROPERTY(QString version MEMBER m_version CONSTANT)             // of this app
    Q_PROPERTY(bool tiling READ tiling CONSTANT)                      // the desktop draws an edge around windows itself

public:
    explicit Liftoff(QObject *parent = nullptr);
    ~Liftoff() override;

    QString name() const { return appName; }
    QString theme() const { return qEnvironmentVariable("LIFTOFF_THEME"); }
    QVariantMap facts() const { return m_facts.toVariantMap(); }
    QVariantMap answers() const { return m_answers.toVariantMap(); }
    QVariantMap files() const { return m_files.toVariantMap(); }

    bool counts() const { return !countAddress().isEmpty(); }
    bool counting() const { return m_counting; }
    void setCounting(bool on);
    // Everything that is ever sent. "opened", "made" or "failed".
    Q_INVOKABLE QVariantMap message(const QString &what) const;
    Q_INVOKABLE void opened();  // once a day, and only after somebody could see that it counts

    Q_INVOKABLE void look();
    Q_INVOKABLE void take(const QString &key, bool on);
    Q_INVOKABLE void set(const QString &path, const QVariant &value);  // "user.name"; undefined removes it
    Q_INVOKABLE QUrl address(const QString &file) const { return QUrl::fromLocalFile(file); }
    Q_INVOKABLE void setFile(const QString &key, const QUrl &file);
    Q_INVOKABLE void setNetwork(int index, const QString &key, const QVariant &value);
    Q_INVOKABLE void choose(const QString &drive);
    Q_INVOKABLE void chooseImage(const QString &image);
    Q_INVOKABLE void fetch(const QString &channel);    // download it already, while somebody looks around
    Q_INVOKABLE void stopFetch();
    Q_INVOKABLE void addImage(const QUrl &file);
    Q_INVOKABLE void start(const QUrl &target = {});   // a target only for a virtual machine
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void skipCheck();                      // what was written is not read back; the answers always are
    Q_INVOKABLE void home();
    Q_INVOKABLE void finish();  // home, and the drive can be taken out
    static bool updated();
    Q_INVOKABLE void fetchUpdate();
    bool eventFilter(QObject *watched, QEvent *event) override;  // sees whether somebody did something already
    Q_INVOKABLE void reopen();   // as the new version
    Q_INVOKABLE void startFromDrive();
    Q_INVOKABLE void restart();
    Q_INVOKABLE QString license(const QStringList &files) const;  // the text, out of the app itself
    Q_INVOKABLE QString localeName(const QString &code) const;
    QVariantList bootKeys() const;
    bool tiling() const;
    Q_INVOKABLE void showFile(const QString &path) const;  // in the file manager
    static int calmMinutes(int shown, double seconds);  // what to show next, without going back and forth
    Q_INVOKABLE QString sizeText(double bytes, int decimals = 1) const;
    Q_INVOKABLE QStringList languages() const;
    Q_INVOKABLE QStringList timeZones() const;
    Q_INVOKABLE QString accountName(const QString &name) const;
    Q_INVOKABLE bool goodAccountName(const QString &name) const;

    // The answer file as it is written now. Passwords of networks must be known.
    QJsonObject build(bool image) const;

signals:
    void changed();
    void drivesChanged();
    void stateChanged();

private:
    static QUrl countAddress();
    void count(const QString &what);
    void findDrives();
    void findImages();
    void findReleases();
    void findUpdate(const QJsonObject &newest);
    bool useUpdate();
    void fetchNewest();
    static QString self();
    void foundPrinters(const QJsonArray &found);
    void prepared();
    void go(const QString &state, double part = -1);
    void fail(const QString &code);
    void dropDownload();
    void fetchFailed(const QString &code);
    void withImage(const QString &image);
    void writeDrive(const QString &image);
    void writeImage(const QString &image);
    QString engine() const;
    QStringList engineArguments(const QStringList &arguments, bool administrator) const;
    QString starter() const;

    bool m_searching = false, m_prepared = false;  // prepared: the drive is made as soon as the printers are known
    bool m_looking = true, m_canRestart = false, m_canStart = false, m_plain = false;
    QString m_version = LIFTOFF_VERSION;
    QString m_mode = "simple";
    bool m_counting = true;
    std::atomic<bool> m_cancelled = false;  // also read while copying
    QJsonObject m_facts, m_answers, m_files;
    QJsonArray m_printers;
    QStringList m_off;
    QVariantList m_drives, m_images;
    QString m_drive, m_image, m_state = "home", m_problem, m_result, m_password, m_passphrase, m_target;
    QVariantMap m_releases, m_update, m_updateFile;
    bool m_released = false;
    QString m_driveName, m_made, m_starting, m_code;
    double m_resultSize = 0, m_written = 0;
    double m_part = -1, m_fetched = -1, m_speed = 0, m_fetchSpeed = 0, m_fetchBefore = 0;
    int m_minutes = -1, m_fetchMinutes = -1;
    QElapsedTimer m_measured, m_fetchMeasured;
    bool m_ownUpdate = false, m_touched = false, m_closing = false;  // ownUpdate: nobody asked for the one that is on its way
    bool m_metered = false, m_waiting = false;  // waiting: the drive is made as soon as the download is there
    QTimer m_poll;
    QNetworkAccessManager m_net;
    QProcess *m_writer = nullptr;
    Download *m_download = nullptr, *m_updating = nullptr;
    std::unique_ptr<QTemporaryFile> m_tail;
};
