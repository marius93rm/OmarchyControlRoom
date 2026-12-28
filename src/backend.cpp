#include "backend.h"

#include <QDateTime>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QImageReader>
#include <QTimeZone>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QUuid>
#include <QUrl>
#include <QUrlQuery>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>

namespace {

struct FeedSource { QString name; QUrl url; };

QList<FeedSource> configuredFeeds() {
    const QString path = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room/sources.json");
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error == QJsonParseError::NoError && document.isObject()
            && document.object().value(QStringLiteral("newsRss")).isArray()) {
            const QJsonArray feeds = document.object().value(QStringLiteral("newsRss")).toArray();
            QList<FeedSource> configured;
            for (const QJsonValue &value : feeds) {
                const QJsonObject feed = value.toObject();
                const QString name = feed.value(QStringLiteral("name")).toString().trimmed();
                const QUrl url(feed.value(QStringLiteral("url")).toString().trimmed());
                if (!name.isEmpty() && url.isValid() && url.scheme() == QStringLiteral("https"))
                    configured.append({name, url});
            }
            return configured;
        }
    }
    return {{QStringLiteral("BBC World (test)"), QUrl(QStringLiteral("https://feeds.bbci.co.uk/news/world/rss.xml"))},
            {QStringLiteral("Al Jazeera (test)"), QUrl(QStringLiteral("https://www.aljazeera.com/xml/rss/all.xml"))}};
}

QVariantList parseFeed(const QByteArray &body, const QString &source, const QUrl &feedUrl, bool *validFeed) {
    QXmlStreamReader xml(body);
    QVariantList items;
    bool recognizedRoot = false;
    const auto secureResolvedUrl = [&feedUrl](const QString &candidate) {
        if (candidate.isEmpty()) return QString();
        QUrl url(candidate.trimmed());
        if (url.scheme() == QStringLiteral("http"))
            url.setScheme(QStringLiteral("https"));
        const QUrl resolved = feedUrl.resolved(url);
        return resolved.isValid() && resolved.scheme() == QStringLiteral("https") && !resolved.host().isEmpty()
            ? resolved.toString(QUrl::FullyEncoded) : QString();
    };
    const auto imageFromHtml = [&secureResolvedUrl](const QString &html) {
        static const QRegularExpression imageSource(
            QStringLiteral("<(?:img|source)\\b[^>]*?\\b(?:src|data-src|data-lazy-src|data-original|data-image-src|srcset|data-srcset|data-lazy-srcset)\\s*=\\s*['\\\"]([^'\\\"]+)['\\\"]"),
            QRegularExpression::CaseInsensitiveOption);
        const auto match = imageSource.match(html);
        if (!match.hasMatch()) return QString();
        QString candidate = match.captured(1).trimmed();
        if (candidate.contains(QLatin1Char(',')))
            candidate = candidate.section(QLatin1Char(','), 0, 0).section(QLatin1Char(' '), 0, 0);
        candidate.replace(QStringLiteral("&amp;"), QStringLiteral("&"), Qt::CaseInsensitive);
        candidate.replace(QStringLiteral("&#38;"), QStringLiteral("&"), Qt::CaseInsensitive);
        candidate.replace(QStringLiteral("&#x26;"), QStringLiteral("&"), Qt::CaseInsensitive);
        return secureResolvedUrl(candidate);
    };
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && !recognizedRoot) {
            const QString root = xml.name().toString();
            recognizedRoot = root == QStringLiteral("rss") || root == QStringLiteral("feed")
                || root == QStringLiteral("RDF") || root == QStringLiteral("channel");
        }
        if (!xml.isStartElement() || (xml.name() != QStringLiteral("item") && xml.name() != QStringLiteral("entry")))
            continue;

        QString title, link, published, image;
        while (xml.readNextStartElement()) {
            const QString tag = xml.name().toString();
            const auto attributes = xml.attributes();
            if (tag == QStringLiteral("title")) title = xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            else if (tag == QStringLiteral("link")) {
                const QString href = attributes.value(QStringLiteral("href")).toString();
                const QString relation = attributes.value(QStringLiteral("rel")).toString();
                const QString type = attributes.value(QStringLiteral("type")).toString();
                if (!href.isEmpty()) {
                    if (relation == QStringLiteral("enclosure") && type.startsWith(QStringLiteral("image/"), Qt::CaseInsensitive)) {
                        if (image.isEmpty()) image = href;
                    } else if (relation.isEmpty() || relation == QStringLiteral("alternate")) {
                        if (link.isEmpty() || relation == QStringLiteral("alternate")) link = href;
                    }
                    xml.skipCurrentElement();
                } else {
                    const QString candidate = xml.readElementText().trimmed();
                    if (link.isEmpty() && !candidate.isEmpty()) link = candidate;
                }
            } else if (tag == QStringLiteral("pubDate") || tag == QStringLiteral("published") || tag == QStringLiteral("updated"))
                published = xml.readElementText().trimmed();
            else if ((tag == QStringLiteral("thumbnail") || tag == QStringLiteral("content")
                      || tag == QStringLiteral("enclosure")) && image.isEmpty()) {
                const QString type = attributes.value(QStringLiteral("type")).toString();
                const QString candidate = !attributes.value(QStringLiteral("url")).isEmpty()
                    ? attributes.value(QStringLiteral("url")).toString()
                    : attributes.value(QStringLiteral("href")).toString();
                const QString medium = attributes.value(QStringLiteral("medium")).toString();
                const QString path = feedUrl.resolved(QUrl(candidate)).path().toLower();
                const bool imageExtension = path.endsWith(QStringLiteral(".avif")) || path.endsWith(QStringLiteral(".gif"))
                    || path.endsWith(QStringLiteral(".jpeg")) || path.endsWith(QStringLiteral(".jpg"))
                    || path.endsWith(QStringLiteral(".png")) || path.endsWith(QStringLiteral(".webp"));
                const bool imageType = type.startsWith(QStringLiteral("image/"), Qt::CaseInsensitive)
                    || medium.compare(QStringLiteral("image"), Qt::CaseInsensitive) == 0;
                if (!candidate.isEmpty() && (tag == QStringLiteral("thumbnail") || imageType || imageExtension)) image = candidate;
                if (image.isEmpty() && tag == QStringLiteral("content") && candidate.isEmpty())
                    image = imageFromHtml(xml.readElementText(QXmlStreamReader::IncludeChildElements));
                else
                    xml.skipCurrentElement();
            } else if (tag == QStringLiteral("description") || tag == QStringLiteral("summary")
                       || tag == QStringLiteral("encoded")) {
                const QString html = xml.readElementText(QXmlStreamReader::IncludeChildElements);
                if (image.isEmpty()) image = imageFromHtml(html);
            } else if (tag == QStringLiteral("group")) {
                while (xml.readNextStartElement()) {
                    const QString nestedTag = xml.name().toString();
                    const auto nestedAttributes = xml.attributes();
                    const QString candidate = nestedAttributes.value(QStringLiteral("url")).toString();
                    const QString type = nestedAttributes.value(QStringLiteral("type")).toString();
                    const QString medium = nestedAttributes.value(QStringLiteral("medium")).toString();
                    if (image.isEmpty() && !candidate.isEmpty()
                        && (nestedTag == QStringLiteral("thumbnail") || type.startsWith(QStringLiteral("image/"), Qt::CaseInsensitive)
                            || medium.compare(QStringLiteral("image"), Qt::CaseInsensitive) == 0))
                        image = candidate;
                    xml.skipCurrentElement();
                }
            } else xml.skipCurrentElement();
        }

        const QString secureLink = secureResolvedUrl(link);
        if (title.isEmpty() || secureLink.isEmpty()) continue;
        image = secureResolvedUrl(image);
        const QDateTime date = QDateTime::fromString(published, Qt::RFC2822Date).isValid()
            ? QDateTime::fromString(published, Qt::RFC2822Date)
            : QDateTime::fromString(published, Qt::ISODate);
        const QString when = date.isValid() ? date.toLocalTime().toString(QStringLiteral("d MMM · HH:mm")) : QString();
        items.append(QVariantMap{{QStringLiteral("source"), source}, {QStringLiteral("title"), title},
                                 {QStringLiteral("link"), secureLink}, {QStringLiteral("imageUrl"), image},
                                 {QStringLiteral("time"), when},
                                 {QStringLiteral("published"), date.isValid() ? date.toUTC().toString(Qt::ISODate) : QString()}});
    }
    if (validFeed) *validFeed = recognizedRoot && !xml.hasError();
    return items;
}

} // namespace

