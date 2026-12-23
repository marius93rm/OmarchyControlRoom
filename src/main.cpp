// Omarchy Control Room — personal live-information dashboard for Omarchy.

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqml.h>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

QString appLanguageFile() {
    const QString directory = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room");
    QDir().mkpath(directory);
    const QString path = directory + QStringLiteral("/language");
    if (!QFile::exists(path)) {
        QSaveFile file(path);
        file.setDirectWriteFallback(false);
        if (file.open(QIODevice::WriteOnly)) {
            file.write("it\n");
            file.commit();
        }
    }
    return path;
}

} // namespace

int main(int argc, char *argv[]) {
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    app.setApplicationName("Omarchy Control Room");
    app.setApplicationVersion("0.1.0");
    app.setOrganizationName("Omarchy");
    app.setDesktopFileName("omarchy-control-room");

    QQuickStyle::setStyle("Material");

    Translator translator(appLanguageFile());
    app.installTranslator(&translator);

    Theme theme;
    const bool previewMode = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT")
                             || qEnvironmentVariableIsSet("OMARCHY_CONTROL_ROOM_PREVIEW");
    Backend backend(previewMode);
    MapBridge mapBridge(&backend);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("mapBridge", &mapBridge);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2) {
            // The offscreen screenshot harness supplies the target geometry;
            // a maximized window would otherwise keep the virtual 800×800 size.
            window->setVisibility(QWindow::Windowed);
            window->resize(size[0].toInt(), size[1].toInt());
        }
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
