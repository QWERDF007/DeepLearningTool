#include "LabelUiProjectFixture.h"
#include "data/DataDef.h"
#include "data/DatasetIO.h"
#include "data/Images.h"
#include "data/LabelClasses.h"
#include "data/MaskEditSession.h"
#include "ui/SignalHelper.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>

using namespace dltool::data;
using testing::SampleProjectFixture;

class TestMaskCanvasUiFlow : public QObject
{
    Q_OBJECT
private slots:

    void initTestCase()
    {
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    }

    void shapeActionsPreservePrimaryAndInheritedTags()
    {
        SampleProjectFixture f;
        QVERIFY(f.init(dltool::core::DeepLearningMethod::Segmentation));
        auto &m     = *f.data_manager;
        auto  first = f.label_ids[0], last = f.label_ids[17];
        m.addTagClass("复核");
        std::vector<int64_t>              tags;
        std::vector<QString>              names;
        std::vector<std::vector<uint8_t>> extra;
        QString                           err;
        QVERIFY(f.database->getAllTagClasses(tags, names, extra, err));
        QVERIFY(m.replaceLabelsTag({first}, tags.back()));
        QVERIFY(!m.mergeSelectedLabels({first, f.label_ids[18]}));
        QVERIFY(!m.mergeSelectedLabels({f.label_ids[18], f.label_ids[19]}));
        QVERIFY(m.convertLabelsToMask({first}));
        QVERIFY(m.mergeSelectedLabels({first, last}));
        QVERIFY(!m.labelSource()->getLabelInstance(last));
        auto merged = m.labelData(first);
        QCOMPARE(merged.value("region_kind").toString(), QString("mask"));
        QVERIFY(m.splitMaskLabel(first));
        auto ids = m.labelSource()->getImageLabelIds(f.image_ids[0]);
        QCOMPARE(ids.size(), size_t(18));
        auto child = *std::max_element(ids.cbegin(), ids.cend());
        QVERIFY(child != first);
        QCOMPARE(m.labelSource()->getLabelInstance(child)->tagIds(),
                 m.labelSource()->getLabelInstance(first)->tagIds());
        auto *geometry = dynamic_cast<const SegLabelData_t *>(m.labelSource()->getLabelInstance(child)->data().get());
        QVERIFY(geometry && geometry->isMask());
        QVERIFY(!geometry->mask().toPolygons().empty());
        QSignalSpy writeErrors(dltool::ui::SignalHelper::getInstance(), &dltool::ui::SignalHelper::error);
        const bool converted = m.convertLabelsToPolygon({child});
        QVERIFY2(converted, writeErrors.isEmpty() ? "conversion rejected before writing"
                                                  : qPrintable(writeErrors.first().at(1).toString()));
        QCOMPARE(m.labelData(child).value("region_kind").toString(), QString("polygon"));
    }

