#pragma once

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QtGlobal>

// Pure, dependency-free coordinate conversion and hit-test helpers for the
// Quick Menu overlay. Shared by QuickMenuManager and the headless unit tests
// in tests/overlay/ without pulling in QQmlEngine, OpenGL, SDL, or Session.
namespace QuickMenuOverlayCoords {

struct HitTestResult
{
    bool inside = false;
    QPointF localPos;
};

// Matches QuickMenuManager::setWindowGeometry(): 80% of the window size, floored at 640x480.
inline QSize overlaySizeForWindow(const QSize &windowSize)
{
    if (!windowSize.isValid() || windowSize.width() <= 0 || windowSize.height() <= 0) {
        return QSize();
    }
    return QSize(qMax(640, (windowSize.width() * 8) / 10),
                 qMax(480, (windowSize.height() * 8) / 10));
}

// Centered rectangle of the Quick Menu overlay inside the window client area,
// matching OverlayPlacement::centered() and the sdlvid/eglvid/vaapi/plvk renderers.
// Clamps top-left to (0, 0) if the overlay exceeds the window.
inline QRectF overlayRectInWindow(const QSize &windowSize, const QSize &overlaySize)
{
    if (!windowSize.isValid() || windowSize.width() <= 0 || windowSize.height() <= 0 ||
        !overlaySize.isValid() || overlaySize.width() <= 0 || overlaySize.height() <= 0) {
        return QRectF();
    }

    const qreal originX = qMax<qreal>(0.0, (windowSize.width() - overlaySize.width()) / 2.0);
    const qreal originY = qMax<qreal>(0.0, (windowSize.height() - overlaySize.height()) / 2.0);
    return QRectF(originX, originY, overlaySize.width(), overlaySize.height());
}

// Converts window-client coordinates (winX, winY) to offscreen QQuickWindow local
// coordinates and hit-tests against the rendered Quick Menu overlay rect.
inline HitTestResult mapWindowPointToMenu(double winX, double winY,
                                          const QSize &windowSize,
                                          const QSize &overlaySize)
{
    HitTestResult result;
    const QRectF menuRect = overlayRectInWindow(windowSize, overlaySize);
    if (menuRect.isEmpty()) {
        return result;
    }

    result.localPos = QPointF(winX - menuRect.x(), winY - menuRect.y());

    const bool inWindow = (winX >= 0.0 && winX < windowSize.width() &&
                           winY >= 0.0 && winY < windowSize.height());
    const bool inOverlay = (result.localPos.x() >= 0.0 && result.localPos.x() < overlaySize.width() &&
                            result.localPos.y() >= 0.0 && result.localPos.y() < overlaySize.height());
    result.inside = inWindow && inOverlay;
    return result;
}

// Converts normalized window coordinates (normX, normY in [0, 1]) to offscreen
// QQuickWindow local coordinates and hit-tests against the rendered Quick Menu rect.
inline HitTestResult mapNormalizedPointToMenu(double normX, double normY,
                                              const QSize &windowSize,
                                              const QSize &overlaySize)
{
    if (!windowSize.isValid() || windowSize.width() <= 0 || windowSize.height() <= 0) {
        return HitTestResult{};
    }
    return mapWindowPointToMenu(normX * windowSize.width(),
                                normY * windowSize.height(),
                                windowSize,
                                overlaySize);
}

} // namespace QuickMenuOverlayCoords

#ifndef QUICKMENU_PURE_COORDS_ONLY

#include <QObject>
#include <QQmlEngine>

#include <atomic>

class NvComputer;
class NvHTTP;
#include "backend/servercommandmanager.h"
class ClipboardManager;

// Forward declarations for the offscreen QML → surface render pipeline.
QT_BEGIN_NAMESPACE
class QWindow;
class QQuickItem;
class QQuickWindow;
class QQuickRenderControl;
class QQmlComponent;
class QOpenGLContext;
class QOffscreenSurface;
class QOpenGLFramebufferObject;
class QTimer;
QT_END_NAMESPACE

/**
 * @brief Manages the Quick Menu overlay system
 *
 * The Quick Menu is rendered from QML offscreen (via QQuickRenderControl into an
 * OpenGL framebuffer), read back to an RGBA SDL_Surface, and published to the
 * OverlayManager as the OverlayQuickMenu overlay type. Every video renderer
 * (EGL, SDL, VAAPI) already composites OverlayManager surfaces into the stream,
 * so the menu appears correctly in SteamOS Game Mode (Gamescope) — unlike the
 * previous QQuickView approach, which relied on a separate OS window that
 * Gamescope does not composite.
 *
 * Input (gamepad/keyboard navigation) is injected as synthetic Qt key events into
 * the offscreen QQuickWindow via injectKey(), since the window is never shown and
 * therefore never holds OS keyboard focus.
 */
class QuickMenuManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isVisible READ isVisible WRITE setVisible NOTIFY visibilityChanged)
    Q_PROPERTY(bool hasServerCommands READ hasServerCommands NOTIFY serverCommandsChanged)
    Q_PROPERTY(bool isFullscreen READ isFullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(bool isMouseCaptured READ isMouseCaptured NOTIFY mouseCaptureChanged)
    Q_PROPERTY(bool isKeyboardCaptured READ isKeyboardCaptured NOTIFY keyboardCaptureChanged)
    Q_PROPERTY(bool isStatsVisible READ isStatsVisible NOTIFY statsVisibilityChanged)
    Q_PROPERTY(ServerCommandManager* serverCommandManager READ serverCommandManager CONSTANT)
    QML_ELEMENT

public:
    explicit QuickMenuManager(QObject *parent = nullptr);
    ~QuickMenuManager();

    // Property getters
    bool isVisible() const { return m_isVisible; }
    bool hasServerCommands() const;
    bool isFullscreen() const;
    bool isMouseCaptured() const;
    bool isKeyboardCaptured() const;
    bool isStatsVisible() const;

    // Menu management
    Q_INVOKABLE void setVisible(bool visible);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void show();
    Q_INVOKABLE void hide();

    // Inject a navigation key (a Qt::Key value) into the offscreen menu. Called from
    // the SDL input thread via QueuedConnection; safe to call when the menu is hidden
    // (it is simply ignored).
    Q_INVOKABLE void injectKey(int qtKey);

    // Inject a navigation key AND start auto-repeat (SDL sends no key-repeat for
    // held gamepad buttons/sticks, so holding a direction would otherwise move the selection
    // exactly once). Repeats the key until stopNavRepeat(qtKey) is called or the menu hides.
    // Called from the SDL input thread (d-pad press / left-stick edge) via QueuedConnection.
    Q_INVOKABLE void injectNavKey(int qtKey);
    Q_INVOKABLE void stopNavRepeat(int qtKey);

    // Pure coordinate mapping and hit-test helpers for translating window/normalized
    // pointer positions into offscreen m_quickWindow coordinates.
    static QRectF overlayRectInWindow(const QSize &windowSize, const QSize &overlaySize);
    static QuickMenuOverlayCoords::HitTestResult mapWindowPointToMenu(double winX, double winY,
                                                                      const QSize &windowSize,
                                                                      const QSize &overlaySize);
    static QuickMenuOverlayCoords::HitTestResult mapNormalizedPointToMenu(double normX, double normY,
                                                                          const QSize &windowSize,
                                                                          const QSize &overlaySize);

    QuickMenuOverlayCoords::HitTestResult mapWindowPoint(double winX, double winY,
                                                         const QSize &windowSizeOverride = QSize()) const;
    QuickMenuOverlayCoords::HitTestResult mapNormalizedPoint(double normX, double normY,
                                                             const QSize &windowSizeOverride = QSize()) const;

    // Thread-safe pointer/touch/wheel event injection called from the SDL input thread
    // via Qt::QueuedConnection. Events inside the menu deliver synthetic QMouseEvent /
    // QWheelEvent to m_quickWindow and re-render; a press outside closes the menu via hide().
    Q_INVOKABLE void injectTouchPointerEvent(int qEventType, double normX, double normY,
                                             int windowWidth = 0, int windowHeight = 0);
    Q_INVOKABLE void injectMousePointerEvent(int qEventType, int winX, int winY,
                                             int qtMouseButton,
                                             int windowWidth = 0, int windowHeight = 0);
    Q_INVOKABLE void injectMouseWheelEvent(int winX, int winY,
                                           double angleDeltaX, double angleDeltaY,
                                           int windowWidth = 0, int windowHeight = 0);

    // Deliver typed text into the offscreen menu's focused TextField
    // (called from the SDL keyboard handler when text input is active), and send an
    // assembled string to the host as UTF-8 text via LiSendUtf8TextEvent.
    Q_INVOKABLE void injectText(const QString& text);
    Q_INVOKABLE void sendText(const QString& text);

    // True while the Quick Menu's on-screen text field has focus. Set from QML; read by
    // the SDL keyboard handler so it forwards printable characters instead of swallowing
    // them. Atomic — written on the Qt main thread, read on the SDL input thread.
    bool isTextInputActive() const { return m_textInputActive; }
    Q_INVOKABLE void setTextInputActive(bool active) { m_textInputActive = active; }

    // Open the Quick Menu directly into its text-send view.
    // (The overlay KBD button now points at openSteamKeyboard(); the
    // text-send view stays reachable via the Quick Menu's "Type text" row.)
    Q_INVOKABLE void openTextSend();

    // Request the SteamOS on-screen keyboard over the stream via
    // the steam://open/keyboard URL (SDL_OpenURL first, QDesktopServices fallback).
    // Toasts the outcome; degrades to "Steam not available" when neither works.
    Q_INVOKABLE void openSteamKeyboard();

    // Mirror a touch-mode flip made live by the SDL input thread
    // (the overlay's TOUCH-MODE button) into the persisted preference and toast the
    // new mode name. The input thread owns the live m_AbsoluteTouchMode flip; this
    // only handles the pref + UI side, on the Qt main thread.
    Q_INVOKABLE void commitTouchMode(bool absoluteTouchMode);

    // Live-toggle the on-screen touch controls overlay. Flips and
    // persists StreamingPreferences::enableTouchOverlay and applies the new state to
    // the current session's overlays immediately.
    Q_INVOKABLE void toggleTouchOverlay();

    // Action handlers
    Q_INVOKABLE void executeAction(const QString &action);
    Q_INVOKABLE void disconnect();
    Q_INVOKABLE void quit();
    Q_INVOKABLE void executeServerCommand(const QString &command);
    Q_INVOKABLE void showToast(const QString &message);
    Q_INVOKABLE void uploadClipboard();
    Q_INVOKABLE void fetchClipboard();
    Q_INVOKABLE void toggleStats();
    Q_INVOKABLE void toggleMouseCapture();
    Q_INVOKABLE void toggleKeyboardCapture();
    Q_INVOKABLE void toggleFullscreen();
    Q_INVOKABLE void sendSpecialKey(const QString &action);
    Q_INVOKABLE void pasteClipboard();
    Q_INVOKABLE void showStreamInfo();

    // Integration with other managers
    void setServerCommandManager(ServerCommandManager *manager);
    void setClipboardManager(ClipboardManager *manager);

    // Window management (hooks from Session; tracks window geometry for overlay
    // sizing and pointer hit-testing).
    void setWindow(QWindow *window);
    void setWindowGeometry(int x, int y, int width, int height);
    QRect windowGeometry() const { return m_windowGeometry; }
    QSize overlaySize() const { return m_overlaySize; }

    ServerCommandManager* serverCommandManager() const { return m_serverCommandManager; }

signals:
    void visibilityChanged();
    void serverCommandsChanged();
    void fullscreenChanged();
    void mouseCaptureChanged();
    void keyboardCaptureChanged();
    void statsVisibilityChanged();

    // Action signals
    void disconnectRequested();
    void quitRequested();
    void serverCommandsRequested();
    void clipboardUploadRequested();
    void clipboardFetchRequested();
    void statsToggleRequested();
    void mouseCaptureToggleRequested();
    void keyboardCaptureToggleRequested();
    void fullscreenToggleRequested();

private slots:
    void onServerCommandsChanged();
    void onFullscreenChanged();
    void onMouseCaptureChanged();
    void onKeyboardCaptureChanged();
    void onStatsVisibilityChanged();
    void renderToSurface();
    void onNavRepeat();   // fires the held nav key on the auto-repeat cadence

private:
    bool initOverlayRenderer();
    void teardownOverlayRenderer();
    void sendKeyCombo(int keyCombo);
    QSize effectiveWindowSize(const QSize &windowSizeOverride) const;
    void deliverPointerEvent(int qEventType, double winX, double winY,
                             Qt::MouseButton button, const QSize &windowSizeOverride);

    // Read from the SDL input thread (gamepad/keyboard intercepts)
    // while written on the Qt main thread — must be atomic.
    std::atomic<bool> m_isVisible;
    std::atomic<bool> m_textInputActive{false};

    ServerCommandManager *m_serverCommandManager;
    ClipboardManager *m_clipboardManager;

    // State tracking
    bool m_isFullscreen;
    bool m_isMouseCaptured;
    bool m_isKeyboardCaptured;
    bool m_isStatsVisible;

    // Offscreen QML → surface render pipeline (all used on the Qt main thread).
    QOpenGLContext *m_glContext;
    QOffscreenSurface *m_offscreenSurface;
    QQuickRenderControl *m_renderControl;
    QQuickWindow *m_quickWindow;
    QQmlEngine *m_qmlEngine;
    QQmlComponent *m_qmlComponent;
    QQuickItem *m_rootItem;
    QOpenGLFramebufferObject *m_fbo;
    QTimer *m_renderTimer;
    QRect m_windowGeometry;
    QSize m_overlaySize;
    bool m_overlayReady;
    Qt::MouseButtons m_pressedMouseButtons;
    bool m_pointerDragInMenu;

    // Gamepad nav auto-repeat. m_navRepeatKey is the Qt::Key currently held (0 = none);
    // all access is on the Qt main thread (queued from the SDL thread), so no atomic is needed.
    QTimer *m_navRepeatTimer;
    int m_navRepeatKey;
};

#endif // QUICKMENU_PURE_COORDS_ONLY