namespace {

struct City {
    QString name;
    QString zone;
    double latitude;
    double longitude;
};

const QList<City> cities{
    {QStringLiteral("Los Angeles"), QStringLiteral("America/Los_Angeles"), 34.0522, -118.2437},
    {QStringLiteral("New York"), QStringLiteral("America/New_York"), 40.7128, -74.0060},
    {QStringLiteral("Londra"), QStringLiteral("Europe/London"), 51.5072, -0.1276},
    {QStringLiteral("Parigi"), QStringLiteral("Europe/Paris"), 48.8566, 2.3522},
    {QStringLiteral("Roma"), QStringLiteral("Europe/Rome"), 41.9028, 12.4964},
    {QStringLiteral("Berlino"), QStringLiteral("Europe/Berlin"), 52.5200, 13.4050},
    {QStringLiteral("Budapest"), QStringLiteral("Europe/Budapest"), 47.4979, 19.0402},
    {QStringLiteral("Bucarest"), QStringLiteral("Europe/Bucharest"), 44.4268, 26.1025},
    {QStringLiteral("Mosca"), QStringLiteral("Europe/Moscow"), 55.7558, 37.6173},
    {QStringLiteral("Pechino"), QStringLiteral("Asia/Shanghai"), 39.9042, 116.4074},
};

struct MapCity {
    QString name;
    double latitude;
    double longitude;
};

const QList<MapCity> mapCities{
    {QStringLiteral("BRAȘOV"), 45.6580, 25.6010},
    {QStringLiteral("CODLEA"), 45.6970, 25.4470},
    {QStringLiteral("SĂCELE"), 45.6170, 25.6940},
    {QStringLiteral("SF. GHEORGHE"), 45.8680, 25.7920},
    {QStringLiteral("FĂGĂRAȘ"), 45.8416, 24.9731},
};

struct MarketAsset {
    QString id;
    QString symbol;
    bool crypto;
};

const QList<MarketAsset> marketAssets{
    {QStringLiteral("BTC"), QStringLiteral("BTCEUR"), true},
    {QStringLiteral("ETH"), QStringLiteral("ETHEUR"), true},
    {QStringLiteral("LTC"), QStringLiteral("LTCEUR"), true},
    {QStringLiteral("SOL"), QStringLiteral("SOLEUR"), true},
    {QStringLiteral("AAPL"), QStringLiteral("AAPL"), false},
    {QStringLiteral("MSFT"), QStringLiteral("MSFT"), false},
    {QStringLiteral("TSLA"), QStringLiteral("TSLA"), false},
};

bool readJsonNumber(const QJsonValue &value, double *number) {
    if (!number) return false;
    bool ok = value.isDouble();
    const double parsed = value.isDouble() ? value.toDouble() : value.toString().toDouble(&ok);
    if (!ok || !std::isfinite(parsed)) return false;
    *number = parsed;
    return true;
}

QString formatMarketTimestamp(const QJsonValue &value) {
    if (value.isUndefined() || value.isNull()) return QString();

    QDateTime timestamp;
    if (value.isDouble()) {
        qint64 epoch = static_cast<qint64>(value.toDouble());
        if (epoch > 0) {
            if (epoch < 100'000'000'000LL) epoch *= 1000;
            timestamp = QDateTime::fromMSecsSinceEpoch(epoch, QTimeZone::UTC);
        }
    }

    const QString raw = value.isString() ? value.toString().trimmed() : value.toVariant().toString();
    if (!timestamp.isValid() && !raw.isEmpty()) {
        timestamp = QDateTime::fromString(raw, Qt::ISODateWithMs);
        if (!timestamp.isValid()) timestamp = QDateTime::fromString(raw, Qt::ISODate);
        if (!timestamp.isValid()) {
            const QDate date = QDate::fromString(raw.left(10), Qt::ISODate);
            const QTime time = QTime::fromString(raw.mid(11, 8), QStringLiteral("HH:mm:ss"));
            if (date.isValid() && time.isValid())
                timestamp = QDateTime(date, time, QTimeZone::UTC);
        }
        if (timestamp.isValid()) {
            const bool explicitZone = raw.endsWith(QLatin1Char('Z'), Qt::CaseInsensitive)
                || QRegularExpression(QStringLiteral("[+-]\\d{2}:?\\d{2}$")).match(raw).hasMatch();
            if (!explicitZone)
                timestamp = QDateTime(timestamp.date(), timestamp.time(), QTimeZone::UTC);
        }
    }
    if (!timestamp.isValid()) return raw;

    timestamp = timestamp.toLocalTime();
    return timestamp.date() == QDateTime::currentDateTime().date()
        ? timestamp.toString(QStringLiteral("HH:mm"))
        : timestamp.toString(QStringLiteral("dd/MM HH:mm"));
}

} // namespace

Backend::Backend(bool previewMode, QObject *parent)
    : QObject(parent), m_previewMode(previewMode),
      m_networkEnabled(!qEnvironmentVariableIsSet("OMARCHY_CONTROL_ROOM_DISABLE_NETWORK")) {
    setObjectName(QStringLiteral("backend"));
    for (qsizetype index = 0; index < mapCities.size(); ++index) {
        const MapCity &city = mapCities.at(index);
        m_mapWeatherCities.append(QVariantMap{
            {QStringLiteral("name"), city.name},
            {QStringLiteral("latitude"), city.latitude},
            {QStringLiteral("longitude"), city.longitude},
            {QStringLiteral("temperatureText"), QString()},
            {QStringLiteral("main"), index == 0},
        });
    }
    if (m_previewMode) {
        const QList<int> temperatures{18, 5, 8, 7, 9, 6, 4, 3, 0, 5};
        for (qsizetype index = 0; index < cities.size(); ++index) {
            m_weatherByCity.insert(cities.at(index).name, QVariantMap{
                {QStringLiteral("temperature"), QStringLiteral("%1 °C").arg(temperatures.at(index))},
                {QStringLiteral("cloudCover"), static_cast<int>((index * 19) % 100)},
                {QStringLiteral("precipitation"), index % 3 == 0 ? 0.4 : 0.0},
                {QStringLiteral("weatherCode"), index % 3 == 0 ? 61 : index % 2 == 0 ? 2 : 0},
                {QStringLiteral("sunrise"), QStringLiteral("07:34")},
                {QStringLiteral("sunset"), QStringLiteral("16:41")},
                {QStringLiteral("weatherAvailable"), true},
            });
        }
        const QList<int> localTemperatures{-2, -1, -3, -4, -1};
        m_mapWeatherCities.clear();
        for (qsizetype index = 0; index < mapCities.size(); ++index) {
            const MapCity &city = mapCities.at(index);
            m_mapWeatherCities.append(QVariantMap{
                {QStringLiteral("name"), city.name},
                {QStringLiteral("latitude"), city.latitude},
                {QStringLiteral("longitude"), city.longitude},
                {QStringLiteral("temperatureText"), QStringLiteral("%1°C").arg(localTemperatures.at(index))},
                {QStringLiteral("main"), index == 0},
                {QStringLiteral("weatherAvailable"), true},
            });
        }
        m_weatherStatus = QStringLiteral("Meteo in anteprima");
        m_weatherUpdatedAt = QStringLiteral("anteprima");
        const QList<double> samplePrices{44188.85, 1405.33, 72.61, 118.42, 245.67, 418.23, 319.90};
        const QList<double> sampleChanges{4.43, 3.70, -0.82, 2.15, 0.62, -0.31, 1.24};
        for (qsizetype index = 0; index < marketAssets.size(); ++index) {
            QVariantList points;
            const double base = samplePrices.at(index);
            for (int point = 0; point < 12; ++point)
                points.append(base * (0.91 + point * 0.008 + ((point * 7 + static_cast<int>(index)) % 5) * 0.006));
            m_marketData.insert(marketAssets.at(index).id, QVariantMap{
                {QStringLiteral("price"), samplePrices.at(index)},
                {QStringLiteral("change"), sampleChanges.at(index)},
                {QStringLiteral("sparkline"), points},
                {QStringLiteral("available"), true},
                {QStringLiteral("marketOpen"), index < 4},
                {QStringLiteral("updatedAt"), QStringLiteral("DEMO")},
            });
        }
        m_marketStatus = QStringLiteral("Cripto in anteprima");
        m_stockStatus = QStringLiteral("Azioni e cambio in anteprima");
    }
    refreshClocks();
    auto *clock = new QTimer(this);
    clock->setInterval(1000);
    connect(clock, &QTimer::timeout, this, &Backend::refreshClocks);
    clock->start();
    m_weatherTimer.setInterval(15 * 60 * 1000);
    connect(&m_weatherTimer, &QTimer::timeout, this, &Backend::refreshWeather);
    if (m_networkEnabled && !m_previewMode) {
        refreshWeather();
        m_weatherTimer.start();
    } else if (!m_networkEnabled) {
        m_weatherStatus = QStringLiteral("Meteo offline · rete disabilitata");
    }
    m_newsTimer.setInterval(15 * 60 * 1000);
    connect(&m_newsTimer, &QTimer::timeout, this, &Backend::refreshNews);
    if (m_networkEnabled && !m_previewMode) {
        refreshNews();
        m_newsTimer.start();
    } else if (!m_networkEnabled) {
        m_newsStatus = QStringLiteral("RSS offline · rete disabilitata");
    }

    m_marketTimer.setInterval(15 * 60 * 1000);
    connect(&m_marketTimer, &QTimer::timeout, this, &Backend::refreshMarkets);
    if (m_networkEnabled && !m_previewMode) {
        refreshMarkets();
        m_marketTimer.start();
    } else if (!m_networkEnabled) {
        m_marketStatus = QStringLiteral("Crypto offline · rete disabilitata");
        m_stockStatus = QStringLiteral("Azioni offline · rete disabilitata");
    }

    const QString stateHome = qEnvironmentVariable("XDG_STATE_HOME",
                                                    QDir::homePath() + QStringLiteral("/.local/state"));
    m_codexFile = QDir(stateHome).filePath(QStringLiteral("omarchy/agents/usage/codex.json"));
    m_codexDebounce.setSingleShot(true);
    m_codexDebounce.setInterval(100);
    connect(&m_codexWatcher, &QFileSystemWatcher::fileChanged, this, [this] { m_codexDebounce.start(); });
    connect(&m_codexWatcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_codexDebounce.start(); });
    connect(&m_codexDebounce, &QTimer::timeout, this, &Backend::readCodexRecord);
    connect(&m_codexUpdater, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        m_codexRefreshing = false;
        readCodexRecord();
        if (exitCode != 0 || exitStatus != QProcess::NormalExit) {
            m_codexStale = true;
            m_codexStatus = m_codexUpdatedAt.isEmpty()
                ? QStringLiteral("Aggiornamento Codex non riuscito")
                : QStringLiteral("Aggiornamento non riuscito · ultimo dato %1").arg(m_codexUpdatedAt);
        }
        emit codexChanged();
    });
    connect(&m_codexUpdater, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_codexRefreshing = false;
        readCodexRecord();
        m_codexStale = true;
        m_codexStatus = m_codexUpdatedAt.isEmpty()
            ? QStringLiteral("Comando Omarchy agenti non disponibile")
            : QStringLiteral("Aggiornamento non disponibile · ultimo dato %1").arg(m_codexUpdatedAt);
        emit codexChanged();
    });
    updateCodex(false);

    m_webcamFile = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room/webcams.json");
    m_webcamDebounce.setSingleShot(true);
    m_webcamDebounce.setInterval(100);
    connect(&m_webcamWatcher, &QFileSystemWatcher::fileChanged, this, [this] { m_webcamDebounce.start(); });
    connect(&m_webcamWatcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_webcamDebounce.start(); });
    connect(&m_webcamDebounce, &QTimer::timeout, this, &Backend::refreshWebcams);
    refreshWebcams();

    m_flightsTimer.setInterval(3 * 60 * 1000);
    connect(&m_flightsTimer, &QTimer::timeout, this, &Backend::refreshFlights);
    if (m_networkEnabled && !m_previewMode) {
        refreshFlights();
        m_flightsTimer.start();
    } else if (!m_networkEnabled) {
        m_flightsStatus = QStringLiteral("Voli offline · rete disabilitata");
    }

    readNavidromeConfig();
    if (m_previewMode) {
        QVariantList activity;
        for (int hour = 0; hour < 24; ++hour)
            activity.append(QVariantMap{{QStringLiteral("hour"), QStringLiteral("%1").arg(hour, 2, 10, QLatin1Char('0'))},
                                        {QStringLiteral("count"), (hour * 7 + 3) % 4}});
        m_navidromeStats = QVariantMap{{QStringLiteral("today"), 6}, {QStringLiteral("week"), 28},
                                       {QStringLiteral("month"), 106}, {QStringLiteral("uniqueToday"), 5},
                                       {QStringLiteral("uniqueWeek"), 18}, {QStringLiteral("uniqueMonth"), 54},
                                       {QStringLiteral("activity"), activity}, {QStringLiteral("available"), true}};
        m_navidromeNowPlaying = {QVariantMap{{QStringLiteral("title"), QStringLiteral("Brano dimostrativo")},
                                             {QStringLiteral("artist"), QStringLiteral("Artista")},
                                             {QStringLiteral("album"), QStringLiteral("Album")},
                                             {QStringLiteral("playerName"), QStringLiteral("Telefono, demo")},
                                             {QStringLiteral("minutesAgo"), 1}}};
        m_navidromeHistoryStatus = QStringLiteral("Cronologia in anteprima");
        m_navidromePlaybackStatus = QStringLiteral("Riproduzione in anteprima");
        m_navidromeHistoryStale = false;
        m_navidromePlaybackStale = false;
        m_navidromeHistoryUpdatedAt = QStringLiteral("anteprima");
        m_navidromePlaybackUpdatedAt = QStringLiteral("anteprima");
    } else {
        m_navidromeHistoryTimer.setInterval(15 * 60 * 1000);
        connect(&m_navidromeHistoryTimer, &QTimer::timeout, this, &Backend::refreshNavidromeHistory);
        refreshNavidromeHistory();
        m_navidromeHistoryTimer.start();
        if (m_networkEnabled) {
            m_navidromePlaybackTimer.setInterval(30 * 1000);
            connect(&m_navidromePlaybackTimer, &QTimer::timeout, this, &Backend::refreshNavidromePlayback);
            refreshNavidromePlayback();
            m_navidromePlaybackTimer.start();
        } else {
            m_navidromePlaybackStatus = QStringLiteral("Riproduzione offline · rete disabilitata");
        }
    }
}

