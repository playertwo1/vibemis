#pragma once

#include <QFile>
#include <QObject>
#include <QRect>
#include <QString>

class SystemProperties : public QObject
{
    Q_OBJECT

    friend class QuerySdlVideoThread;
    friend class RefreshDisplaysThread;

public:
    SystemProperties();

    Q_PROPERTY(bool hasHardwareAcceleration MEMBER hasHardwareAcceleration CONSTANT)
    Q_PROPERTY(bool rendererAlwaysFullScreen MEMBER rendererAlwaysFullScreen CONSTANT)
    Q_PROPERTY(bool isRunningWayland MEMBER isRunningWayland CONSTANT)
    Q_PROPERTY(bool isRunningXWayland MEMBER isRunningXWayland CONSTANT)
    Q_PROPERTY(QString displayServer MEMBER displayServer CONSTANT)
    Q_PROPERTY(bool isWow64 MEMBER isWow64 CONSTANT)
    Q_PROPERTY(QString friendlyNativeArchName MEMBER friendlyNativeArchName CONSTANT)
    Q_PROPERTY(bool hasDesktopEnvironment MEMBER hasDesktopEnvironment CONSTANT)
    Q_PROPERTY(bool hasBrowser MEMBER hasBrowser CONSTANT)
    Q_PROPERTY(bool hasDiscordIntegration MEMBER hasDiscordIntegration CONSTANT)
    Q_PROPERTY(QString unmappedGamepads MEMBER unmappedGamepads NOTIFY unmappedGamepadsChanged)
    Q_PROPERTY(QSize maximumResolution MEMBER maximumResolution CONSTANT)
    Q_PROPERTY(QString versionString MEMBER versionString CONSTANT)
    Q_PROPERTY(bool supportsHdr MEMBER supportsHdr CONSTANT)
    Q_PROPERTY(bool usesMaterial3Theme MEMBER usesMaterial3Theme CONSTANT)
    Q_PROPERTY(bool isSteamDeck MEMBER isSteamDeck CONSTANT)
    Q_PROPERTY(bool isRogXboxAlly READ isRogXboxAlly CONSTANT)
    Q_PROPERTY(bool hasVulkanHdr MEMBER hasVulkanHdr CONSTANT)

    Q_INVOKABLE void refreshDisplays();
    Q_INVOKABLE QRect getNativeResolution(int displayIndex);
    Q_INVOKABLE QRect getSafeAreaResolution(int displayIndex);
    Q_INVOKABLE int getRefreshRate(int displayIndex);

    // Run `tailscale status` in-app and return a short human-readable
    // status line (the device's tailnet IP if up, or an install/up hint) so the user can
    // confirm their tailnet from Settings without a terminal. Best-effort; never throws.
    Q_INVOKABLE QString checkTailscaleStatus();

    // Open a URL in the HOST browser with a CLEANED environment.
    // Qt.openUrlExternally spawns xdg-open/the browser with the AppImage's LD_LIBRARY_PATH
    // and Qt plugin paths inherited, so the host browser loads bundled libs and dies
    // silently — About/Help links "did nothing" on device. Use this from QML instead.
    Q_INVOKABLE bool openUrl(const QString& url);
    
    static bool isSteamDeckOrGamescope();
    static bool hasVulkanHdrSupport();

    bool isRogXboxAlly() const { return m_isRogXboxAlly; }

    /**
     * @brief Identify ASUS ROG Xbox Ally (RC73YA) from DMI board/product strings.
     */
    static bool isRogXboxAllyHardware(const QString& boardName, const QString& productName)
    {
        const QString board = boardName.trimmed();
        const QString product = productName.trimmed();
        if (board.contains(QStringLiteral("RC73YA"), Qt::CaseInsensitive) ||
            product.contains(QStringLiteral("RC73YA"), Qt::CaseInsensitive)) {
            return true;
        }
        return product.compare(QStringLiteral("ROG Xbox Ally"), Qt::CaseInsensitive) == 0;
    }

    /**
     * @brief Detect ASUS ROG Xbox Ally (RC73YA) on Linux via sysfs DMI attributes.
     */
    static bool isRogXboxAllyHardware()
    {
#ifdef Q_OS_LINUX
        auto readDmiField = [](const char* path) -> QString {
            QFile file(QString::fromLatin1(path));
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                return QString();
            }
            return QString::fromUtf8(file.readAll()).trimmed();
        };

        return isRogXboxAllyHardware(
            readDmiField("/sys/devices/virtual/dmi/id/board_name"),
            readDmiField("/sys/devices/virtual/dmi/id/product_name"));
#else
        return false;
#endif
    }

signals:
    void unmappedGamepadsChanged();

private:
    void querySdlVideoInfo();
    void querySdlVideoInfoInternal();
    void refreshDisplaysInternal();

    bool hasHardwareAcceleration;
    bool rendererAlwaysFullScreen;
    bool isRunningWayland;
    bool isRunningXWayland;
    QString displayServer;
    bool isWow64;
    QString friendlyNativeArchName;
    bool hasDesktopEnvironment;
    bool hasBrowser;
    bool hasDiscordIntegration;
    QString unmappedGamepads;
    QSize maximumResolution;
    QList<QRect> monitorNativeResolutions;
    QList<QRect> monitorSafeAreaResolutions;
    QList<int> monitorRefreshRates;
    QString versionString;
    bool supportsHdr;
    bool usesMaterial3Theme;
    bool isSteamDeck;
    bool m_isRogXboxAlly;
    bool hasVulkanHdr;
};

