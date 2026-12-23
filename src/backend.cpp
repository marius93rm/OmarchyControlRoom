#include "backend.h"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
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
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QUuid>
#include <QUrl>
#include <QUrlQuery>
#include <QXmlStreamReader>
#include <algorithm>

namespace {

struct FeedSource { QString name; QUrl url; };

QList<FeedSource> configuredFeeds() {
    const QString path = QDir::homePath() + QStringLiteral("/.config/omarchy-control-room/sources.json");
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonArray feeds = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("newsRss")).toArray();
        QList<FeedSource> configured;
        for (const QJsonValue &value : feeds) {
            const QJsonObject feed = value.toObject();
            const QString name = feed.value(QStringLiteral("name")).toString();
            const QUrl url(feed.value(QStringLiteral("url")).toString());
            if (!name.isEmpty() && url.isValid() && url.scheme() == QStringLiteral("https"))
                configured.append({name, url});
        }
        if (!configured.isEmpty()) return configured;
    }
    return {{QStringLiteral("BBC World (test)"), QUrl(QStringLiteral("https://feeds.bbci.co.uk/news/world/rss.xml"))},
            {QStringLiteral("Al Jazeera (test)"), QUrl(QStringLiteral("https://www.aljazeera.com/xml/rss/all.xml"))}};
}

QVariantList parseFeed(const QByteArray &body, const QString &source) {
    QXmlStreamReader xml(body);
    QVariantList items;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || (xml.name() != QStringLiteral("item") && xml.name() != QStringLiteral("entry")))
            continue;

        QString title, link, published, image;
        while (xml.readNextStartElement()) {
            const QString tag = xml.name().toString();
            const auto attributes = xml.attributes();
            if (tag == QStringLiteral("title")) title = xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            else if (tag == QStringLiteral("link")) {
                const QString href = attributes.value(QStringLiteral("href")).toString();
                link = href.isEmpty() ? xml.readElementText().trimmed() : href;
                if (!href.isEmpty()) xml.skipCurrentElement();
            } else if (tag == QStringLiteral("pubDate") || tag == QStringLiteral("published") || tag == QStringLiteral("updated"))
                published = xml.readElementText().trimmed();
            else if ((tag == QStringLiteral("thumbnail") || tag == QStringLiteral("content") || tag == QStringLiteral("enclosure")) && image.isEmpty()) {
                const QString type = attributes.value(QStringLiteral("type")).toString();
                const QString candidate = attributes.value(QStringLiteral("url")).toString();
                if (!candidate.isEmpty() && (tag != QStringLiteral("enclosure") || type.startsWith(QStringLiteral("image/")))) image = candidate;
                xml.skipCurrentElement();
            } else if (tag == QStringLiteral("description") || tag == QStringLiteral("summary")) {
                const QString html = xml.readElementText(QXmlStreamReader::IncludeChildElements);
                if (image.isEmpty()) {
                    static const QRegularExpression imgSource(QStringLiteral("<img[^>]+src=['\\\"]([^'\\\"]+)['\\\"]"), QRegularExpression::CaseInsensitiveOption);
                    const auto match = imgSource.match(html);
                    if (match.hasMatch()) image = match.captured(1);
                }
            } else xml.skipCurrentElement();
        }

        if (title.isEmpty() || link.isEmpty()) continue;
        const QDateTime date = QDateTime::fromString(published, Qt::RFC2822Date).isValid()
            ? QDateTime::fromString(published, Qt::RFC2822Date)
            : QDateTime::fromString(published, Qt::ISODate);
        const QString when = date.isValid() ? date.toLocalTime().toString(QStringLiteral("d MMM · HH:mm")) : QString();
        items.append(QVariantMap{{QStringLiteral("source"), source}, {QStringLiteral("title"), title},
                                 {QStringLiteral("link"), link}, {QStringLiteral("imageUrl"), image},
                                 {QStringLiteral("time"), when},
                                 {QStringLiteral("published"), date.isValid() ? date.toUTC().toString(Qt::ISODate) : QString()}});
    }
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

} // namespace