void Backend::toggleAudio() {
    m_audioMuted = !m_audioMuted;
    emit audioMutedChanged();
}

void Backend::refreshClocks() {
    const QDateTime utc = QDateTime::currentDateTimeUtc();
    QVariantList next;
    next.reserve(cities.size());
    for (const City &city : cities) {
        const QTimeZone tz(city.zone.toUtf8());
        const QDateTime local = tz.isValid() ? utc.toTimeZone(tz) : utc;
        const QVariantMap weather = m_weatherByCity.value(city.name);
        next.append(QVariantMap{
            {QStringLiteral("name"), city.name},
            {QStringLiteral("time"), local.toString(QStringLiteral("HH:mm"))},
            {QStringLiteral("date"), local.toString(QStringLiteral("ddd d MMM"))},
            {QStringLiteral("temperature"), weather.value(QStringLiteral("temperature"), QStringLiteral("— °C"))},
            {QStringLiteral("cloudCover"), weather.value(QStringLiteral("cloudCover"), -1)},
            {QStringLiteral("precipitation"), weather.value(QStringLiteral("precipitation"), -1.0)},
            {QStringLiteral("weatherCode"), weather.value(QStringLiteral("weatherCode"), -1)},
            {QStringLiteral("sunrise"), weather.value(QStringLiteral("sunrise"), QStringLiteral("--:--"))},
            {QStringLiteral("sunset"), weather.value(QStringLiteral("sunset"), QStringLiteral("--:--"))},
            {QStringLiteral("weatherAvailable"), weather.value(QStringLiteral("weatherAvailable"), false)},
        });
    }
    if (next != m_clocks) {
        m_clocks = next;
        emit clocksChanged();
    }
}

void Backend::refreshWeather() {
    if (!m_networkEnabled || m_previewMode) return;

    QList<QPair<double, double>> mapGrid;
    for (int row = 0; row < 7; ++row)
        for (int column = 0; column < 7; ++column)
            mapGrid.append({45.40 + row * 0.085, 25.15 + column * 0.12});

    QStringList latitudes;
    QStringList longitudes;
    for (const City &city : cities) {
        latitudes.append(QString::number(city.latitude, 'f', 4));
        longitudes.append(QString::number(city.longitude, 'f', 4));
    }
    for (const MapCity &city : mapCities) {
        latitudes.append(QString::number(city.latitude, 'f', 4));
        longitudes.append(QString::number(city.longitude, 'f', 4));
    }
    for (const auto &[latitude, longitude] : mapGrid) {
        latitudes.append(QString::number(latitude, 'f', 4));
        longitudes.append(QString::number(longitude, 'f', 4));
    }
    QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("latitude"), latitudes.join(QLatin1Char(',')));
    query.addQueryItem(QStringLiteral("longitude"), longitudes.join(QLatin1Char(',')));
    query.addQueryItem(QStringLiteral("current"), QStringLiteral("temperature_2m,cloud_cover,precipitation,weather_code"));
    query.addQueryItem(QStringLiteral("hourly"), QStringLiteral("cloud_cover,precipitation"));
    query.addQueryItem(QStringLiteral("past_hours"), QStringLiteral("6"));
    query.addQueryItem(QStringLiteral("forecast_hours"), QStringLiteral("8"));
    query.addQueryItem(QStringLiteral("daily"), QStringLiteral("sunrise,sunset"));
    query.addQueryItem(QStringLiteral("forecast_days"), QStringLiteral("1"));
    query.addQueryItem(QStringLiteral("timezone"), QStringLiteral("auto"));
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, mapGrid] {
        if (reply->error() != QNetworkReply::NoError) {
            const QString updated = m_weatherUpdatedAt.isEmpty()
                ? QStringLiteral(" · nessun dato recente")
                : QStringLiteral(" · ultimo dato %1").arg(m_weatherUpdatedAt);
            m_weatherStatus = QStringLiteral("Meteo non disponibile%1").arg(updated);
            reply->deleteLater();
            emit clocksChanged();
            emit weatherGridChanged();
            return;
        }

        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &error);
        if (error.error != QJsonParseError::NoError) {
            m_weatherStatus = QStringLiteral("Risposta meteo non valida");
            reply->deleteLater();
            emit clocksChanged();
            emit weatherGridChanged();
            return;
        }
        const QJsonArray locations = document.isArray() ? document.array() : QJsonArray{document.object()};
        QHash<QString, QVariantMap> next;
        const qsizetype count = qMin(locations.size(), cities.size());
        for (qsizetype index = 0; index < count; ++index) {
            const QJsonObject location = locations.at(index).toObject();
            const QJsonObject current = location.value(QStringLiteral("current")).toObject();
            const QJsonObject daily = location.value(QStringLiteral("daily")).toObject();
            const QJsonArray sunrise = daily.value(QStringLiteral("sunrise")).toArray();
            const QJsonArray sunset = daily.value(QStringLiteral("sunset")).toArray();
            if (!current.value(QStringLiteral("temperature_2m")).isDouble()) continue;
            const auto timeOnly = [](const QString &value) {
                const int separator = value.indexOf(QLatin1Char('T'));
                return separator >= 0 ? value.mid(separator + 1, 5) : QStringLiteral("--:--");
            };
            next.insert(cities.at(index).name, QVariantMap{
                {QStringLiteral("temperature"), QStringLiteral("%1 °C").arg(qRound(current.value(QStringLiteral("temperature_2m")).toDouble()))},
                {QStringLiteral("cloudCover"), current.value(QStringLiteral("cloud_cover")).toInt(-1)},
                {QStringLiteral("precipitation"), current.value(QStringLiteral("precipitation")).toDouble(-1.0)},
                {QStringLiteral("weatherCode"), current.value(QStringLiteral("weather_code")).toInt(-1)},
                {QStringLiteral("sunrise"), sunrise.isEmpty() ? QStringLiteral("--:--") : timeOnly(sunrise.first().toString())},
                {QStringLiteral("sunset"), sunset.isEmpty() ? QStringLiteral("--:--") : timeOnly(sunset.first().toString())},
                {QStringLiteral("weatherAvailable"), true},
            });
        }

        QVariantList mapWeatherCities = m_mapWeatherCities;
        qsizetype localCityCount = 0;
        const qsizetype localOffset = cities.size();
        for (qsizetype index = 0; index < mapCities.size() && localOffset + index < locations.size(); ++index) {
            const MapCity &city = mapCities.at(index);
            const QJsonObject current = locations.at(localOffset + index).toObject()
                .value(QStringLiteral("current")).toObject();
            QVariantMap item{
                {QStringLiteral("name"), city.name},
                {QStringLiteral("latitude"), city.latitude},
                {QStringLiteral("longitude"), city.longitude},
                {QStringLiteral("temperatureText"), QString()},
                {QStringLiteral("main"), index == 0},
                {QStringLiteral("weatherAvailable"), false},
            };
            if (current.value(QStringLiteral("temperature_2m")).isDouble()) {
                item.insert(QStringLiteral("temperatureText"),
                            QStringLiteral("%1°C").arg(qRound(current.value(QStringLiteral("temperature_2m")).toDouble())));
                item.insert(QStringLiteral("weatherAvailable"), true);
                ++localCityCount;
            }
            mapWeatherCities[index] = item;
        }

        QVariantList weatherTimes;
        QVariantList weatherGrid;
        const qsizetype gridOffset = cities.size() + mapCities.size();
        if (locations.size() > gridOffset) {
            const QJsonArray times = locations.at(gridOffset).toObject().value(QStringLiteral("hourly")).toObject()
                .value(QStringLiteral("time")).toArray();
            const QDateTime now = QDateTime::currentDateTime().toTimeZone(QTimeZone("Europe/Bucharest"));
            for (const QJsonValue &value : times) {
                QDateTime frameTime = QDateTime::fromString(value.toString(), QStringLiteral("yyyy-MM-dd'T'HH:mm"));
                frameTime.setTimeZone(QTimeZone("Europe/Bucharest"));
                const int offsetHours = qRound(now.secsTo(frameTime) / 3600.0);
                const QString label = offsetHours == 0 ? QStringLiteral("MODELLO ORA")
                    : offsetHours < 0 ? QStringLiteral("MODELLO %1 h").arg(offsetHours)
                                      : QStringLiteral("PREVISIONE +%1 h").arg(offsetHours);
                weatherTimes.append(QVariantMap{{QStringLiteral("time"), value.toString()},
                                                {QStringLiteral("offsetHours"), offsetHours},
                                                {QStringLiteral("label"), label}});
            }
        }
        for (qsizetype point = 0; point < mapGrid.size() && gridOffset + point < locations.size(); ++point) {
            const QJsonObject hourly = locations.at(gridOffset + point).toObject().value(QStringLiteral("hourly")).toObject();
            const QJsonArray clouds = hourly.value(QStringLiteral("cloud_cover")).toArray();
            const QJsonArray precipitation = hourly.value(QStringLiteral("precipitation")).toArray();
            QVariantList cloudValues;
            QVariantList precipitationValues;
            const qsizetype frames = qMin(clouds.size(), precipitation.size());
            for (qsizetype frame = 0; frame < frames; ++frame) {
                cloudValues.append(clouds.at(frame).toInt(-1));
                precipitationValues.append(precipitation.at(frame).toDouble(-1.0));
            }
            if (cloudValues.isEmpty()) continue;
            weatherGrid.append(QVariantMap{
                {QStringLiteral("latitude"), mapGrid.at(point).first},
                {QStringLiteral("longitude"), mapGrid.at(point).second},
                {QStringLiteral("cloud"), cloudValues},
                {QStringLiteral("precipitation"), precipitationValues},
            });
        }
        if (!weatherTimes.isEmpty()) m_weatherTimes = weatherTimes;
        if (!weatherGrid.isEmpty()) m_weatherGrid = weatherGrid;
        m_mapWeatherCities = mapWeatherCities;
        if (!next.isEmpty()) m_weatherByCity = next;
        if (localCityCount > 0 || !weatherGrid.isEmpty()) {
            m_weatherUpdatedAt = QDateTime::currentDateTime().toTimeZone(QTimeZone("Europe/Bucharest"))
                                     .toString(QStringLiteral("HH:mm"));
        }
        const bool complete = next.size() == cities.size() && localCityCount == mapCities.size()
            && weatherGrid.size() == mapGrid.size() && !weatherTimes.isEmpty();
        if (complete) {
            m_weatherStatus = QStringLiteral("Meteo aggiornato · %1").arg(m_weatherUpdatedAt);
        } else {
            m_weatherStatus = QStringLiteral("Meteo parziale · %1/10 città · locali %2/5 · griglia %3/49 · %4")
                .arg(next.size()).arg(localCityCount).arg(weatherGrid.size())
                .arg(m_weatherUpdatedAt.isEmpty() ? QStringLiteral("nessun dato recente") : m_weatherUpdatedAt);
        }
        reply->deleteLater();
        refreshClocks();
        emit clocksChanged();
        emit weatherGridChanged();
    });
}

