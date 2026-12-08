// Unit tests for Quick Menu coordinate mapping and hit-testing
// (QuickMenuOverlayCoords in app/backend/quickmenumanager.h).
//
// Build (see tests/tests.pro, opt-in):
//   qmake6 tests/tests.pro CONFIG+=tests && make && ./overlay/tst_quickmenuhittest

#include <QtTest/QtTest>

#include "../../app/backend/quickmenumanager.h"
#include "../../app/streaming/video/overlayplacement.h"

class TstQuickMenuHitTest : public QObject
{
    Q_OBJECT

private slots:
    void overlaySizeScalesWithFloor()
    {
        // ROG Xbox Ally 7" 1080p panel -> 80% = 1536x864.
        QCOMPARE(QuickMenuOverlayCoords::overlaySizeForWindow(QSize(1920, 1080)),
                 QSize(1536, 864));

        // Steam Deck 1280x800 -> 80% = 1024x640.
        QCOMPARE(QuickMenuOverlayCoords::overlaySizeForWindow(QSize(1280, 800)),
                 QSize(1024, 640));

        // Small window clamps to the 640x480 floor.
        QCOMPARE(QuickMenuOverlayCoords::overlaySizeForWindow(QSize(720, 500)),
                 QSize(640, 480));

        // Invalid dimensions return an invalid size.
        QVERIFY(!QuickMenuOverlayCoords::overlaySizeForWindow(QSize(0, 1080)).isValid());
        QVERIFY(!QuickMenuOverlayCoords::overlaySizeForWindow(QSize(1920, -1)).isValid());
    }

    void overlayRectMatchesCenteredPlacement()
    {
        const QSize win(1920, 1080);
        const QSize overlay = QuickMenuOverlayCoords::overlaySizeForWindow(win);
        const QRectF rect = QuickMenuOverlayCoords::overlayRectInWindow(win, overlay);
        const OverlayPlacement::Point p = OverlayPlacement::centered(
            win.width(), win.height(), overlay.width(), overlay.height());

        QCOMPARE(rect.x(), static_cast<qreal>(p.x));
        QCOMPARE(rect.y(), static_cast<qreal>(p.y));
        QCOMPARE(rect.x(), 192.0);
        QCOMPARE(rect.y(), 108.0);
        QCOMPARE(rect.width(), 1536.0);
        QCOMPARE(rect.height(), 864.0);

        // Oversized overlay clamps top-left to (0, 0), matching OverlayPlacement.
        const QRectF oversized = QuickMenuOverlayCoords::overlayRectInWindow(
            QSize(1280, 800), QSize(1400, 900));
        QCOMPARE(oversized.topLeft(), QPointF(0.0, 0.0));
        QCOMPARE(oversized.size(), QSizeF(1400.0, 900.0));

        QVERIFY(QuickMenuOverlayCoords::overlayRectInWindow(QSize(0, 800), overlay).isEmpty());
        QVERIFY(QuickMenuOverlayCoords::overlayRectInWindow(win, QSize(0, 0)).isEmpty());
    }

    void windowPointHitTestInsideAndOutside()
    {
        const QSize win(1920, 1080);
        const QSize overlay(1536, 864); // centered at (192, 108)..(1728, 972)

        // Exact center
        const auto center = QuickMenuOverlayCoords::mapWindowPointToMenu(960.0, 540.0, win, overlay);
        QVERIFY(center.inside);
        QCOMPARE(center.localPos, QPointF(768.0, 432.0));

        // Top-left inclusive corner
        const auto topLeft = QuickMenuOverlayCoords::mapWindowPointToMenu(192.0, 108.0, win, overlay);
        QVERIFY(topLeft.inside);
        QCOMPARE(topLeft.localPos, QPointF(0.0, 0.0));

        // Bottom-right last pixel inside
        const auto bottomRightIn = QuickMenuOverlayCoords::mapWindowPointToMenu(1727.0, 971.0, win, overlay);
        QVERIFY(bottomRightIn.inside);
        QCOMPARE(bottomRightIn.localPos, QPointF(1535.0, 863.0));

        // Bottom-right exclusive boundary -> outside
        const auto bottomRightOut = QuickMenuOverlayCoords::mapWindowPointToMenu(1728.0, 972.0, win, overlay);
        QVERIFY(!bottomRightOut.inside);

        // Margins outside the Quick Menu
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(191.5, 540.0, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(1728.5, 540.0, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(960.0, 107.5, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(960.0, 972.5, win, overlay).inside);

        // Outside the window even with oversized overlay
        const QSize smallWin(600, 400);
        const QSize minOverlay(640, 480);
        QVERIFY(QuickMenuOverlayCoords::mapWindowPointToMenu(100.0, 100.0, smallWin, minOverlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(610.0, 100.0, smallWin, minOverlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapWindowPointToMenu(-1.0, 100.0, smallWin, minOverlay).inside);
    }

    void normalizedTouchHitTestInsideAndOutside()
    {
        const QSize win(1920, 1080);
        const QSize overlay(1536, 864); // occupies [0.10, 0.90) x [0.10, 0.90)

        const auto center = QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.5, 0.5, win, overlay);
        QVERIFY(center.inside);
        QCOMPARE(center.localPos, QPointF(768.0, 432.0));

        const auto topLeft = QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.10, 0.10, win, overlay);
        QVERIFY(topLeft.inside);
        QCOMPARE(topLeft.localPos, QPointF(0.0, 0.0));

        // Margins outside (10% borders on each edge)
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.05, 0.50, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.95, 0.50, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.50, 0.05, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.50, 0.95, win, overlay).inside);

        // Out-of-bounds drag coordinates
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(-0.02, 0.50, win, overlay).inside);
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(1.02, 0.50, win, overlay).inside);

        // Invalid window size
        QVERIFY(!QuickMenuOverlayCoords::mapNormalizedPointToMenu(0.5, 0.5, QSize(), overlay).inside);
    }
};

QTEST_APPLESS_MAIN(TstQuickMenuHitTest)
#include "tst_quickmenuhittest.moc"
