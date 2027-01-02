#include "liftoff.h"
#include "texts.h"
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#ifdef Q_OS_WIN
#include "on_windows.h"
int liftoffEngine(int argc, char **argv);  // engine/cli.cpp
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    if (const auto code = Windows::task(argc, argv, liftoffEngine))
        return *code;
    Windows::fit();
#endif
    // Qt registers twice with the desktop portal and complains about the second time.
    QLoggingCategory::setFilterRules("qt.qpa.services.warning=false");
    QGuiApplication app(argc, argv);
    app.setApplicationName("duxova-liftoff");
    app.setApplicationDisplayName(appName);
    app.setApplicationVersion(LIFTOFF_VERSION);
    app.setDesktopFileName("com.duxova.Liftoff");
    app.setWindowIcon(QIcon(":/assets/icon.svg"));
    for (const char *font : {":/assets/fonts/GoogleSansFlex.ttf", ":/assets/fonts/Symbols.ttf", ":/assets/fonts/Code.ttf"})
        QFontDatabase::addApplicationFont(font);

    Liftoff liftoff;
    app.installEventFilter(&liftoff);
    Texts texts;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("L", &liftoff);
    engine.rootContext()->setContextProperty("T", &texts);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl("qrc:/qml/Main.qml"));
#ifdef Q_OS_WIN
    if (!engine.rootObjects().isEmpty())
        Windows::frame(qobject_cast<QWindow *>(engine.rootObjects().first()));
#endif

    // duxova-liftoff --picture FILE [PART] [STATE]: for the tests and the documentation.
    const QStringList arguments = app.arguments();
    if (const int at = arguments.indexOf("--picture"); at > 0 && arguments.size() > at + 1 && !engine.rootObjects().isEmpty()) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (const QStringList size = qEnvironmentVariable("LIFTOFF_SIZE").split('x'); size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        QTimer::singleShot(700, window, [=, &liftoff] {
            if (QStringList{"image", "plain-iso"}.contains(arguments.value(at + 2)))
                liftoff.choose("image");
            // A button that is held ("press:X,Y") or only clicked ("click:X,Y").
            if (const QString show = arguments.value(at + 2); show.startsWith("press:") || show.startsWith("click:")) {
                const QPointF point(show.section(':', 1).section(',', 0, 0).toDouble(), show.section(',', 1).toDouble());
                const auto mouse = [window, point](QEvent::Type type, Qt::MouseButtons buttons) { QCoreApplication::postEvent(window, new QMouseEvent(type, point, window->mapToGlobal(point), Qt::LeftButton, buttons, Qt::NoModifier)); };
                mouse(QEvent::MouseButtonPress, Qt::LeftButton);
                if (show.startsWith("click:"))
                    QTimer::singleShot(70, window, [mouse] { mouse(QEvent::MouseButtonRelease, Qt::NoButton); });
            }
            window->setProperty("show", arguments.value(at + 2));
            if (const QString state = arguments.value(at + 3); !state.isEmpty()) {
                const QString name = state.section(':', 0, 0), value = state.section(':', 1);
                if (name == "fetched") {
                    liftoff.setProperty("fetched", value.toDouble());
                    liftoff.setProperty("fetchMinutes", 6);
                    liftoff.setProperty("fetchSpeed", 11.4e6);
                } else if (name.endsWith("full")) {  // the end of a step, and what comes after it
                    const bool over = name == "done-full";
                    liftoff.setProperty("state", over ? "verifying" : "writing");
                    liftoff.setProperty("part", 0.99);
                    QTimer::singleShot(over ? 200 : 700, window, [over, &liftoff] {
                        liftoff.setProperty("state", over ? "done" : "verifying");
                        liftoff.setProperty("part", over ? 1 : 0);
                    });
                } else if (name == "done-iso") {
                    liftoff.setProperty("plain", value == "plain");
                    liftoff.setProperty("result", value == "long" ? "/home/emma/Documenten/Virtuele machines/Besturingssystemen/Proefinstallaties/Duxova-voor-de-nieuwe-laptop-van-Emma.iso" : "/home/emma/Downloads/Duxova-my-computer.iso");
                    liftoff.setProperty("resultSize", 4.21e9);
                    liftoff.setProperty("state", "done");
                } else {
                    liftoff.setProperty("driveName", "SanDisk Ultra Fit");
                    liftoff.setProperty("code", "K7PM4XQD");
                    liftoff.setProperty("state", name);
                    liftoff.setProperty("fetchSpeed", 8.2e6);
                    liftoff.setProperty("fetchMinutes", 11);
                    if (name == "writing") {
                        liftoff.setProperty("speed", 41.3e6);
                        liftoff.setProperty("minutes", 2);
                    }
                    liftoff.setProperty(name == "failed" ? "problem" : "part", name == "failed" ? QVariant(value) : QVariant(value.toDouble()));
                }
            }
        });
        QTimer::singleShot(qEnvironmentVariableIntValue("LIFTOFF_WAIT") ? qEnvironmentVariableIntValue("LIFTOFF_WAIT") : arguments.value(at + 3).startsWith("done") ? 3400 : 2000, window, [=] { QCoreApplication::exit(window->grabWindow().save(arguments[at + 1]) ? 0 : 1); });
    }
    return app.exec();
}