QVariantList Backend::markets() const {
    QVariantList result;
    result.reserve(marketAssets.size());
    for (const MarketAsset &asset : marketAssets) {
        QVariantMap item = m_marketData.value(asset.id);
        item.insert(QStringLiteral("id"), asset.id);
        item.insert(QStringLiteral("symbol"), asset.symbol);
        item.insert(QStringLiteral("crypto"), asset.crypto);
        if (!item.contains(QStringLiteral("price"))) item.insert(QStringLiteral("price"), -1.0);
        if (!item.contains(QStringLiteral("change"))) item.insert(QStringLiteral("change"), -1000.0);
        if (!item.contains(QStringLiteral("sparkline"))) item.insert(QStringLiteral("sparkline"), QVariantList{});
        if (!item.contains(QStringLiteral("available"))) item.insert(QStringLiteral("available"), false);
        if (!item.contains(QStringLiteral("marketOpen"))) item.insert(QStringLiteral("marketOpen"), false);
        if (!item.contains(QStringLiteral("marketOpenAvailable"))) item.insert(QStringLiteral("marketOpenAvailable"), false);
        const bool stale = !item.value(QStringLiteral("available")).toBool()
            || item.value(QStringLiteral("priceStale")).toBool()
            || item.value(QStringLiteral("fxStale")).toBool()
            || item.value(QStringLiteral("sparklineStale")).toBool();
        item.insert(QStringLiteral("stale"), stale);
        result.append(item);
    }
    return result;
}

