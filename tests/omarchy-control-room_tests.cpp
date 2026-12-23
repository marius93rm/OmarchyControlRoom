#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <QtTest>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include "backend.h"
#include "theme.h"
#include "translator.h"

class OmarchyControlRoomTests : public QObject {
    Q_OBJECT

private slots:
    void clocksUseRequestedOrderAndValidTimeZones() {
        Backend backend(true);
        const QVariantList clocks = backend.clocks();
        QCOMPARE(clocks.size(), 10);

        const QStringList expected{
            QStringLiteral("Los Angeles"), QStringLiteral("New York"), QStringLiteral("Londra"),
            QStringLiteral("Parigi"), QStringLiteral("Roma"), QStringLiteral("Berlino"),
            QStringLiteral("Budapest"), QStringLiteral("Bucarest"), QStringLiteral("Mosca"),
            QStringLiteral("Pechino")};
        for (qsizetype index = 0; index < clocks.size(); ++index) {
            const QVariantMap city = clocks.at(index).toMap();
            QCOMPARE(city.value(QStringLiteral("name")).toString(), expected.at(index));
            QVERIFY(QTime::fromString(city.value(QStringLiteral("time")).toString(), QStringLiteral("HH:mm")).isValid());
            QVERIFY(!city.value(QStringLiteral("date")).toString().isEmpty());
            QVERIFY(city.value(QStringLiteral("weatherAvailable")).toBool());
            QVERIFY(city.value(QStringLiteral("cloudCover")).toInt() >= 0);
            QVERIFY(QTime::fromString(city.value(QStringLiteral("sunrise")).toString(), QStringLiteral("HH:mm")).isValid());
            QVERIFY(QTime::fromString(city.value(QStringLiteral("sunset")).toString(), QStringLiteral("HH:mm")).isValid());
        }
    }

    void marketsKeepRequestedOrderAndPreviewOnlyValues() {
        Backend backend(true);
        const QVariantList markets = backend.markets();
        QCOMPARE(markets.size(), 7);
        const QStringList expected{QStringLiteral("BTC"), QStringLiteral("ETH"), QStringLiteral("LTC"),
                                   QStringLiteral("SOL"), QStringLiteral("AAPL"), QStringLiteral("MSFT"),
                                   QStringLiteral("TSLA")};
        for (qsizetype index = 0; index < markets.size(); ++index) {
            const QVariantMap market = markets.at(index).toMap();
            QCOMPARE(market.value(QStringLiteral("id")).toString(), expected.at(index));
            QVERIFY(market.value(QStringLiteral("available")).toBool());
            QVERIFY(market.value(QStringLiteral("sparkline")).toList().size() > 2);
            QCOMPARE(market.value(QStringLiteral("crypto")).toBool(), index < 4);
        }
    }

    void navidromePreviewHasPeriodStatsAndHourlyActivity() {
        Backend backend(true);
        const QVariantMap stats = backend.navidromeStats();
        QCOMPARE(stats.value(QStringLiteral("today")).toLongLong(), 6);
        QCOMPARE(stats.value(QStringLiteral("week")).toLongLong(), 28);
        QCOMPARE(stats.value(QStringLiteral("month")).toLongLong(), 106);
        QCOMPARE(stats.value(QStringLiteral("activity")).toList().size(), 24);
        QCOMPARE(backend.navidromeNowPlaying().size(), 1);
        QVERIFY(backend.navidromePlaybackStatus().contains(QStringLiteral("DEMO")));
    }

    void exampleWebcamsStayDisabledUntilConfigured() {
        Backend backend(true);
        QVERIFY(backend.webcams().isEmpty());
        QVERIFY(backend.webcamsStatus().contains(QStringLiteral("Esempio")));
    }

    void themeReadsOmarchyPaletteAndLightMode() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        QVERIFY(QDir().mkpath(temporary.path() + QStringLiteral("/theme")));
        QFile colors(temporary.path() + QStringLiteral("/theme/colors.toml"));
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("mode = \"light\"\naccent = \"#ff6600\"\nbg = #ffffff\nfg = #111111\n");
        colors.close();