Backend::Backend(bool previewMode, QObject *parent)
    : QObject(parent), m_previewMode(previewMode),
      m_networkEnabled(!qEnvironmentVariableIsSet("OMARCHY_CONTROL_ROOM_DISABLE_NETWORK")) {
    setObjectName(QStringLiteral("backend"));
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
        m_weatherStatus = QStringLiteral("METEO DEMO");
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
        m_marketStatus = QStringLiteral("CRYPTO DEMO");
        m_stockStatus = QStringLiteral("AZIONI DEMO · USD/EUR DEMO");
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

    m_codexFile = QDir::homePath() + QStringLiteral("/.local/state/omarchy/agents/usage/codex.json");
    m_codexDebounce.setSingleShot(true);
    m_codexDebounce.setInterval(100);
    connect(&m_codexWatcher, &QFileSystemWatcher::fileChanged, this, [this] { m_codexDebounce.start(); });
    connect(&m_codexWatcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_codexDebounce.start(); });
    connect(&m_codexDebounce, &QTimer::timeout, this, &Backend::refreshCodex);
    refreshCodex();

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
                                             {QStringLiteral("playerName"), QStringLiteral("Telefono · demo")},
                                             {QStringLiteral("minutesAgo"), 1}}};
        m_navidromeHistoryStatus = QStringLiteral("CRONOLOGIA DEMO");
        m_navidromePlaybackStatus = QStringLiteral("RIPRODUZIONE DEMO");
    } else if (m_networkEnabled) {
        m_navidromeHistoryTimer.setInterval(15 * 60 * 1000);
        connect(&m_navidromeHistoryTimer, &QTimer::timeout, this, &Backend::refreshNavidromeHistory);
        refreshNavidromeHistory();
        m_navidromeHistoryTimer.start();
        m_navidromePlaybackTimer.setInterval(30 * 1000);
        connect(&m_navidromePlaybackTimer, &QTimer::timeout, this, &Backend::refreshNavidromePlayback);
        refreshNavidromePlayback();
        m_navidromePlaybackTimer.start();
    } else {
        m_navidromeHistoryStatus = QStringLiteral("Cronologia offline · rete disabilitata");
        m_navidromePlaybackStatus = QStringLiteral("Riproduzione offline · rete disabilitata");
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
            const QString updated = m_weatherByCity.isEmpty()
                ? QString() : QStringLiteral(" · ultimo dato %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
            m_weatherStatus = QStringLiteral("Meteo non disponibile%1").arg(updated);
            reply->deleteLater();
            emit clocksChanged();
            return;
        }

        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &error);
        if (error.error != QJsonParseError::NoError) {
            m_weatherStatus = QStringLiteral("Risposta meteo non valida");
            reply->deleteLater();
            emit clocksChanged();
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

        QVariantList weatherTimes;
        QVariantList weatherGrid;
        const qsizetype gridOffset = cities.size();
        if (locations.size() > gridOffset) {
            const QJsonArray times = locations.at(gridOffset).toObject().value(QStringLiteral("hourly")).toObject()
                .value(QStringLiteral("time")).toArray();
            const QDateTime now = QDateTime::currentDateTime().toTimeZone(QTimeZone("Europe/Bucharest"));
            for (const QJsonValue &value : times) {
                QDateTime frameTime = QDateTime::fromString(value.toString(), QStringLiteral("yyyy-MM-dd'T'HH:mm"));
                frameTime.setTimeZone(QTimeZone("Europe/Bucharest"));
                const int offsetHours = qRound(now.secsTo(frameTime) / 3600.0);
                const QString label = offsetHours == 0 ? QStringLiteral("ORA")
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
        m_weatherTimes = weatherTimes;
        m_weatherGrid = weatherGrid;
        if (next.size() == cities.size() && weatherGrid.size() == mapGrid.size() && !weatherTimes.isEmpty()) {
            m_weatherByCity = next;
            m_weatherStatus = QStringLiteral("Meteo aggiornato · griglia %1 punti · %2")
                .arg(weatherGrid.size()).arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
        } else {
            m_weatherStatus = QStringLiteral("Meteo parziale · %1/10 città · griglia %2/49")
                .arg(next.size()).arg(weatherGrid.size());
            if (!next.isEmpty()) m_weatherByCity = next;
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
        result.append(item);
    }
    return result;
}

void Backend::refreshMarkets() {
    if (!m_networkEnabled || m_previewMode || m_cryptoPending > 0 || m_stockPending > 0) return;

    m_cryptoPending = 5;
    m_cryptoHadError = false;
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
                    bool priceOk = false, changeOk = false;
                    const double price = row.value(QStringLiteral("lastPrice")).toString().toDouble(&priceOk);
                    const double change = row.value(QStringLiteral("priceChangePercent")).toString().toDouble(&changeOk);
                    if (!priceOk || !changeOk) continue;
                    QVariantMap item = m_marketData.value(asset->id);
                    item.insert(QStringLiteral("price"), price);
                    item.insert(QStringLiteral("change"), change);
                    item.insert(QStringLiteral("available"), true);
                    const qint64 closeTime = static_cast<qint64>(row.value(QStringLiteral("closeTime")).toDouble());
                    item.insert(QStringLiteral("updatedAt"), QDateTime::fromMSecsSinceEpoch(closeTime, QTimeZone::UTC)
                        .toLocalTime().toString(QStringLiteral("dd/MM HH:mm")));
                    m_marketData.insert(asset->id, item);
                }
                success = std::count_if(marketAssets.cbegin(), marketAssets.cend(), [this](const MarketAsset &asset) {
                    return asset.crypto && m_marketData.value(asset.id).value(QStringLiteral("available")).toBool();
                }) == 4;
            }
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
                        bool ok = false;
                        const double close = row.at(4).toString().toDouble(&ok);
                        if (ok) points.append(close);
                    }
                    success = points.size() > 2;
                }
            }
            if (success) {
                QVariantMap item = m_marketData.value(asset.id);
                item.insert(QStringLiteral("sparkline"), points);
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
        publishMarketState();
        return;
    }

    m_stockPending = 7;
    m_stockHadError = false;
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
        quoteUrl.setQuery(quoteQuery);
        QNetworkReply *quoteReply = m_network.get(requestFor(quoteUrl));
        connect(quoteReply, &QNetworkReply::finished, this, [this, quoteReply, stock] {
            bool success = quoteReply->error() == QNetworkReply::NoError;
            if (success) {
                const QJsonObject quote = QJsonDocument::fromJson(quoteReply->readAll()).object();
                bool priceOk = false, changeOk = false;
                const double price = quote.value(QStringLiteral("close")).toString().toDouble(&priceOk);
                const double change = quote.value(QStringLiteral("percent_change")).toString().toDouble(&changeOk);
                success = quote.value(QStringLiteral("status")).toString() != QStringLiteral("error") && priceOk && changeOk;
                if (success) {
                    m_stockPricesUsd.insert(stock, price);
                    m_stockChanges.insert(stock, change);
                    m_stockQuoteTimes.insert(stock, quote.value(QStringLiteral("datetime")).toString());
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
                    bool ok = false;
                    const double close = value.toObject().value(QStringLiteral("close")).toString().toDouble(&ok);
                    if (ok) points.append(close);
                }
                std::reverse(points.begin(), points.end());
                success = success && points.size() > 2;
            }
            if (success) m_stockSparklinesUsd.insert(stock, points);
            seriesReply->deleteLater();
            finishStockRequest(success);
        });
    }

    QUrl exchangeUrl(QStringLiteral("https://api.twelvedata.com/exchange_rate"));
    QUrlQuery exchangeQuery;
    exchangeQuery.addQueryItem(QStringLiteral("symbol"), QStringLiteral("USD/EUR"));
    exchangeQuery.addQueryItem(QStringLiteral("apikey"), m_twelveDataApiKey);
    exchangeUrl.setQuery(exchangeQuery);
    QNetworkReply *exchangeReply = m_network.get(requestFor(exchangeUrl));
    connect(exchangeReply, &QNetworkReply::finished, this, [this, exchangeReply] {
        bool success = exchangeReply->error() == QNetworkReply::NoError;
        if (success) {
            const QJsonObject data = QJsonDocument::fromJson(exchangeReply->readAll()).object();
            bool ok = false;
            const double rate = data.value(QStringLiteral("rate")).toString().toDouble(&ok);
            success = ok && rate > 0.0;
            if (success) {
                m_usdToEur = rate;
                m_usdToEurUpdatedAt = data.value(QStringLiteral("timestamp")).toString();
            }
        }
        exchangeReply->deleteLater();
        finishStockRequest(success);
    });
}