    void toolbarActionsFollowSelectionAndGeometry()
    {
        SampleProjectFixture f;
        QVERIFY(f.init(dltool::core::DeepLearningMethod::Segmentation));
        auto &m      = *f.data_manager;
        auto *images = m.imageInstances();
        images->selection()->setCurrentIndex(images->index(images->findRowByImageId(f.image_ids[0]), 0),
                                             QItemSelectionModel::ClearAndSelect);
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        engine.rootContext()->setContextProperty("manager", &m);
        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import dltool.data
            ApplicationWindow {
                width: 800; height: 480; visible: true
                SegmentationLabelCanvas { id: view; anchors.fill: parent; dataManager: manager }
                LabelTSidebar { anchors.top: parent.top; width: parent.width; height: 42; canvas: view }
            })",
                        QUrl("qrc:/shapeToolbar.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *toMask    = window->findChild<QQuickItem *>("toMaskButton");
        auto *toPolygon = window->findChild<QQuickItem *>("toPolygonButton");
        auto *merge     = window->findChild<QQuickItem *>("mergeButton");
        auto *split     = window->findChild<QQuickItem *>("splitButton");
        QVERIFY2(toMask && toPolygon && merge && split, "Four direct shape actions are required");
        QVERIFY(!toMask->isVisible());
        QAbstractItemModel *labels    = m.imageLabelsList();
        auto               *selection = m.imageLabelsList()->selection();
        auto                select    = [&](int row, QItemSelectionModel::SelectionFlags flags)
        {
            selection->select(labels->index(row, 0), flags | QItemSelectionModel::Rows);
        };
        auto click = [&](QQuickItem *button)
        {
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
        };
        select(0, QItemSelectionModel::ClearAndSelect);
        QTRY_VERIFY(toMask->isVisible() && toMask->isEnabled());
        const auto first = labels->data(labels->index(0, 0), ImageLabelsListModel::LabelIdRole).toLongLong();
        QVERIFY(!toPolygon->isEnabled() && !merge->isEnabled() && !split->isEnabled());
        click(toMask);
        QTRY_COMPARE(m.labelData(first).value("region_kind").toString(), QString("mask"));
        QTRY_VERIFY(toPolygon->isEnabled() && split->isEnabled() && !toMask->isEnabled());
        click(toPolygon);
        QTRY_VERIFY(toMask->isEnabled() && !split->isEnabled());
        select(17, QItemSelectionModel::Select);
        QTRY_VERIFY(merge->isEnabled());
        click(merge);
        QTRY_COMPARE(labels->rowCount(), 17);
        select(0, QItemSelectionModel::ClearAndSelect);
        QTRY_VERIFY(split->isEnabled());
        click(split);
        QTRY_COMPARE(labels->rowCount(), 18);
        images->selection()->setCurrentIndex(images->index(images->findRowByImageId(f.image_ids[1]), 0),
                                             QItemSelectionModel::ClearAndSelect);
        select(0, QItemSelectionModel::ClearAndSelect);
        select(1, QItemSelectionModel::Select);
        QTRY_VERIFY(toMask->isVisible() && !merge->isEnabled());
        QTest::keyClick(window, Qt::Key_F4);
        QTRY_VERIFY(!toMask->isVisible());
        auto *seedButton = window->findChild<QQuickItem *>("seedToolButton");
        auto *fillButton = window->findChild<QQuickItem *>("fillToolButton");
        QVERIFY(seedButton && fillButton && seedButton->isVisible() && fillButton->isVisible());
        auto *session = window->findChild<MaskEditSession *>();
        QVERIFY(session);
        click(seedButton);
        QCOMPARE(session->subTool(), int(LabelCanvasEnums::WatershedSeedTool));
        click(fillButton);
        QCOMPARE(session->subTool(), int(LabelCanvasEnums::FloodFillTool));
    }

    void reviewThumbnailAlignsWithPhotographedCrack_data()
    {
        QTest::addColumn<QSize>("viewport");
        QTest::newRow("wide") << QSize(400, 250);
        QTest::newRow("tall") << QSize(230, 420);
    }

    void reviewThumbnailAlignsWithPhotographedCrack()
    {
        QFETCH(QSize, viewport);
        const QString        assets = QStringLiteral(DLT_SOURCE_DIR "/tests/assets/model/");
        const QString        defect = QStringLiteral("MT_Crack/exp2_num_116527");
        SampleProjectFixture f;
        QVERIFY(f.init(dltool::core::DeepLearningMethod::AnomalyDetection, assets + "images/" + defect + ".jpg"));
        auto reference = QImage(assets + "masks/" + defect + ".png").convertToFormat(QImage::Format_Grayscale8);
        QVERIFY(!reference.isNull());
        const cv::Mat mask(reference.height(), reference.width(), CV_8U, reference.bits(), reference.bytesPerLine());
        const auto    rle = dltool::common::MaskRle::fromCvMat(mask);
        auto         &m   = *f.data_manager;
        QVERIFY(m.addLabel(f.image_ids.front(), f.class_ids.front(), DatasetIO::maskToLabelData(rle)));
        auto                  ids = m.labelSource()->getImageLabelIds(f.image_ids.front());
        const auto            id  = *std::max_element(ids.begin(), ids.end());
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        m.initializeQmlEngine(&engine);
        engine.rootContext()->setContextProperty("testId", QVariant::fromValue<qint64>(id));
        engine.rootContext()->setContextProperty("geometry", m.labelData(id));
        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import dltool.data
            import dltool.core
            ApplicationWindow {
                visible: true
                property bool loaded: thumb.imageLoaded
                LabelInstanceThumbnail { id: thumb; objectName: "reviewThumbnail"; anchors.fill: parent; labelId: testId; labelData: geometry;
                    method: DeepLearningMethod.AnomalyDetection; borderColor: "#ff007f" }
            })",
                        QUrl("qrc:/maskReview.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
        QVERIFY(window);
        window->resize(viewport);
        auto *thumbnail = window->findChild<QQuickItem *>("reviewThumbnail");
        QVERIFY(thumbnail);
        const int margin = thumbnail->property("margin").toInt() + qRound(thumbnail->property("padding").toDouble());
        thumbnail->setProperty("fillOpacity", 1.0);
        QTRY_VERIFY(window->property("loaded").toBool());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const QImage frame = window->grabWindow();
        QVERIFY(!frame.isNull());
        const auto captureDir = qEnvironmentVariable("DLT_MASK_EVIDENCE_DIR");
        if (!captureDir.isEmpty())
            QVERIFY(frame.save(QDir(captureDir).filePath(QString("review-%1.png").arg(viewport.width()))));
        const QRect  crop  = rle.pixelBounds().adjusted(-margin, -margin, margin, margin);
        const double scale = std::min(double(frame.width()) / crop.width(), double(frame.height()) / crop.height());
        const double left  = (frame.width() - crop.width() * scale) / 2,
                     top   = (frame.height() - crop.height() * scale) / 2;
        int marked = 0, correct = 0, expected = 0;
        for (int y = 0; y < crop.height(); ++y)
            for (int x = 0; x < crop.width(); ++x)
            {
                const auto pixel      = frame.pixelColor(int(left + (x + 0.5) * scale), int(top + (y + 0.5) * scale));
                const bool colored    = pixel.red() > pixel.green() + 100;
                const bool foreground = reference.constScanLine(y + crop.y())[x + crop.x()] != 0;
                marked += colored;
                expected += foreground;
                correct += colored && foreground;
            }
        qInfo() << "review mask pixels, expected/rendered/matched:" << expected << marked << correct;
        QVERIFY(correct >= expected * 0.98 && correct >= marked * 0.98);
    }

