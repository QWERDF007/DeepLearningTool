#include "data/DataDef.h"
#include "data/MaskEditSession.h"

#include <QImage>
#include <QTemporaryDir>
#include <QTest>
using namespace dltool::data;

class MaskEditSessionTest : public QObject
{
    Q_OBJECT
private slots:

    void historyAndFlood()
    {
        MaskEditSession s;
        QVERIFY(s.beginNewMask(1, {}, 32, 24));
        QVERIFY(!s.applyFloodFill({0, 0}));
        s.setBrushSize(1);
        s.beginStroke({2, 2});
        s.continueStroke({15, 2});
        s.continueStroke({15, 15});
        s.continueStroke({2, 15});
        s.continueStroke({2, 2});
        s.endStroke();
        auto edge = s.pixelCount();
        QVERIFY(s.applyFloodFill({7, 7}));
        QVERIFY(s.pixelCount() > edge);
        QVERIFY(s.undo());
        QCOMPARE(s.pixelCount(), edge);
        QVERIFY(s.undo());
        QVERIFY(!s.dirty());
        QVERIFY(s.redo());
        QVERIFY(!s.buildCommitData().isEmpty());
    }

    void seedsUseRealImageAndHistoryIsBounded()
    {
        QTemporaryDir dir;
        auto          path = dir.filePath("真实 图像.png");
        QImage        image(100, 100, QImage::Format_RGB32);
        image.fill(Qt::black);
        for (int y = 30; y < 70; ++y)
            for (int x = 30; x < 70; ++x) image.setPixelColor(x, y, Qt::white);
        QVERIFY(image.save(path));
        MaskEditSession s;
        QVERIFY(s.beginNewMask(1, path, 100, 100));
        s.setSubTool(4);
        s.beginStroke({50, 50});
        s.endStroke();
        QVERIFY(!s.hasWatershedPreview());
        s.beginStroke({10, 10}, true);
        s.endStroke();
        QVERIFY(s.hasWatershedPreview());
        QVERIFY(!s.dirty());
        QVERIFY(s.buildCommitData().isEmpty());
        QVERIFY(s.applyWatershedPreview());
        QVERIFY(s.pixelCount() > 1300);
        QVERIFY(s.undo());
        QVERIFY(!s.dirty());
        s.setBrushSize(1);
        s.setSubTool(0);
        for (int i = 0; i < 35; ++i)
        {
            s.beginStroke({double(i), 3});
            s.endStroke();
        }
        int steps = 0;
        while (s.undo()) ++steps;
        QCOMPARE(steps, 30);
        QCOMPARE(s.pixelCount(), 5);
    }

    void squareBrushShiftAndWheelUseImagePixels()
    {
        MaskEditSession s;
        QVERIFY(s.beginNewMask(1, {}, 64, 32));
        s.setBrushShape(LabelCanvasEnums::SquareBrush);
        s.setBrushSize(4);
        s.beginStroke({8, 8});
        s.endStroke();
        QCOMPARE(s.pixelCount(), 16);
        s.beginStroke({40, 8}, false, true);
        s.endStroke();
        for (int x = 8; x <= 40; ++x) QVERIFY(s.workingMask().at<uchar>(8, x));
        s.setSubTool(LabelCanvasEnums::EraserTool);
        s.beginStroke({20, 8});
        s.endStroke();
        QCOMPARE(s.workingMask().at<uchar>(8, 20), uchar(0));
        s.setBrushSize(1);
        s.adjustBrushSizeByWheel(-120);
        QCOMPARE(s.brushSize(), 1);
        s.setBrushSize(30);
        s.adjustBrushSizeByWheel(120);
        QCOMPARE(s.brushSize(), 35);
        s.setBrushSize(200);
        s.adjustBrushSizeByWheel(120);
        QCOMPARE(s.brushSize(), 200);
    }

    void snappingBrushUsesUnicodeSourceAndCanErase()
    {
        QTemporaryDir directory;
        const auto    file = directory.filePath("中文 边缘.png");
        QImage        image(96, 80, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 0; y < 80; ++y)
            for (int x = 48; x < 96; ++x) image.setPixelColor(x, y, Qt::black);
        QVERIFY(image.save(file));
        MaskEditSession s;
        QVERIFY(s.beginNewMask(1, file, 96, 80));
        s.setSubTool(LabelCanvasEnums::SnappingBrushTool);
        s.setBrushSize(22);
        s.beginStroke({44, 40});
        s.endStroke();
        const auto drawn = s.pixelCount();
        QVERIFY(drawn > 0);
        QCOMPARE(s.workingMask().at<uchar>(40, 52), uchar(0));
        s.setTemporaryErase(true);
        s.beginStroke({44, 40});
        s.endStroke();
        QVERIFY(s.pixelCount() < drawn);
        QVERIFY(s.undo());
        QCOMPARE(s.pixelCount(), drawn);
    }

    void editRoundTrip()
    {
        MaskEditSession s;
        QVERIFY(s.beginNewMask(1, {}, 30, 30));
        s.setBrushSize(3);
        s.beginStroke({8, 8});
        s.endStroke();
        auto blob = s.buildCommitData().value("mask_blob").toByteArray();
        s.endSession();
        QVERIFY(s.beginEditMask(4, 1, {}, 30, 30, blob));
        QVERIFY(!s.dirty());
        s.setTemporaryErase(true);
        s.beginStroke({8, 8});
        s.endStroke();
        QCOMPARE(s.pixelCount(), 0);
        QVERIFY(s.undo());
        QVERIFY(!s.dirty());
    }
};
QTEST_GUILESS_MAIN(MaskEditSessionTest)
#include "test_MaskEditSession.moc"
