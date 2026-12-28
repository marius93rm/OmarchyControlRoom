#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QVariantList>
#include <QHash>
#include <QSet>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QProcess>

class QNetworkReply;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool previewMode READ previewMode CONSTANT)
    Q_PROPERTY(bool networkEnabled READ networkEnabled CONSTANT)
    Q_PROPERTY(bool audioMuted READ audioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(QVariantList clocks READ clocks NOTIFY clocksChanged)
    Q_PROPERTY(QString weatherStatus READ weatherStatus NOTIFY clocksChanged)
    Q_PROPERTY(QString weatherUpdatedAt READ weatherUpdatedAt NOTIFY weatherGridChanged)
    Q_PROPERTY(QVariantList mapWeatherCities READ mapWeatherCities NOTIFY weatherGridChanged)
    Q_PROPERTY(QVariantList weatherGrid READ weatherGrid NOTIFY weatherGridChanged)
    Q_PROPERTY(QVariantList weatherTimes READ weatherTimes NOTIFY weatherGridChanged)
    Q_PROPERTY(QVariantList webcams READ webcams NOTIFY webcamsChanged)
    Q_PROPERTY(QString webcamsStatus READ webcamsStatus NOTIFY webcamsChanged)
    Q_PROPERTY(QVariantList flights READ flights NOTIFY flightsChanged)
    Q_PROPERTY(QString flightsStatus READ flightsStatus NOTIFY flightsChanged)
    Q_PROPERTY(QVariantList newsItems READ newsItems NOTIFY newsChanged)
    Q_PROPERTY(QVariantMap newsImageSources READ newsImageSources NOTIFY newsImagesChanged)
    Q_PROPERTY(QVariantMap newsImageFailures READ newsImageFailures NOTIFY newsImagesChanged)
    Q_PROPERTY(QVariantList newsFeedStatuses READ newsFeedStatuses NOTIFY newsChanged)
    Q_PROPERTY(QString newsStatus READ newsStatus NOTIFY newsChanged)
    Q_PROPERTY(QVariantList markets READ markets NOTIFY marketsChanged)
    Q_PROPERTY(QString marketStatus READ marketStatus NOTIFY marketsChanged)
    Q_PROPERTY(QString stockStatus READ stockStatus NOTIFY marketsChanged)
    Q_PROPERTY(QVariantMap navidromeStats READ navidromeStats NOTIFY navidromeChanged)
    Q_PROPERTY(QVariantList navidromeNowPlaying READ navidromeNowPlaying NOTIFY navidromeChanged)
    Q_PROPERTY(bool navidromeHistoryStale READ navidromeHistoryStale NOTIFY navidromeChanged)
    Q_PROPERTY(bool navidromePlaybackStale READ navidromePlaybackStale NOTIFY navidromeChanged)
    Q_PROPERTY(QString navidromeHistoryStatus READ navidromeHistoryStatus NOTIFY navidromeChanged)
    Q_PROPERTY(QString navidromePlaybackStatus READ navidromePlaybackStatus NOTIFY navidromeChanged)
    Q_PROPERTY(QVariantList codexLimits READ codexLimits NOTIFY codexChanged)
    Q_PROPERTY(QString codexStatus READ codexStatus NOTIFY codexChanged)
    Q_PROPERTY(bool codexStale READ codexStale NOTIFY codexChanged)
    Q_PROPERTY(int codexTodayPrompts READ codexTodayPrompts NOTIFY codexChanged)
    Q_PROPERTY(qlonglong codexTodayTokens READ codexTodayTokens NOTIFY codexChanged)
    Q_PROPERTY(int codexTodaySessions READ codexTodaySessions NOTIFY codexChanged)
    Q_PROPERTY(bool codexRefreshing READ codexRefreshing NOTIFY codexChanged)

public:
    explicit Backend(bool previewMode, QObject *parent = nullptr);

    bool previewMode() const { return m_previewMode; }
    bool networkEnabled() const { return m_networkEnabled; }
    bool audioMuted() const { return m_audioMuted; }
    QVariantList clocks() const { return m_clocks; }
    QString weatherStatus() const { return m_weatherStatus; }
    QString weatherUpdatedAt() const { return m_weatherUpdatedAt; }
    QVariantList mapWeatherCities() const { return m_mapWeatherCities; }
    QVariantList weatherGrid() const { return m_weatherGrid; }
    QVariantList weatherTimes() const { return m_weatherTimes; }
    QVariantList webcams() const { return m_webcams; }
    QString webcamsStatus() const { return m_webcamsStatus; }
    QVariantList flights() const { return m_flights; }
    QString flightsStatus() const { return m_flightsStatus; }
    QVariantList newsItems() const { return m_newsItems; }
    QVariantMap newsImageSources() const;
    QVariantMap newsImageFailures() const;
    QVariantList newsFeedStatuses() const { return m_newsFeedStatuses; }
    QString newsStatus() const { return m_newsStatus; }
    QVariantList markets() const;
    QString marketStatus() const { return m_marketStatus; }
    QString stockStatus() const { return m_stockStatus; }
    QVariantMap navidromeStats() const { return m_navidromeStats; }
    QVariantList navidromeNowPlaying() const { return m_navidromeNowPlaying; }
    bool navidromeHistoryStale() const { return m_navidromeHistoryStale; }
    bool navidromePlaybackStale() const { return m_navidromePlaybackStale; }
    QString navidromeHistoryStatus() const { return m_navidromeHistoryStatus; }
    QString navidromePlaybackStatus() const { return m_navidromePlaybackStatus; }
    QVariantList codexLimits() const { return m_codexLimits; }
    QString codexStatus() const { return m_codexStatus; }
    bool codexStale() const { return m_codexStale; }
    int codexTodayPrompts() const { return m_codexTodayPrompts; }
    qlonglong codexTodayTokens() const { return m_codexTodayTokens; }
    int codexTodaySessions() const { return m_codexTodaySessions; }
    bool codexRefreshing() const { return m_codexRefreshing; }

    Q_INVOKABLE void toggleAudio();
    Q_INVOKABLE void refreshClocks();
    Q_INVOKABLE void refreshWeather();
    Q_INVOKABLE void openArticle(const QString &url) const;
    Q_INVOKABLE void refreshNews();
    Q_INVOKABLE void requestNewsImage(const QString &imageUrl, const QString &articleUrl);
    Q_INVOKABLE void refreshCodex();
    Q_INVOKABLE void refreshMarkets();
    Q_INVOKABLE void refreshWebcams();
    Q_INVOKABLE void selectWebcam(const QString &id);
    Q_INVOKABLE void refreshFlights();
    Q_INVOKABLE void selectFlight(const QString &hex);
    Q_INVOKABLE void refreshNavidromeHistory();
    Q_INVOKABLE void refreshNavidromePlayback();

signals:
    void audioMutedChanged();
    void clocksChanged();
    void weatherGridChanged();
    void newsChanged();
    void newsImagesChanged();
    void marketsChanged();
    void webcamsChanged();
    void webcamSelected(const QString &url, const QString &name, const QString &sourceType);
    void flightsChanged();
    void flightSelected(const QVariantMap &details);
    void navidromeChanged();
    void codexChanged();

private:
    void finishCryptoRequest(bool success);
    void finishStockRequest(bool success);
    void publishMarketState();
    void readNavidromeConfig();
    void updateCodex(bool force);
    void readCodexRecord();

    bool m_previewMode = false;
    bool m_networkEnabled = true;
    bool m_audioMuted = true;
    QVariantList m_clocks;
    QNetworkAccessManager m_network;
    QTimer m_newsTimer;
    QTimer m_weatherTimer;
    QTimer m_marketTimer;
    QVariantList m_newsItems;
    QVariantList m_newsFeedStatuses;
    QHash<QString, QVariantMap> m_weatherByCity;
    QString m_weatherStatus = QStringLiteral("Meteo in attesa");
    QString m_weatherUpdatedAt;
    QVariantList m_mapWeatherCities;
    QVariantList m_weatherGrid;
    QVariantList m_weatherTimes;
    QHash<QString, QVariantMap> m_marketData;
    QString m_marketStatus = QStringLiteral("Crypto in attesa");
    QString m_stockStatus = QStringLiteral("Azioni: API key Twelve Data da configurare");
    QString m_twelveDataApiKey;
    int m_cryptoPending = 0;
    bool m_cryptoHadError = false;
    QSet<QString> m_cryptoPricesUpdated;
    QSet<QString> m_cryptoSparklinesUpdated;
    int m_stockPending = 0;
    bool m_stockHadError = false;
    QSet<QString> m_stockQuotesUpdated;
    QSet<QString> m_stockSparklinesUpdated;
    bool m_usdToEurUpdatedThisCycle = false;
    double m_usdToEur = -1.0;
    QHash<QString, double> m_stockPricesUsd;
    QHash<QString, double> m_stockChanges;
    QHash<QString, QVariantList> m_stockSparklinesUsd;
    QHash<QString, bool> m_stockMarketOpen;
    QHash<QString, QString> m_stockQuoteTimes;
    QString m_usdToEurUpdatedAt;
    QHash<QString, QVariantMap> m_newsByLink;
    QHash<QString, QString> m_newsImageSources;
    QSet<QString> m_newsImageFailures;
    QHash<QString, QNetworkReply *> m_newsImageReplies;
    QString m_newsStatus = QStringLiteral("Fonti RSS in attesa");
    int m_newsPending = 0;
    bool m_newsHadError = false;
    bool m_newsHadSuccess = false;
    QString m_newsUpdatedAt;
    QFileSystemWatcher m_codexWatcher;
    QTimer m_codexDebounce;
    QString m_codexFile;
    QVariantList m_codexLimits;
    QString m_codexStatus = QStringLiteral("Plugin Codex non trovato");
    bool m_codexStale = false;
    int m_codexTodayPrompts = -1;
    qlonglong m_codexTodayTokens = -1;
    int m_codexTodaySessions = -1;
    QString m_codexUpdatedAt;
    QProcess m_codexUpdater;
    bool m_codexRefreshing = false;
    QFileSystemWatcher m_webcamWatcher;
    QTimer m_webcamDebounce;
    QString m_webcamFile;
    QVariantList m_webcams;
    QString m_webcamsStatus = QStringLiteral("Lista webcam di esempio");
    QTimer m_flightsTimer;
    QVariantList m_flights;
    QString m_flightsStatus = QStringLiteral("Traffico aereo in attesa");
    QString m_flightsUpdatedAt;
    QTimer m_navidromeHistoryTimer;
    QTimer m_navidromePlaybackTimer;
    QString m_navidromeBaseUrl = QStringLiteral("http://127.0.0.1:4533");
    QString m_navidromeDatabasePath;
    QString m_navidromeUsername;
    QString m_navidromePassword;
    QString m_navidromeApiKey;
    QVariantMap m_navidromeStats;
    QVariantList m_navidromeNowPlaying;
    QString m_navidromeHistoryStatus = QStringLiteral("Cronologia in attesa");
    QString m_navidromePlaybackStatus = QStringLiteral("Credenziali Navidrome da configurare");
    bool m_navidromeHistoryStale = true;
    bool m_navidromePlaybackStale = true;
    QString m_navidromeHistoryUpdatedAt;
    QString m_navidromePlaybackUpdatedAt;
};