    void maskCanvasKeepsDraftUntilChosenAndCommitsToSqlite_data()
    {
        QTest::addColumn<int>("method");
        QTest::newRow("segmentation") << int(dltool::core::DeepLearningMethod::Segmentation);
        QTest::newRow("anomaly") << int(dltool::core::DeepLearningMethod::AnomalyDetection);
    }

    void maskCanvasKeepsDraftUntilChosenAndCommitsToSqlite()
    {
        QFETCH(int, method);
        SampleProjectFixture f;
        const auto           photo = qEnvironmentVariable(
            "DLT_MASK_TEST_IMAGE",
            QStringLiteral(DLT_SOURCE_DIR "/tests/assets/model/images/MT_Crack/exp2_num_249619.jpg"));
        QVERIFY2(QFileInfo::exists(photo), qPrintable(photo));
        QVERIFY(f.init(method, photo));
        auto &m      = *f.data_manager;
        auto *images = m.imageInstances();
        images->selection()->setCurrentIndex(images->index(images->findRowByImageId(f.image_ids[0]), 0),
                                             QItemSelectionModel::ClearAndSelect);
        auto *classes = m.labelClasses();
        classes->selection()->setCurrentIndex(classes->index(0, 0), QItemSelectionModel::ClearAndSelect);
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR));
        engine.addImportPath(QStringLiteral(DLT_BUILD_DIR "/qml"));
        engine.rootContext()->setContextProperty("manager", &m);
        engine.rootContext()->setContextProperty("anomaly",
                                                 method == int(dltool::core::DeepLearningMethod::AnomalyDetection));
        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import dltool.data
            ApplicationWindow {
                width: 840; height: 600; visible: true
                property bool loaded: view.item?.imageView.image.status === Image.Ready
                readonly property real imageScale: view.item?.imageView.image.scale ?? 0
                readonly property bool centered: loaded && Math.abs(view.item.imageView.image.x + view.item.imageView.image.width * view.item.imageView.image.scale / 2 - width / 2) < 1 && Math.abs(view.item.imageView.image.y + view.item.imageView.image.height * view.item.imageView.image.scale / 2 - height / 2) < 1
                Component { id: segmentation; SegmentationLabelCanvas { dataManager: manager } }
                Component { id: anomalyView; AnomalyLabelCanvas { dataManager: manager } }
                Loader { id: view; anchors.fill: parent; sourceComponent: anomaly ? anomalyView : segmentation }
                function requestExit() { view.item.setToolMode(LabelCanvasEnums.SelectTool) }
                function resume() { view.item.maskEditor.finishLeave(true) }
                function discard() { view.item.maskEditor.finishLeave(false) }
            })",
                        QUrl("qrc:/realMaskCanvas.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
        QVERIFY(window);
        QTRY_VERIFY(window->property("centered").toBool());
        const auto originalIds = m.labelSource()->getImageLabelIds(images->currentImageId());
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        QTest::keyClick(window, Qt::Key_F4);
        auto *session = window->findChild<MaskEditSession *>();
        QVERIFY(session);
        const auto   startScale = window->property("imageScale").toDouble();
        const auto   diameter   = session->brushSize();
        const QPoint wheelPoint(390, 270);
        QWheelEvent  wheel(wheelPoint, window->mapToGlobal(wheelPoint), {}, {0, 120}, Qt::NoButton, Qt::AltModifier,
                           Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QVERIFY(session->brushSize() > diameter);
        QCOMPARE(window->property("imageScale").toDouble(), startScale);
        session->setSubTool(LabelCanvasEnums::SnappingBrushTool);
        QTest::mousePress(window, Qt::LeftButton, {}, QPoint(390, 270));
        for (int x = 392; x <= 450; x += 2) QTest::mouseMove(window, QPoint(x, 270));
        QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(450, 270));
        const auto strokePixels = session->pixelCount();
        QVERIFY(strokePixels > 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::AltModifier, QPoint(420, 270));
        const auto erasedPixels = session->pixelCount();
        QVERIFY(erasedPixels < strokePixels);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(session->pixelCount(), strokePixels);
        QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
        QCOMPARE(session->pixelCount(), erasedPixels);
        session->setEdgeSnapBandRadius(2);
        QVERIFY(session->runAutoEdgeSnap());
        session->setSubTool(LabelCanvasEnums::WatershedSeedTool);
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(420, 270));
        QVERIFY(!session->hasWatershedPreview());
        QTest::mouseClick(window, Qt::RightButton, {}, QPoint(420, 310));
        QTRY_VERIFY(session->hasWatershedPreview());
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(session->active() && !session->hasWatershedPreview());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!session->active());
        QCOMPARE(m.labelSource()->getImageLabelIds(images->currentImageId()), originalIds);
        QTest::keyClick(window, Qt::Key_F4);
        session->setSubTool(LabelCanvasEnums::BrushTool);
        QTest::mousePress(window, Qt::LeftButton, {}, QPoint(400, 300));
        QTest::mouseMove(window, QPoint(450, 310));
        QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(450, 310));
        QTRY_VERIFY(session->dirty());
        auto pixels = session->pixelCount();
        QVERIFY(pixels > 0);
        QVERIFY(QMetaObject::invokeMethod(window, "requestExit"));
        QVERIFY(session->dirty());
        QVERIFY(QMetaObject::invokeMethod(window, "resume"));
        QVERIFY(session->active());
        QTest::mouseClick(window, Qt::RightButton, {}, QPoint(420, 304));
        QTRY_VERIFY(!session->active());
        auto ids = m.labelSource()->getImageLabelIds(images->currentImageId());
        QCOMPARE(ids.size(), originalIds.size() + 1);
        auto id = *std::max_element(ids.begin(), ids.end());
        QCOMPARE(m.labelData(id).value("area").toLongLong(), pixels);
        dltool::database::ProjectDataBase reopened(f.dir.filePath("ui_flow.dlpro"));
        std::vector<int64_t>              stored, imageIds, classIds, types;
        std::vector<std::vector<uint8_t>> blobs;
        QString                           error;
        QVERIFY2(reopened.getAllLabels(stored, imageIds, classIds, types, blobs, error), qPrintable(error));
        const auto iter = std::find(stored.begin(), stored.end(), id);
        QVERIFY(iter != stored.end());
        SegLabelData_t restored;
        restored.fromBlob(blobs[std::distance(stored.begin(), iter)]);
        QCOMPARE(restored.mask().pixelCount(), pixels);
        QTest::keyClick(window, Qt::Key_F1);
        QTest::mouseDClick(window, Qt::LeftButton, {}, QPoint(420, 304));
        QTRY_VERIFY(session->isEditingExisting());
        QCOMPARE(session->editingLabelId(), qint64(id));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!session->active());
        QCOMPARE(m.labelData(id).value("area").toLongLong(), pixels);

        QTest::mouseDClick(window, Qt::LeftButton, {}, QPoint(420, 304));
        QTRY_VERIFY(session->isEditingExisting());
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(380, 250));
        const auto editedPixels = session->pixelCount();
        QVERIFY(editedPixels > pixels);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!session->active());
        QCOMPARE(m.labelData(id).value("area").toLongLong(), editedPixels);
        QCOMPARE(m.labelSource()->getImageLabelIds(images->currentImageId()).size(), ids.size());

        const auto initialImage = images->currentImageId();
        QTest::keyClick(window, Qt::Key_F4);
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(350, 290));
        QTRY_VERIFY(session->dirty());
        const auto nextIndex = images->index(images->findRowByImageId(f.image_ids[1]), 0);
        images->selection()->setCurrentIndex(nextIndex, QItemSelectionModel::ClearAndSelect);
        QCOMPARE(images->currentImageId(), initialImage);
        QVERIFY(session->dirty());
        QVERIFY(QMetaObject::invokeMethod(window, "discard"));
        QTRY_VERIFY(images->currentImageId() != initialImage);
        QCOMPARE(m.labelSource()->getImageLabelIds(initialImage).size(), originalIds.size() + 1);
    }
};
QTEST_MAIN(TestMaskCanvasUiFlow)
#include "test_MaskCanvasUiFlow.moc"