void Backend::finishCryptoRequest(bool success) {
    if (!success) m_cryptoHadError = true;
    if (m_cryptoPending > 0) --m_cryptoPending;
    int available = 0;
    for (const MarketAsset &asset : marketAssets)
        if (asset.crypto && m_marketData.value(asset.id).value(QStringLiteral("available")).toBool()) ++available;
    if (m_cryptoPending == 0) {
        m_marketStatus = m_cryptoHadError || available != 4
            ? QStringLiteral("Crypto parziali · %1/4 disponibili · %2").arg(available).arg(QTime::currentTime().toString(QStringLiteral("HH:mm")))
            : QStringLiteral("Crypto aggiornate · %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
    }
    publishMarketState();
}

void Backend::finishStockRequest(bool success) {
    if (!success) m_stockHadError = true;
    if (m_stockPending > 0) --m_stockPending;
    if (m_stockPending == 0) {
        int available = 0;
        for (const QString &stock : {QStringLiteral("AAPL"), QStringLiteral("MSFT"), QStringLiteral("TSLA")}) {
            const bool quoteOk = m_stockPricesUsd.contains(stock) && m_usdToEur > 0.0;
            if (!quoteOk) continue;
            ++available;
            QVariantMap item = m_marketData.value(stock);
            item.insert(QStringLiteral("price"), m_stockPricesUsd.value(stock) * m_usdToEur);
            item.insert(QStringLiteral("change"), m_stockChanges.value(stock, -1000.0));
            item.insert(QStringLiteral("available"), true);
            item.insert(QStringLiteral("marketOpen"), m_stockMarketOpen.value(stock, false));
            item.insert(QStringLiteral("marketOpenAvailable"), m_stockMarketOpen.contains(stock));
            item.insert(QStringLiteral("updatedAt"), m_stockQuoteTimes.value(stock));
            QVariantList points;
            for (const QVariant &point : m_stockSparklinesUsd.value(stock))
                points.append(point.toDouble() * m_usdToEur);
            item.insert(QStringLiteral("sparkline"), points);
            m_marketData.insert(stock, item);
        }
        const QString session = m_stockMarketOpen.contains(QStringLiteral("AAPL"))
            ? (m_stockMarketOpen.value(QStringLiteral("AAPL")) ? QStringLiteral(" · Nasdaq aperto") : QStringLiteral(" · Nasdaq chiuso"))
            : QStringLiteral(" · seduta N/D");
        const QString rateTime = m_usdToEurUpdatedAt.isEmpty() ? QString() : QStringLiteral(" · FX %1").arg(m_usdToEurUpdatedAt);
        m_stockStatus = m_stockHadError || available != 3
            ? QStringLiteral("Azioni parziali · %1/3%2%3").arg(available).arg(session, rateTime)
            : QStringLiteral("Azioni aggiornate · %1%2%3").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")), session, rateTime);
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
    if (!m_networkEnabled || m_previewMode) return;
    readNavidromeConfig();
    if (!QFileInfo::exists(m_navidromeDatabasePath)) {
        m_navidromeHistoryStatus = QStringLiteral("Database Navidrome non disponibile");
        m_navidromeStats.clear();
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
            if (query.prepare(QStringLiteral("SELECT (submission_time / 3600) * 3600, COUNT(*) FROM scrobbles WHERE submission_time >= ? GROUP BY 1"))) {
                query.addBindValue(now - 24 * 60 * 60);
                if (query.exec())
                    while (query.next()) activityCounts.insert(query.value(0).toLongLong(), query.value(1).toInt());
            }
            QVariantList activity;
            const qint64 currentHour = (now / 3600) * 3600;
            for (int index = 23; index >= 0; --index) {
                const qint64 bucket = currentHour - index * 3600;
                const QString hour = QDateTime::fromSecsSinceEpoch(bucket, QTimeZone::UTC).toLocalTime().toString(QStringLiteral("HH"));
                activity.append(QVariantMap{{QStringLiteral("hour"), hour}, {QStringLiteral("count"), activityCounts.value(bucket)}});
            }
            success = todayCounts.first >= 0 && weekCounts.first >= 0 && monthCounts.first >= 0;
            if (success) {
                stats = QVariantMap{{QStringLiteral("today"), todayCounts.first}, {QStringLiteral("week"), weekCounts.first},
                                    {QStringLiteral("month"), monthCounts.first}, {QStringLiteral("uniqueToday"), todayCounts.second},
                                    {QStringLiteral("uniqueWeek"), weekCounts.second}, {QStringLiteral("uniqueMonth"), monthCounts.second},
                                    {QStringLiteral("activity"), activity}, {QStringLiteral("available"), true}};
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    if (success) {
        m_navidromeStats = stats;
        m_navidromeHistoryStatus = QStringLiteral("Cronologia locale aggiornata · %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
    } else {
        m_navidromeHistoryStatus = QStringLiteral("Cronologia Navidrome non leggibile");
        m_navidromeStats.clear();
    }
    emit navidromeChanged();
}

void Backend::refreshNavidromePlayback() {
    if (!m_networkEnabled || m_previewMode) return;
    readNavidromeConfig();
    if (m_navidromeApiKey.isEmpty() && (m_navidromeUsername.isEmpty() || m_navidromePassword.isEmpty())) {
        m_navidromeNowPlaying.clear();
        m_navidromePlaybackStatus = QStringLiteral("Credenziali Navidrome da configurare");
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
            m_navidromePlaybackStatus = QStringLiteral("Navidrome non raggiungibile");
            reply->deleteLater();
            emit navidromeChanged();
            return;
        }
        const QJsonObject response = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("subsonic-response")).toObject();
        if (response.value(QStringLiteral("status")).toString() != QStringLiteral("ok")) {
            m_navidromeNowPlaying.clear();
            m_navidromePlaybackStatus = QStringLiteral("Autenticazione Navidrome respinta o non supportata");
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
        m_navidromePlaybackStatus = items.isEmpty()
            ? QStringLiteral("Nessuna riproduzione segnalata")
            : QStringLiteral("%1 riproduzioni segnalate · %2").arg(items.size()).arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
        reply->deleteLater();
        emit navidromeChanged();
    });
}

void Backend::openArticle(const QString &url) const {
    const QUrl target(url);
    if (target.isValid() && target.scheme() == QStringLiteral("https"))
        QDesktopServices::openUrl(target);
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
    m_newsStatus = QStringLiteral("Aggiornamento RSS…");
    emit newsChanged();

    for (const FeedSource &feed : feeds) {
        QNetworkRequest request(feed.url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OmarchyControlRoom/0.1.0 (personal desktop app)"));
        request.setTransferTimeout(15000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, feed] {
            if (reply->error() == QNetworkReply::NoError) {
                const QVariantList parsed = parseFeed(reply->readAll(), feed.name);
                for (const QVariant &entry : parsed) {
                    const QVariantMap item = entry.toMap();
                    m_newsByLink.insert(item.value(QStringLiteral("link")).toString(), item);
                }
            } else m_newsHadError = true;

            reply->deleteLater();
            m_newsItems.clear();
            for (const QVariantMap &item : m_newsByLink)
                m_newsItems.append(item);
            std::sort(m_newsItems.begin(), m_newsItems.end(), [](const QVariant &left, const QVariant &right) {
                return left.toMap().value(QStringLiteral("published")).toString() > right.toMap().value(QStringLiteral("published")).toString();
            });
            while (m_newsItems.size() > 40) m_newsItems.removeLast();
            if (--m_newsPending <= 0) {
                const QString updated = QTime::currentTime().toString(QStringLiteral("HH:mm"));
                m_newsStatus = m_newsHadError
                    ? (m_newsItems.isEmpty() ? QStringLiteral("RSS non disponibile") : QStringLiteral("RSS parziali · ultimo dato %1").arg(updated))
                    : QStringLiteral("RSS aggiornati · %1").arg(updated);
            }
            emit newsChanged();
        });
    }
}

void Backend::refreshCodex() {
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
        limits.append(QVariantMap{{QStringLiteral("label"), label},
                                  {QStringLiteral("percent"), qBound(0.0, limit.value(QStringLiteral("percent")).toDouble(), 100.0)},
                                  {QStringLiteral("resetsAt"), limit.value(QStringLiteral("resetsAt")).toString()}});
    }
    m_codexLimits = limits;
    const QJsonValue prompts = record.value(QStringLiteral("todayPrompts"));
    const QJsonValue tokens = record.value(QStringLiteral("todayTotalTokens"));
    m_codexTodayPrompts = prompts.isDouble() ? qMax(0, prompts.toInt()) : -1;
    m_codexTodayTokens = tokens.isDouble()
        ? qMax<qlonglong>(0, static_cast<qlonglong>(tokens.toDouble())) : -1;
    m_codexStale = record.value(QStringLiteral("limitsStale")).toBool(true) || !record.value(QStringLiteral("ready")).toBool();
    if (m_codexLimits.isEmpty())
        m_codexStatus = QStringLiteral("Limiti non disponibili");
    else if (m_codexStale)
        m_codexStatus = QStringLiteral("Dati Codex non aggiornati");
    else
        m_codexStatus = QStringLiteral("Codex aggiornato · %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm")));
    emit codexChanged();
}

void Backend::refreshWebcams() {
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

MapBridge::MapBridge(Backend *backend, QObject *parent) : QObject(parent), m_backend(backend) {
    setObjectName(QStringLiteral("mapBridge"));
}

void MapBridge::selectWebcam(const QString &id) {
    if (m_backend) m_backend->selectWebcam(id);
}

void MapBridge::selectFlight(const QString &hex) {
    if (m_backend) m_backend->selectFlight(hex);
}