        const Theme::Palette palette = Theme::readThemeColors(colors.fileName());
        QVERIFY(palette.light);
        QCOMPARE(palette.colors.value(QStringLiteral("accent")), QColor(QStringLiteral("#ff6600")));
        QCOMPARE(palette.colors.value(QStringLiteral("background")), QColor(QStringLiteral("#ffffff")));
        QCOMPARE(palette.colors.value(QStringLiteral("foreground")), QColor(QStringLiteral("#111111")));
    }

    void themeReadsAndBoundsOmarchyTextSize() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        const QString path = temporary.path() + QStringLiteral("/shell.toml");
        QFile shell(path);
        QVERIFY(shell.open(QIODevice::WriteOnly));
        shell.write("[font]\nbase-size = 15 # user preference\n");
        shell.close();
        QCOMPARE(Theme::readTextSize(path), 15);
        QVERIFY(shell.open(QIODevice::WriteOnly | QIODevice::Truncate));
        shell.write("[font]\nbase-size = 70\n");
        shell.close();
        QCOMPARE(Theme::readTextSize(path), 32);
    }

    void translationCatalogsMatchQmlSources() {
        QFile englishFile(QStringLiteral(":/i18n/en.json"));
        QFile italianFile(QStringLiteral(":/i18n/it.json"));
        QVERIFY(englishFile.open(QIODevice::ReadOnly));
        QVERIFY(italianFile.open(QIODevice::ReadOnly));
        const QJsonObject english = QJsonDocument::fromJson(englishFile.readAll()).object();
        const QJsonObject italian = QJsonDocument::fromJson(italianFile.readAll()).object();
        const QStringList qmlFiles{QStringLiteral(":/Main.qml"), QStringLiteral(":/PanelFrame.qml"),
                                   QStringLiteral(":/MapPreview.qml"), QStringLiteral(":/ClockStrip.qml"),
                                   QStringLiteral(":/MapLayerButton.qml"), QStringLiteral(":/Sparkline.qml"),
                                   QStringLiteral(":/TvPlayer.qml")};
        const QRegularExpression sourcePattern(QStringLiteral("qsTr\\(\\s*(\"(?:\\\\.|[^\"\\\\])*\")"));
        QSet<QString> sources;
        for (const QString &path : qmlFiles) {
            QFile qml(path);
            QVERIFY2(qml.open(QIODevice::ReadOnly), qPrintable(path));
            const QString text = QString::fromUtf8(qml.readAll());
            auto match = sourcePattern.globalMatch(text);
            while (match.hasNext()) {
                const QString jsonString = QStringLiteral("[%1]").arg(match.next().captured(1));
                sources.insert(QJsonDocument::fromJson(jsonString.toUtf8()).array().first().toString());
            }
        }
        QCOMPARE(english.size(), sources.size());
        QCOMPARE(italian.size(), sources.size());
        for (const QString &source : sources) {
            QVERIFY2(english.contains(source), qPrintable(QStringLiteral("Missing English catalog source: %1").arg(source)));
            QVERIFY2(italian.contains(source), qPrintable(QStringLiteral("Missing Italian catalog source: %1").arg(source)));
        }
    }

    void mainQmlLoadsWithoutWarnings() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        QVERIFY(QDir().mkpath(temporary.path() + QStringLiteral("/theme")));
        QFile colors(temporary.path() + QStringLiteral("/theme/colors.toml"));
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("mode = dark\naccent = \"#ffd60a\"\nbackground = \"#101318\"\nforeground = \"#eef1f4\"\nselection = \"#303842\"\n");
        colors.close();
        QFile language(temporary.path() + QStringLiteral("/language"));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("it\n");
        language.close();

        QQuickStyle::setStyle(QStringLiteral("Material"));
        Theme theme(temporary.path());
        Translator translator(language.fileName());
        Backend backend(false);
        MapBridge mapBridge(&backend);
        QQmlApplicationEngine engine;
        QStringList warningMessages;
        connect(&engine, &QQmlEngine::warnings, this, [&warningMessages](const QList<QQmlError> &warnings) {
            for (const QQmlError &warning : warnings)
                warningMessages.append(warning.toString());
        });
        engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
        engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
        engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
        engine.rootContext()->setContextProperty(QStringLiteral("mapBridge"), &mapBridge);
        engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warningMessages.join(QLatin1Char('\n'))));
        QVERIFY2(warningMessages.isEmpty(), qPrintable(warningMessages.join(QLatin1Char('\n'))));
        QCOMPARE(engine.rootObjects().constFirst()->objectName(), QStringLiteral("controlRoomWindow"));
    }
};

int main(int argc, char *argv[]) {
    qputenv("OMARCHY_CONTROL_ROOM_DISABLE_NETWORK", "1");
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    OmarchyControlRoomTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "omarchy-control-room_tests.moc"