void Backend::refreshMarkets() {
    if (!m_networkEnabled || m_previewMode || m_cryptoPending > 0 || m_stockPending > 0) return;

    m_cryptoPending = 5;
    m_cryptoHadError = false;
    m_cryptoPricesUpdated.clear();
    m_cryptoSparklinesUpdated.clear();
    m_marketStatus = QStringLiteral("Aggiornamento crypto…");
    emit marketsChanged();

    auto requestFor = [](const QUrl &url) {
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
        request.setTransferTimeout(15000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        return request;
    };

    QJsonArray symbols;
    for (const MarketAsset &asset : marketAssets)
        if (asset.crypto) symbols.append(asset.symbol);
    QUrl tickerUrl(QStringLiteral("https://data-api.binance.vision/api/v3/ticker/24hr"));
    QUrlQuery tickerQuery;
    tickerQuery.addQueryItem(QStringLiteral("symbols"), QString::fromUtf8(QJsonDocument(symbols).toJson(QJsonDocument::Compact)));
    tickerUrl.setQuery(tickerQuery);
    QNetworkReply *ticker = m_network.get(requestFor(tickerUrl));
    connect(ticker, &QNetworkReply::finished, this, [this, ticker] {
        bool success = ticker->error() == QNetworkReply::NoError;
        QSet<QString> updatedSymbols;
        if (success) {
            const QJsonDocument document = QJsonDocument::fromJson(ticker->readAll());
            success = document.isArray();
            if (success) {
                for (const QJsonValue &value : document.array()) {
                    const QJsonObject row = value.toObject();
                    const QString symbol = row.value(QStringLiteral("symbol")).toString();
                    const auto asset = std::find_if(marketAssets.cbegin(), marketAssets.cend(), [&symbol](const MarketAsset &candidate) {
                        return candidate.crypto && candidate.symbol == symbol;
                    });
                    if (asset == marketAssets.cend()) continue;
                    double price = 0.0, change = 0.0;
                    if (!readJsonNumber(row.value(QStringLiteral("lastPrice")), &price)
                        || !readJsonNumber(row.value(QStringLiteral("priceChangePercent")), &change)) continue;
                    QVariantMap item = m_marketData.value(asset->id);
                    item.insert(QStringLiteral("price"), price);
                    item.insert(QStringLiteral("change"), change);
                    item.insert(QStringLiteral("available"), true);
                    const qint64 closeTime = static_cast<qint64>(row.value(QStringLiteral("closeTime")).toDouble());
                    item.insert(QStringLiteral("updatedAt"), QDateTime::fromMSecsSinceEpoch(closeTime, QTimeZone::UTC)
                        .toLocalTime().toString(QStringLiteral("dd/MM HH:mm")));
                    m_marketData.insert(asset->id, item);
                    updatedSymbols.insert(asset->id);
                }
                success = updatedSymbols.size() == 4;
                m_cryptoPricesUpdated = updatedSymbols;
            }
        }
        for (const MarketAsset &asset : marketAssets) {
            if (!asset.crypto) continue;
            QVariantMap item = m_marketData.value(asset.id);
            item.insert(QStringLiteral("priceStale"), !updatedSymbols.contains(asset.id));
            m_marketData.insert(asset.id, item);
        }
        ticker->deleteLater();
        finishCryptoRequest(success);
    });

    for (const MarketAsset &asset : marketAssets) {
        if (!asset.crypto) continue;
        QUrl chartUrl(QStringLiteral("https://data-api.binance.vision/api/v3/klines"));
        QUrlQuery chartQuery;
        chartQuery.addQueryItem(QStringLiteral("symbol"), asset.symbol);
        chartQuery.addQueryItem(QStringLiteral("interval"), QStringLiteral("1h"));
        chartQuery.addQueryItem(QStringLiteral("limit"), QStringLiteral("24"));
        chartUrl.setQuery(chartQuery);
        QNetworkReply *chart = m_network.get(requestFor(chartUrl));
        connect(chart, &QNetworkReply::finished, this, [this, chart, asset] {
            bool success = chart->error() == QNetworkReply::NoError;
            QVariantList points;
            if (success) {
                const QJsonDocument document = QJsonDocument::fromJson(chart->readAll());
                success = document.isArray();
                if (success) {
                    for (const QJsonValue &rowValue : document.array()) {
                        const QJsonArray row = rowValue.toArray();
                        if (row.size() < 5) continue;
                        double close = 0.0;
                        if (readJsonNumber(row.at(4), &close)) points.append(close);
                    }
                    success = points.size() > 2;
                }
            }
            if (success) {
                QVariantMap item = m_marketData.value(asset.id);
                item.insert(QStringLiteral("sparkline"), points);
                item.insert(QStringLiteral("sparklineStale"), false);
                m_marketData.insert(asset.id, item);
                m_cryptoSparklinesUpdated.insert(asset.id);
            } else {
                QVariantMap item = m_marketData.value(asset.id);
                item.insert(QStringLiteral("sparklineStale"), true);
                m_marketData.insert(asset.id, item);
            }
            chart->deleteLater();
            finishCryptoRequest(success);
        });
    }

    const QString configPath = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room/sources.json");
    QFile config(configPath);
    m_twelveDataApiKey.clear();
    if (config.open(QIODevice::ReadOnly))
        m_twelveDataApiKey = QJsonDocument::fromJson(config.readAll()).object()
            .value(QStringLiteral("markets")).toObject()
            .value(QStringLiteral("twelveDataApiKey")).toString().trimmed();

    if (m_twelveDataApiKey.isEmpty()) {
        m_stockStatus = QStringLiteral("Azioni: API key Twelve Data da configurare");
        for (const MarketAsset &asset : marketAssets) {
            if (asset.crypto) continue;
            QVariantMap item = m_marketData.value(asset.id);
            item.insert(QStringLiteral("priceStale"), true);
            item.insert(QStringLiteral("fxStale"), true);
            item.insert(QStringLiteral("fxAvailable"), m_usdToEur > 0.0);
            item.insert(QStringLiteral("sparklineStale"), true);
            m_marketData.insert(asset.id, item);
        }
        publishMarketState();
        return;
    }

    m_stockPending = 7;
    m_stockHadError = false;
    m_stockQuotesUpdated.clear();
    m_stockSparklinesUpdated.clear();
    m_usdToEurUpdatedThisCycle = false;
    m_stockPricesUsd.clear();
    m_stockChanges.clear();
    m_stockSparklinesUsd.clear();
    m_stockMarketOpen.clear();
    m_stockQuoteTimes.clear();
    m_stockStatus = QStringLiteral("Aggiornamento azioni…");
    publishMarketState();

    const QStringList stocks{QStringLiteral("AAPL"), QStringLiteral("MSFT"), QStringLiteral("TSLA")};
    for (const QString &stock : stocks) {
        QUrl quoteUrl(QStringLiteral("https://api.twelvedata.com/quote"));
        QUrlQuery quoteQuery;
        quoteQuery.addQueryItem(QStringLiteral("symbol"), stock);
        quoteQuery.addQueryItem(QStringLiteral("apikey"), m_twelveDataApiKey);
        quoteQuery.addQueryItem(QStringLiteral("prepost"), QStringLiteral("false"));
        quoteQuery.addQueryItem(QStringLiteral("timezone"), QStringLiteral("UTC"));
        quoteUrl.setQuery(quoteQuery);
        QNetworkReply *quoteReply = m_network.get(requestFor(quoteUrl));
        connect(quoteReply, &QNetworkReply::finished, this, [this, quoteReply, stock] {
            bool success = quoteReply->error() == QNetworkReply::NoError;
            if (success) {
                const QJsonObject quote = QJsonDocument::fromJson(quoteReply->readAll()).object();
                double price = 0.0, change = 0.0;
                const bool priceOk = readJsonNumber(quote.value(QStringLiteral("close")), &price);
                const bool changeOk = readJsonNumber(quote.value(QStringLiteral("percent_change")), &change);
                success = quote.value(QStringLiteral("status")).toString() != QStringLiteral("error") && priceOk && changeOk;
                if (success) {
                    m_stockPricesUsd.insert(stock, price);
                    m_stockChanges.insert(stock, change);
                    const QJsonValue updateTime = !quote.value(QStringLiteral("last_update_at")).isUndefined()
                        ? quote.value(QStringLiteral("last_update_at"))
                        : !quote.value(QStringLiteral("timestamp")).isUndefined()
                            ? quote.value(QStringLiteral("timestamp")) : quote.value(QStringLiteral("datetime"));
                    m_stockQuoteTimes.insert(stock, formatMarketTimestamp(updateTime));
                    m_stockQuotesUpdated.insert(stock);
                    if (quote.value(QStringLiteral("is_market_open")).isBool()) {
                        m_stockMarketOpen.insert(stock, quote.value(QStringLiteral("is_market_open")).toBool());
                    }
                }
            }
            quoteReply->deleteLater();
            finishStockRequest(success);
        });

        QUrl seriesUrl(QStringLiteral("https://api.twelvedata.com/time_series"));
        QUrlQuery seriesQuery;
        seriesQuery.addQueryItem(QStringLiteral("symbol"), stock);
        seriesQuery.addQueryItem(QStringLiteral("interval"), QStringLiteral("1h"));
        seriesQuery.addQueryItem(QStringLiteral("outputsize"), QStringLiteral("8"));
        seriesQuery.addQueryItem(QStringLiteral("timezone"), QStringLiteral("America/New_York"));
        seriesQuery.addQueryItem(QStringLiteral("apikey"), m_twelveDataApiKey);
        seriesUrl.setQuery(seriesQuery);
        QNetworkReply *seriesReply = m_network.get(requestFor(seriesUrl));
        connect(seriesReply, &QNetworkReply::finished, this, [this, seriesReply, stock] {
            bool success = seriesReply->error() == QNetworkReply::NoError;
            QVariantList points;
            if (success) {
                const QJsonObject root = QJsonDocument::fromJson(seriesReply->readAll()).object();
                success = root.value(QStringLiteral("status")).toString() != QStringLiteral("error");
                for (const QJsonValue &value : root.value(QStringLiteral("values")).toArray()) {
                    double close = 0.0;
                    if (readJsonNumber(value.toObject().value(QStringLiteral("close")), &close)) points.append(close);
                }
                std::reverse(points.begin(), points.end());
                success = success && points.size() > 2;
            }
            if (success) {
                m_stockSparklinesUsd.insert(stock, points);
                m_stockSparklinesUpdated.insert(stock);
            }
            seriesReply->deleteLater();
            finishStockRequest(success);
        });
    }

    QUrl exchangeUrl(QStringLiteral("https://api.twelvedata.com/exchange_rate"));
    QUrlQuery exchangeQuery;
    exchangeQuery.addQueryItem(QStringLiteral("symbol"), QStringLiteral("USD/EUR"));
    exchangeQuery.addQueryItem(QStringLiteral("apikey"), m_twelveDataApiKey);
    exchangeQuery.addQueryItem(QStringLiteral("timezone"), QStringLiteral("UTC"));
    exchangeUrl.setQuery(exchangeQuery);
    QNetworkReply *exchangeReply = m_network.get(requestFor(exchangeUrl));
    connect(exchangeReply, &QNetworkReply::finished, this, [this, exchangeReply] {
        bool success = exchangeReply->error() == QNetworkReply::NoError;
        if (success) {
            const QJsonObject data = QJsonDocument::fromJson(exchangeReply->readAll()).object();
            double rate = 0.0;
            success = readJsonNumber(data.value(QStringLiteral("rate")), &rate) && rate > 0.0;
            if (success) {
                m_usdToEur = rate;
                m_usdToEurUpdatedAt = formatMarketTimestamp(data.value(QStringLiteral("timestamp")));
                m_usdToEurUpdatedThisCycle = true;
            }
        }
        exchangeReply->deleteLater();
        finishStockRequest(success);
    });
}

void Backend::finishCryptoRequest(bool success) {
    if (!success) m_cryptoHadError = true;
    if (m_cryptoPending > 0) --m_cryptoPending;
    if (m_cryptoPending == 0) {
        const int priceCount = m_cryptoPricesUpdated.size();
        const int chartCount = m_cryptoSparklinesUpdated.size();
        const QString checkTime = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        m_marketStatus = m_cryptoHadError || priceCount != 4 || chartCount != 4
            ? QStringLiteral("Crypto parziali · %1/4 prezzi · %2/4 grafici · controllo %3")
                .arg(priceCount).arg(chartCount).arg(checkTime)
            : QStringLiteral("Crypto aggiornate · controllo %1").arg(checkTime);
    }
    publishMarketState();
}

void Backend::finishStockRequest(bool success) {
    if (!success) m_stockHadError = true;
    if (m_stockPending > 0) --m_stockPending;
    if (m_stockPending == 0) {
        const int freshQuotes = m_stockQuotesUpdated.size();
        for (const QString &stock : {QStringLiteral("AAPL"), QStringLiteral("MSFT"), QStringLiteral("TSLA")}) {
            QVariantMap item = m_marketData.value(stock);
            const bool quoteFresh = m_stockQuotesUpdated.contains(stock);
            const bool hasRate = m_usdToEur > 0.0;
            if (quoteFresh && hasRate) {
                item.insert(QStringLiteral("price"), m_stockPricesUsd.value(stock) * m_usdToEur);
                item.insert(QStringLiteral("change"), m_stockChanges.value(stock, -1000.0));
                item.insert(QStringLiteral("available"), true);
                item.insert(QStringLiteral("marketOpen"), m_stockMarketOpen.value(stock, false));
                item.insert(QStringLiteral("marketOpenAvailable"), m_stockMarketOpen.contains(stock));
                item.insert(QStringLiteral("updatedAt"), m_stockQuoteTimes.value(stock));
            }
            item.insert(QStringLiteral("priceStale"), !quoteFresh);
            item.insert(QStringLiteral("fxStale"), !m_usdToEurUpdatedThisCycle);
            item.insert(QStringLiteral("fxAvailable"), hasRate);
            item.insert(QStringLiteral("fxUpdatedAt"), m_usdToEurUpdatedAt);
            QVariantList points;
            if (hasRate) {
                for (const QVariant &point : m_stockSparklinesUsd.value(stock))
                    points.append(point.toDouble() * m_usdToEur);
            }
            if (!points.isEmpty()) item.insert(QStringLiteral("sparkline"), points);
            item.insert(QStringLiteral("sparklineStale"), !m_stockSparklinesUpdated.contains(stock));
            m_marketData.insert(stock, item);
        }
        const QString session = m_stockMarketOpen.contains(QStringLiteral("AAPL"))
            ? (m_stockMarketOpen.value(QStringLiteral("AAPL")) ? QStringLiteral(" · Nasdaq aperto") : QStringLiteral(" · Nasdaq chiuso"))
            : QStringLiteral(" · seduta N/D");
        const int freshCharts = m_stockSparklinesUpdated.size();
        const QString fxState = m_usdToEur <= 0.0 ? QStringLiteral(" · USD/EUR N/D")
            : QStringLiteral(" · USD/EUR %1%2")
                .arg(m_usdToEurUpdatedAt.isEmpty() ? QStringLiteral("ora N/D") : m_usdToEurUpdatedAt,
                     m_usdToEurUpdatedThisCycle ? QString() : QStringLiteral(" · precedente"));
        const QString checkTime = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        m_stockStatus = m_stockHadError || freshQuotes != 3 || freshCharts != 3 || !m_usdToEurUpdatedThisCycle
            ? QStringLiteral("Azioni parziali · %1/3 quote · %2/3 grafici · controllo %3%4%5")
                .arg(freshQuotes).arg(freshCharts).arg(checkTime, session, fxState)
            : QStringLiteral("Azioni aggiornate · controllo %1%2%3").arg(checkTime, session, fxState);
    }
    publishMarketState();
}

void Backend::publishMarketState() {
    emit marketsChanged();
}

void Backend::readNavidromeConfig() {
    const QString configPath = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room/sources.json");
    QFile config(configPath);
    QJsonObject settings;
    if (config.open(QIODevice::ReadOnly))
        settings = QJsonDocument::fromJson(config.readAll()).object().value(QStringLiteral("navidrome")).toObject();

    const QString configuredBase = settings.value(QStringLiteral("baseUrl")).toString().trimmed();
    const QUrl base(configuredBase);
    const QHostAddress hostAddress(base.host());
    const bool loopbackHost = base.host().compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0
        || (!hostAddress.isNull() && hostAddress.isLoopback());
    if (base.isValid() && ((base.scheme() == QStringLiteral("http") && loopbackHost)
                           || base.scheme() == QStringLiteral("https")))
        m_navidromeBaseUrl = base.toString(QUrl::StripTrailingSlash);
    m_navidromeUsername = settings.value(QStringLiteral("username")).toString().trimmed();
    m_navidromePassword = settings.value(QStringLiteral("password")).toString();
    m_navidromeApiKey = settings.value(QStringLiteral("apiKey")).toString().trimmed();
    m_navidromeDatabasePath = settings.value(QStringLiteral("databasePath")).toString().trimmed();
    if (m_navidromeDatabasePath.isEmpty())
        m_navidromeDatabasePath = QDir::homePath() + QStringLiteral("/LibreriaMusica/data/navidrome/navidrome.db");
    else if (m_navidromeDatabasePath.startsWith(QStringLiteral("~/")))
        m_navidromeDatabasePath = QDir::homePath() + m_navidromeDatabasePath.mid(1);
}

void Backend::refreshNavidromeHistory() {
    if (m_previewMode) return;
    readNavidromeConfig();
    if (!QFileInfo::exists(m_navidromeDatabasePath)) {
        m_navidromeHistoryStale = true;
        m_navidromeHistoryStatus = QStringLiteral("Database Navidrome non disponibile%1")
            .arg(m_navidromeHistoryUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_navidromeHistoryUpdatedAt));
        emit navidromeChanged();
        return;
    }

    const QString connection = QStringLiteral("control-room-navidrome-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QVariantMap stats;
    bool success = false;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(m_navidromeDatabasePath);
        database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (database.open()) {
            QSqlQuery query(database);
            query.exec(QStringLiteral("PRAGMA query_only=ON"));
            const qint64 now = QDateTime::currentDateTimeUtc().toSecsSinceEpoch();
            const qint64 today = QDateTime::currentDateTime().date().startOfDay().toSecsSinceEpoch();
            const auto countsSince = [&query](qint64 start) -> QPair<qlonglong, qlonglong> {
                if (!query.prepare(QStringLiteral("SELECT COUNT(*), COUNT(DISTINCT media_file_id) FROM scrobbles WHERE submission_time >= ?")))
                    return {-1, -1};
                query.addBindValue(start);
                if (!query.exec() || !query.next()) return {-1, -1};
                return {query.value(0).toLongLong(), query.value(1).toLongLong()};
            };
            const auto todayCounts = countsSince(today);
            const auto weekCounts = countsSince(now - 7 * 24 * 60 * 60);
            const auto monthCounts = countsSince(now - 30 * 24 * 60 * 60);
            QHash<qint64, int> activityCounts;
            bool activityAvailable = false;
            if (query.prepare(QStringLiteral("SELECT (submission_time / 3600) * 3600, COUNT(*) FROM scrobbles WHERE submission_time >= ? GROUP BY 1"))) {
                query.addBindValue(now - 24 * 60 * 60);
                if (query.exec()) {
                    activityAvailable = true;
                    while (query.next()) activityCounts.insert(query.value(0).toLongLong(), query.value(1).toInt());
                }
            }
            QVariantList activity;
            const qint64 currentHour = (now / 3600) * 3600;
            if (activityAvailable) {
                for (int index = 23; index >= 0; --index) {
                    const qint64 bucket = currentHour - index * 3600;
                    const QString hour = QDateTime::fromSecsSinceEpoch(bucket, QTimeZone::UTC).toLocalTime().toString(QStringLiteral("HH"));
                    activity.append(QVariantMap{{QStringLiteral("hour"), hour}, {QStringLiteral("count"), activityCounts.value(bucket)}});
                }
            }
            success = todayCounts.first >= 0 && weekCounts.first >= 0 && monthCounts.first >= 0;
            if (success) {
                stats = QVariantMap{{QStringLiteral("today"), todayCounts.first}, {QStringLiteral("week"), weekCounts.first},
                                    {QStringLiteral("month"), monthCounts.first}, {QStringLiteral("uniqueToday"), todayCounts.second},
                                    {QStringLiteral("uniqueWeek"), weekCounts.second}, {QStringLiteral("uniqueMonth"), monthCounts.second},
                                    {QStringLiteral("activity"), activity}, {QStringLiteral("activityAvailable"), activityAvailable},
                                    {QStringLiteral("available"), true}};
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    if (success) {
        m_navidromeStats = stats;
        m_navidromeHistoryStale = false;
        m_navidromeHistoryUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("dd/MM HH:mm"));
        m_navidromeHistoryStatus = QStringLiteral("Cronologia locale aggiornata · %1").arg(m_navidromeHistoryUpdatedAt);
    } else {
        m_navidromeHistoryStale = true;
        m_navidromeHistoryStatus = QStringLiteral("Cronologia Navidrome non leggibile%1")
            .arg(m_navidromeHistoryUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_navidromeHistoryUpdatedAt));
    }
    emit navidromeChanged();
}

void Backend::refreshNavidromePlayback() {
    if (!m_networkEnabled || m_previewMode) return;
    readNavidromeConfig();
    if (m_navidromeApiKey.isEmpty() && (m_navidromeUsername.isEmpty() || m_navidromePassword.isEmpty())) {
        m_navidromePlaybackStale = true;
        m_navidromePlaybackStatus = QStringLiteral("Credenziali Navidrome da configurare%1")
            .arg(m_navidromePlaybackUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_navidromePlaybackUpdatedAt));
        emit navidromeChanged();
        return;
    }

    QUrl url(m_navidromeBaseUrl);
    QString path = url.path();
    if (path.endsWith(QLatin1Char('/'))) path.chop(1);
    url.setPath(path + QStringLiteral("/rest/getNowPlaying.view"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("v"), QStringLiteral("1.16.1"));
    query.addQueryItem(QStringLiteral("c"), QStringLiteral("OmarchyControlRoom"));
    query.addQueryItem(QStringLiteral("f"), QStringLiteral("json"));
    if (!m_navidromeApiKey.isEmpty()) {
        query.addQueryItem(QStringLiteral("apiKey"), m_navidromeApiKey);
    } else {
        const QString salt = QUuid::createUuid().toString(QUuid::WithoutBraces).remove(QLatin1Char('-')).left(16);
        const QByteArray digest = QCryptographicHash::hash((m_navidromePassword + salt).toUtf8(), QCryptographicHash::Md5).toHex();
        query.addQueryItem(QStringLiteral("u"), m_navidromeUsername);
        query.addQueryItem(QStringLiteral("t"), QString::fromLatin1(digest));
        query.addQueryItem(QStringLiteral("s"), salt);
    }
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0"));
    request.setTransferTimeout(10000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (reply->error() != QNetworkReply::NoError) {
            m_navidromePlaybackStale = true;
            m_navidromePlaybackStatus = QStringLiteral("Navidrome non raggiungibile%1")
                .arg(m_navidromePlaybackUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_navidromePlaybackUpdatedAt));
            reply->deleteLater();
            emit navidromeChanged();
            return;
        }
        const QJsonObject response = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("subsonic-response")).toObject();
        if (response.value(QStringLiteral("status")).toString() != QStringLiteral("ok")) {
            m_navidromePlaybackStale = true;
            m_navidromePlaybackStatus = QStringLiteral("Autenticazione Navidrome respinta o non supportata%1")
                .arg(m_navidromePlaybackUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_navidromePlaybackUpdatedAt));
            reply->deleteLater();
            emit navidromeChanged();
            return;
        }
        QVariantList items;
        const QJsonValue entries = response.value(QStringLiteral("nowPlaying")).toObject().value(QStringLiteral("entry"));
        const QJsonArray array = entries.isArray() ? entries.toArray() : QJsonArray{entries};
        for (const QJsonValue &value : array) {
            const QJsonObject item = value.toObject();
            if (item.isEmpty()) continue;
            items.append(QVariantMap{
                {QStringLiteral("title"), item.value(QStringLiteral("title")).toString()},
                {QStringLiteral("artist"), item.value(QStringLiteral("artist")).toString()},
                {QStringLiteral("album"), item.value(QStringLiteral("album")).toString()},
                {QStringLiteral("playerName"), item.value(QStringLiteral("playerName")).toString()},
                {QStringLiteral("playerId"), item.value(QStringLiteral("playerId")).toString()},
                {QStringLiteral("minutesAgo"), item.value(QStringLiteral("minutesAgo")).toInt(-1)},
                {QStringLiteral("duration"), item.value(QStringLiteral("duration")).toInt(-1)},
                {QStringLiteral("playbackState"), item.value(QStringLiteral("state")).toString()},
            });
        }
        m_navidromeNowPlaying = items;
        m_navidromePlaybackStale = false;
        m_navidromePlaybackUpdatedAt = QDateTime::currentDateTime().toString(QStringLiteral("dd/MM HH:mm"));
        m_navidromePlaybackStatus = items.isEmpty()
            ? QStringLiteral("Nessuna riproduzione segnalata · %1").arg(m_navidromePlaybackUpdatedAt)
            : QStringLiteral("%1 riproduzioni segnalate · %2").arg(items.size()).arg(m_navidromePlaybackUpdatedAt);
        reply->deleteLater();
        emit navidromeChanged();
    });
}

void Backend::openArticle(const QString &url) const {
    const QUrl target(url);
    if (target.isValid() && target.scheme() == QStringLiteral("https"))
        QDesktopServices::openUrl(target);
}

QVariantMap Backend::newsImageSources() const {
    QVariantMap result;
    for (auto it = m_newsImageSources.cbegin(); it != m_newsImageSources.cend(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QVariantMap Backend::newsImageFailures() const {
    QVariantMap result;
    for (const QString &url : m_newsImageFailures)
        result.insert(url, true);
    return result;
}

void Backend::requestNewsImage(const QString &imageUrl, const QString &articleUrl) {
    if (!m_networkEnabled || m_previewMode || imageUrl.isEmpty()
        || m_newsImageSources.contains(imageUrl) || m_newsImageFailures.contains(imageUrl)
        || m_newsImageReplies.contains(imageUrl)) return;

    const QUrl url(imageUrl);
    if (!url.isValid() || url.scheme() != QStringLiteral("https") || url.host().isEmpty()) {
        m_newsImageFailures.insert(imageUrl);
        emit newsImagesChanged();
        return;
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
    const QUrl referer(articleUrl);
    if (referer.isValid() && referer.scheme() == QStringLiteral("https"))
        request.setRawHeader(QByteArrayLiteral("Referer"), referer.toEncoded());
    request.setTransferTimeout(10000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.get(request);
    m_newsImageReplies.insert(imageUrl, reply);
    connect(reply, &QNetworkReply::downloadProgress, this, [reply](qint64 received, qint64) {
        if (received > 8 * 1024 * 1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, imageUrl] {
        bool loaded = false;
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray bytes = reply->readAll();
            if (!bytes.isEmpty() && bytes.size() <= 8 * 1024 * 1024) {
                QBuffer input;
                input.setData(bytes);
                input.open(QIODevice::ReadOnly);
                QImageReader reader(&input);
                reader.setAutoTransform(true);
                const QSize sourceSize = reader.size();
                const qint64 pixelCount = static_cast<qint64>(sourceSize.width()) * sourceSize.height();
                if (sourceSize.isValid() && pixelCount > 0 && pixelCount <= 16'000'000) {
                    reader.setScaledSize(sourceSize.scaled(QSize(352, 352), Qt::KeepAspectRatio));
                    QImage image = reader.read();
                    if (!image.isNull()) {
                        constexpr int thumbnailSize = 176;
                        const int cropSize = qMin(image.width(), image.height());
                        const QRect crop((image.width() - cropSize) / 2,
                                         (image.height() - cropSize) / 2,
                                         cropSize, cropSize);
                        const QImage thumbnail = image.copy(crop).scaled(QSize(thumbnailSize, thumbnailSize),
                                                                         Qt::IgnoreAspectRatio,
                                                                         Qt::SmoothTransformation);
                        QByteArray encoded;
                        QBuffer output(&encoded);
                        output.open(QIODevice::WriteOnly);
                        if (thumbnail.save(&output, "JPEG", 78)) {
                            m_newsImageSources.insert(imageUrl,
                                QStringLiteral("data:image/jpeg;base64,")
                                    + QString::fromLatin1(encoded.toBase64()));
                            m_newsImageFailures.remove(imageUrl);
                            loaded = true;
                        }
                    }
                }
            }
        }
        m_newsImageReplies.remove(imageUrl);
        if (!loaded) m_newsImageFailures.insert(imageUrl);
        reply->deleteLater();
        emit newsImagesChanged();
    });
}

void Backend::refreshNews() {
    if (!m_networkEnabled || m_previewMode) return;
    const QList<FeedSource> feeds = configuredFeeds();
    if (feeds.isEmpty()) {
        m_newsStatus = QStringLiteral("Nessun feed RSS configurato");
        emit newsChanged();
        return;
    }
    m_newsPending = feeds.size();
    m_newsHadError = false;
    m_newsHadSuccess = false;
    m_newsImageFailures.clear();
    m_newsFeedStatuses.clear();
    const QString requestTime = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    for (const FeedSource &feed : feeds) {
        m_newsFeedStatuses.append(QVariantMap{
            {QStringLiteral("name"), feed.name},
            {QStringLiteral("state"), QStringLiteral("pending")},
            {QStringLiteral("updatedAt"), requestTime},
        });
    }
    m_newsStatus = QStringLiteral("Aggiornamento RSS…");
    emit newsChanged();

    for (qsizetype feedIndex = 0; feedIndex < feeds.size(); ++feedIndex) {
        const FeedSource feed = feeds.at(feedIndex);
        QNetworkRequest request(feed.url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
        request.setTransferTimeout(15000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, feed, feedIndex] {
            bool feedSucceeded = false;
            if (reply->error() == QNetworkReply::NoError) {
                bool validFeed = false;
                const QVariantList parsed = parseFeed(reply->readAll(), feed.name, feed.url, &validFeed);
                if (validFeed) {
                    feedSucceeded = true;
                    m_newsHadSuccess = true;
                    for (auto item = m_newsByLink.begin(); item != m_newsByLink.end();) {
                        if (item.value().value(QStringLiteral("source")).toString() == feed.name)
                            item = m_newsByLink.erase(item);
                        else
                            ++item;
                    }
                    for (const QVariant &entry : parsed) {
                        const QVariantMap item = entry.toMap();
                        m_newsByLink.insert(item.value(QStringLiteral("link")).toString(), item);
                    }
                } else {
                    m_newsHadError = true;
                }
            } else m_newsHadError = true;

            if (feedIndex < m_newsFeedStatuses.size()) {
                m_newsFeedStatuses[feedIndex] = QVariantMap{
                    {QStringLiteral("name"), feed.name},
                    {QStringLiteral("state"), feedSucceeded ? QStringLiteral("ok") : QStringLiteral("error")},
                    {QStringLiteral("updatedAt"), QTime::currentTime().toString(QStringLiteral("HH:mm"))},
                };
            }

            reply->deleteLater();
            m_newsItems.clear();
            for (const QVariantMap &item : m_newsByLink)
                m_newsItems.append(item);
            std::sort(m_newsItems.begin(), m_newsItems.end(), [](const QVariant &left, const QVariant &right) {
                return left.toMap().value(QStringLiteral("published")).toString() > right.toMap().value(QStringLiteral("published")).toString();
            });
            while (m_newsItems.size() > 40) m_newsItems.removeLast();
            m_newsByLink.clear();
            for (const QVariant &entry : m_newsItems) {
                const QVariantMap item = entry.toMap();
                m_newsByLink.insert(item.value(QStringLiteral("link")).toString(), item);
            }
            if (--m_newsPending <= 0) {
                QStringList sourceStates;
                for (const QVariant &entry : m_newsFeedStatuses) {
                    const QVariantMap source = entry.toMap();
                    const QString label = source.value(QStringLiteral("state")).toString() == QStringLiteral("ok")
                        ? QStringLiteral("OK") : QStringLiteral("ERRORE");
                    sourceStates.append(QStringLiteral("%1 %2 · %3")
                        .arg(source.value(QStringLiteral("name")).toString(), label,
                             source.value(QStringLiteral("updatedAt")).toString()));
                }
                const QString perSource = sourceStates.isEmpty() ? QString() : QStringLiteral(" · ") + sourceStates.join(QStringLiteral(" · "));
                if (m_newsHadSuccess)
                    m_newsUpdatedAt = QTime::currentTime().toString(QStringLiteral("HH:mm"));
                if (m_newsHadError && !m_newsHadSuccess) {
                    m_newsStatus = m_newsUpdatedAt.isEmpty() || m_newsItems.isEmpty()
                        ? QStringLiteral("RSS non disponibile%1").arg(perSource)
                        : QStringLiteral("RSS non disponibile · ultimo dato %1%2").arg(m_newsUpdatedAt, perSource);
                } else if (m_newsHadError) {
                    m_newsStatus = QStringLiteral("RSS parziali · %1 notizie · ultimo dato %2%3")
                        .arg(m_newsItems.size()).arg(m_newsUpdatedAt, perSource);
                } else {
                    m_newsStatus = QStringLiteral("RSS aggiornati · %1 notizie · %2%3")
                        .arg(m_newsItems.size()).arg(m_newsUpdatedAt, perSource);
                }
            }
            emit newsChanged();
        });
    }
}

void Backend::refreshCodex() {
    updateCodex(true);
}

void Backend::updateCodex(bool force) {
    if (m_previewMode || m_codexUpdater.state() != QProcess::NotRunning) return;
    readCodexRecord();
    if (!m_networkEnabled) {
        m_codexStale = true;
        m_codexStatus = m_codexUpdatedAt.isEmpty()
            ? QStringLiteral("Codex offline · rete disabilitata")
            : QStringLiteral("Codex offline · ultimo dato %1").arg(m_codexUpdatedAt);
        emit codexChanged();
        return;
    }

    const QString updater = QStandardPaths::findExecutable(QStringLiteral("omarchy-agent-usage-update"));
    if (updater.isEmpty()) {
        m_codexStale = true;
        m_codexStatus = m_codexUpdatedAt.isEmpty()
            ? QStringLiteral("Comando Omarchy agenti non disponibile")
            : QStringLiteral("Aggiornamento non disponibile · ultimo dato %1").arg(m_codexUpdatedAt);
        emit codexChanged();
        return;
    }

    m_codexRefreshing = true;
    m_codexStatus = QStringLiteral("Aggiornamento consumi Codex…");
    emit codexChanged();
    QStringList arguments;
    if (force) arguments.append(QStringLiteral("--force"));
    arguments.append(QStringLiteral("codex"));
    m_codexUpdater.start(updater, arguments);
}

void Backend::readCodexRecord() {
    const QStringList watched = m_codexWatcher.files() + m_codexWatcher.directories();
    if (!watched.isEmpty()) m_codexWatcher.removePaths(watched);

    const QString directory = QFileInfo(m_codexFile).absolutePath();
    if (QFileInfo::exists(directory)) m_codexWatcher.addPath(directory);
    if (QFileInfo::exists(m_codexFile)) m_codexWatcher.addPath(m_codexFile);

    QFile file(m_codexFile);
    if (!file.open(QIODevice::ReadOnly)) {
        m_codexLimits.clear();
        m_codexTodayPrompts = -1;
        m_codexTodayTokens = -1;
        m_codexTodaySessions = -1;
        m_codexUpdatedAt.clear();
        m_codexStale = true;
        m_codexStatus = QStringLiteral("Plugin Codex non trovato");
        emit codexChanged();
        return;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        m_codexLimits.clear();
        m_codexTodayPrompts = -1;
        m_codexTodayTokens = -1;
        m_codexTodaySessions = -1;
        m_codexUpdatedAt.clear();
        m_codexStale = true;
        m_codexStatus = QStringLiteral("Record Codex non valido");
        emit codexChanged();
        return;
    }

    const QJsonObject record = document.object();
    QVariantList limits;
    for (const QJsonValue &value : record.value(QStringLiteral("limits")).toArray()) {
        const QJsonObject limit = value.toObject();
        const QString label = limit.value(QStringLiteral("label")).toString();
        if (label.isEmpty()) continue;
        const QJsonValue percent = limit.value(QStringLiteral("percent"));
        const double percentValue = percent.isDouble() && percent.toDouble() >= 0.0
            ? qBound(0.0, percent.toDouble() * 100.0, 100.0) : -1.0;
        limits.append(QVariantMap{{QStringLiteral("label"), label},
                                  {QStringLiteral("percent"), percentValue},
                                  {QStringLiteral("resetsAt"), limit.value(QStringLiteral("resetsAt")).toString()}});
    }
    m_codexLimits = limits;
    const QJsonValue prompts = record.value(QStringLiteral("todayPrompts"));
    const QJsonValue tokens = record.value(QStringLiteral("todayTotalTokens"));
    m_codexTodayPrompts = prompts.isDouble() ? qMax(0, prompts.toInt()) : -1;
    m_codexTodayTokens = tokens.isDouble()
        ? qMax<qlonglong>(0, static_cast<qlonglong>(tokens.toDouble())) : -1;
    const QJsonValue sessions = record.value(QStringLiteral("todaySessions"));
    m_codexTodaySessions = sessions.isDouble() ? qMax(0, sessions.toInt()) : -1;
    const QJsonValue fetchedAt = record.value(QStringLiteral("limitsFetchedAt"));
    QDateTime fetchedTime;
    if (fetchedAt.isDouble() && fetchedAt.toDouble() > 0.0) {
        qint64 timestamp = static_cast<qint64>(fetchedAt.toDouble());
        if (timestamp < 100'000'000'000LL) timestamp *= 1000;
        fetchedTime = QDateTime::fromMSecsSinceEpoch(timestamp).toLocalTime();
    } else if (fetchedAt.isString()) {
        const QString timestamp = fetchedAt.toString();
        fetchedTime = QDateTime::fromString(timestamp, Qt::ISODateWithMs);
        if (!fetchedTime.isValid()) fetchedTime = QDateTime::fromString(timestamp, Qt::ISODate);
        if (fetchedTime.isValid()) fetchedTime = fetchedTime.toLocalTime();
    }
    if (fetchedTime.isValid()) {
        const QString format = fetchedTime.date() == QDateTime::currentDateTime().date()
            ? QStringLiteral("HH:mm") : QStringLiteral("dd/MM HH:mm");
        m_codexUpdatedAt = fetchedTime.toString(format);
    } else {
        const QDateTime recordTime = QFileInfo(m_codexFile).lastModified().toLocalTime();
        m_codexUpdatedAt = recordTime.isValid() ? recordTime.toString(QStringLiteral("dd/MM HH:mm")) : QString();
    }
    m_codexStale = record.value(QStringLiteral("limitsStale")).toBool(true)
        || !record.value(QStringLiteral("ready")).toBool() || m_codexLimits.isEmpty();
    if (m_codexLimits.isEmpty())
        m_codexStatus = QStringLiteral("Limiti non disponibili%1")
            .arg(m_codexUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_codexUpdatedAt));
    else if (m_codexStale)
        m_codexStatus = QStringLiteral("Dati Codex non aggiornati%1")
            .arg(m_codexUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · ultimo dato %1").arg(m_codexUpdatedAt));
    else
        m_codexStatus = m_codexUpdatedAt.isEmpty() ? QStringLiteral("Codex aggiornato")
            : QStringLiteral("Codex aggiornato · %1").arg(m_codexUpdatedAt);
    emit codexChanged();
}

void Backend::refreshWebcams() {
    if (m_previewMode) {
        m_webcams.clear();
        m_webcamsStatus = QStringLiteral("Esempio webcam disattivato");
        emit webcamsChanged();
        return;
    }
    const QStringList watched = m_webcamWatcher.files() + m_webcamWatcher.directories();
    if (!watched.isEmpty()) m_webcamWatcher.removePaths(watched);
    const QString directory = QFileInfo(m_webcamFile).absolutePath();
    if (QFileInfo::exists(directory)) m_webcamWatcher.addPath(directory);
    if (QFileInfo::exists(m_webcamFile)) m_webcamWatcher.addPath(m_webcamFile);

    QFile file(m_webcamFile);
    const bool localConfig = file.open(QIODevice::ReadOnly);
    if (!localConfig) {
        file.setFileName(QStringLiteral(":/config/webcams.example.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            m_webcams.clear();
            m_webcamsStatus = QStringLiteral("Lista webcam non disponibile");
            emit webcamsChanged();
            return;
        }
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        m_webcams.clear();
        m_webcamsStatus = QStringLiteral("Configurazione webcam non valida");
        emit webcamsChanged();
        return;
    }

    QVariantList webcams;
    QSet<QString> ids;
    for (const QJsonValue &value : document.object().value(QStringLiteral("webcams")).toArray()) {
        const QJsonObject item = value.toObject();
        const QString id = item.value(QStringLiteral("id")).toString().trimmed();
        const QString name = item.value(QStringLiteral("name")).toString().trimmed();
        const QUrl url(item.value(QStringLiteral("url")).toString());
        const QString sourceType = item.value(QStringLiteral("sourceType")).toString(QStringLiteral("page"));
        const double latitude = item.value(QStringLiteral("latitude")).toDouble(999.0);
        const double longitude = item.value(QStringLiteral("longitude")).toDouble(999.0);
        if (!item.value(QStringLiteral("enabled")).toBool() || id.isEmpty() || name.isEmpty() || ids.contains(id)
            || !url.isValid() || url.scheme() != QStringLiteral("https") || url.host().isEmpty()
            || (sourceType != QStringLiteral("page") && sourceType != QStringLiteral("hls"))
            || latitude < -90.0 || latitude > 90.0 || longitude < -180.0 || longitude > 180.0)
            continue;
        ids.insert(id);
        webcams.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("name"), name},
                                   {QStringLiteral("url"), url.toString()}, {QStringLiteral("sourceType"), sourceType},
                                   {QStringLiteral("latitude"), latitude}, {QStringLiteral("longitude"), longitude}});
    }
    m_webcams = webcams;
    if (!m_webcams.isEmpty())
        m_webcamsStatus = QStringLiteral("%1 webcam configurate").arg(m_webcams.size());
    else if (!localConfig)
        m_webcamsStatus = QStringLiteral("Esempio inattivo · aggiungi webcams.json");
    else
        m_webcamsStatus = QStringLiteral("Nessuna webcam attiva nella configurazione");
    emit webcamsChanged();
}

void Backend::selectWebcam(const QString &id) {
    for (const QVariant &entry : m_webcams) {
        const QVariantMap webcam = entry.toMap();
        if (webcam.value(QStringLiteral("id")).toString() == id) {
            emit webcamSelected(webcam.value(QStringLiteral("url")).toString(),
                                webcam.value(QStringLiteral("name")).toString(),
                                webcam.value(QStringLiteral("sourceType")).toString());
            return;
        }
    }
}

void Backend::refreshFlights() {
    if (!m_networkEnabled || m_previewMode) return;
    QNetworkRequest request(QUrl(QStringLiteral("https://api.adsb.lol/v2/point/45.66/25.52/120")));
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_flightsStatus = QStringLiteral("Aggiornamento traffico aereo…");
    emit flightsChanged();
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (reply->error() != QNetworkReply::NoError) {
            m_flightsStatus = m_flights.isEmpty()
                ? QStringLiteral("Traffico aereo non disponibile")
                : QStringLiteral("Voli non aggiornati · ultimo dato %1").arg(m_flightsUpdatedAt);
            reply->deleteLater();
            emit flightsChanged();
            return;
        }
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &error);
        if (error.error != QJsonParseError::NoError || !document.isObject() || !document.object().value(QStringLiteral("ac")).isArray()) {
            m_flightsStatus = QStringLiteral("Risposta traffico aereo non valida");
            reply->deleteLater();
            emit flightsChanged();
            return;
        }

        const auto textValue = [](const QJsonValue &value, const QString &unit = QString()) {
            if (value.isDouble()) return QString::number(value.toDouble(), 'f', 0) + unit;
            if (value.isString()) return value.toString();
            return QStringLiteral("—");
        };
        QVariantList flights;
        for (const QJsonValue &value : document.object().value(QStringLiteral("ac")).toArray()) {
            const QJsonObject plane = value.toObject();
            const QString hex = plane.value(QStringLiteral("hex")).toString().trimmed();
            const QJsonValue latitude = plane.value(QStringLiteral("lat"));
            const QJsonValue longitude = plane.value(QStringLiteral("lon"));
            if (hex.isEmpty() || !latitude.isDouble() || !longitude.isDouble()) continue;
            const QJsonValue altitude = plane.value(QStringLiteral("alt_baro"));
            const QJsonValue speed = plane.value(QStringLiteral("gs"));
            const QJsonValue track = plane.value(QStringLiteral("track"));
            const double seen = plane.value(QStringLiteral("seen_pos")).toDouble(plane.value(QStringLiteral("seen")).toDouble(-1.0));
            const QJsonValue military = plane.value(QStringLiteral("mil"));
            flights.append(QVariantMap{
                {QStringLiteral("hex"), hex},
                {QStringLiteral("callsign"), plane.value(QStringLiteral("flight")).toString().trimmed()},
                {QStringLiteral("latitude"), latitude.toDouble()},
                {QStringLiteral("longitude"), longitude.toDouble()},
                {QStringLiteral("altitude"), altitude.isDouble() ? altitude.toDouble() : -1.0},
                {QStringLiteral("altitudeText"), altitude.isString() && altitude.toString() == QStringLiteral("ground")
                    ? QStringLiteral("al suolo") : textValue(altitude, QStringLiteral(" ft"))},
                {QStringLiteral("geometricAltitudeText"), textValue(plane.value(QStringLiteral("alt_geom")), QStringLiteral(" ft"))},
                {QStringLiteral("speed"), speed.toDouble(-1.0)},
                {QStringLiteral("speedText"), speed.isDouble() ? textValue(speed, QStringLiteral(" kt")) : QStringLiteral("—")},
                {QStringLiteral("track"), track.toDouble(0.0)},
                {QStringLiteral("trackText"), track.isDouble() ? QStringLiteral("%1°").arg(qRound(track.toDouble())) : QStringLiteral("—")},
                {QStringLiteral("registration"), plane.value(QStringLiteral("r")).toString()},
                {QStringLiteral("model"), plane.value(QStringLiteral("t")).toString()},
                {QStringLiteral("category"), plane.value(QStringLiteral("category")).toString()},
                {QStringLiteral("squawk"), plane.value(QStringLiteral("squawk")).toString()},
                {QStringLiteral("emergency"), plane.value(QStringLiteral("emergency")).toString()},
                {QStringLiteral("seenSeconds"), seen},
                {QStringLiteral("seenText"), seen >= 0.0 ? QStringLiteral("%1 s fa").arg(qRound(seen)) : QStringLiteral("—")},
                {QStringLiteral("militaryClassificationAvailable"), military.isBool()},
                {QStringLiteral("military"), military.toBool()},
            });
        }
        m_flights = flights;
        m_flightsUpdatedAt = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        m_flightsStatus = flights.isEmpty()
            ? QStringLiteral("Nessun aereo rilevato · %1").arg(m_flightsUpdatedAt)
            : QStringLiteral("Voli aggiornati · %1 · %2").arg(flights.size()).arg(m_flightsUpdatedAt);
        reply->deleteLater();
        emit flightsChanged();
    });
}

void Backend::selectFlight(const QString &hex) {
    for (const QVariant &entry : m_flights) {
        const QVariantMap details = entry.toMap();
        if (details.value(QStringLiteral("hex")).toString() == hex) {
            emit flightSelected(details);
            return;
        }
    }
}
