#include "common/WatershedRefiner.h"

#include <opencv2/imgproc.hpp>

#include <QImage>
#include <QtTest>
using namespace dltool::common;

class WatershedTest : public QObject
{
    Q_OBJECT
private slots:

    void edgeAndSeeds()
    {
        cv::Mat truth = cv::Mat::zeros(160, 160, CV_8U);
        cv::circle(truth, {80, 80}, 41, 255, -1);
        cv::Mat src;
        cv::cvtColor(truth, src, cv::COLOR_GRAY2BGR);
        cv::Mat rough = truth.clone();
        cv::dilate(rough, rough, cv::Mat(), {-1, -1}, 4);
        cv::Mat result;
        QVERIFY(WatershedRefiner::refineMaskEdge(src, rough, {}, result).ok);
        QVERIFY(double(cv::countNonZero(result & truth)) / cv::countNonZero(result | truth) >= 0.92);
        cv::Mat seeds           = cv::Mat::zeros(truth.size(), CV_8U);
        seeds.at<uchar>(80, 80) = 2;
        QVERIFY(!WatershedRefiner::segmentWithMarkers(src, seeds, {}, result).ok);
        seeds.at<uchar>(28, 80) = 1;
        QVERIFY(WatershedRefiner::segmentWithMarkers(src, seeds, {}, result).ok);
        QVERIFY(double(cv::countNonZero(result & truth)) / cv::countNonZero(result | truth) >= 0.92);
    }

    void ringAndThinScratch()
    {
        cv::Mat truth = cv::Mat::zeros(200, 200, CV_8U);
        cv::circle(truth, {70, 80}, 40, 255, 6);
        cv::rectangle(truth, {135, 30, 2, 125}, 255, -1);
        cv::Mat src, out;
        cv::cvtColor(truth, src, cv::COLOR_GRAY2BGR);
        QVERIFY(WatershedRefiner::refineMaskEdge(src, truth, {}, out).ok);
        QVERIFY(!out.at<uchar>(80, 70));
        QVERIFY(cv::countNonZero(out(cv::Rect(135, 30, 2, 125))) > 200);
    }

    void narrowExteriorAnchorsAtImageBorder()
    {
        cv::Mat truth(64, 80, CV_8U, cv::Scalar(0));
        truth(cv::Rect(2, 2, 76, 60)).setTo(255);
        cv::Mat rough(64, 80, CV_8U, cv::Scalar(0)), source, result;
        rough(cv::Rect(1, 1, 78, 62)).setTo(255);
        cv::cvtColor(truth, source, cv::COLOR_GRAY2BGR);
        QVERIFY(WatershedRefiner::refineMaskEdge(source, rough, {}, result).ok);
        QVERIFY(!result.at<uchar>(0, 40));
        QVERIFY(result.at<uchar>(32, 40));
    }

    void industrialCrackRefinement_data()
    {
        QTest::addColumn<QString>("name");
        for (const auto *name : {"exp2_num_116527", "exp2_num_249619", "exp2_num_265639", "exp2_num_339841"})
            QTest::newRow(name) << QString::fromLatin1(name);
    }

    void industrialCrackRefinement()
    {
        QFETCH(QString, name);
        const QDir assets(QFINDTESTDATA("../assets/model"));
        auto photo = QImage(assets.filePath("images/MT_Crack/" + name + ".jpg")).convertToFormat(QImage::Format_BGR888);
        auto labels
            = QImage(assets.filePath("masks/MT_Crack/" + name + ".png")).convertToFormat(QImage::Format_Grayscale8);
        QVERIFY(!photo.isNull() && !labels.isNull());
        QCOMPARE(photo.size(), labels.size());
        const cv::Mat source(photo.height(), photo.width(), CV_8UC3, photo.bits(), photo.bytesPerLine());
        const cv::Mat truth(labels.height(), labels.width(), CV_8U, labels.bits(), labels.bytesPerLine());
        cv::Mat       rough, refined;
        cv::dilate(truth, rough, cv::getStructuringElement(cv::MORPH_ELLIPSE, {5, 5}));
        QVERIFY(WatershedRefiner::refineMaskEdge(source, rough, {}, refined).ok);
        const double overlap  = cv::countNonZero(refined & truth);
        const double coverage = overlap / cv::countNonZero(truth);
        const double before   = double(cv::countNonZero(truth)) / cv::countNonZero(rough);
        const double after    = overlap / cv::countNonZero(refined | truth);
        qInfo() << name << "crack recall:" << coverage << "IoU before/after:" << before << after;
        EdgeSnapOptions narrow;
        narrow.band_radius = 2;
        QVERIFY(WatershedRefiner::refineMaskEdge(source, rough, narrow, refined).ok);
        const double narrowOverlap = cv::countNonZero(refined & truth);
        const double narrowIou     = narrowOverlap / cv::countNonZero(refined | truth);
        qInfo() << "2 px band IoU:" << narrowIou;
        QVERIFY2(narrowIou >= before, "Narrow-band refinement should improve the rough outline");
        QVERIFY2(coverage >= 0.80, "Refinement erased too much of an annotated crack");
    }

    void local4KLatency()
    {
        cv::Mat rough = cv::Mat::zeros(3072, 4096, CV_8U);
        cv::circle(rough, {2048, 1536}, 100, 255, -1);
        cv::Mat src, result;
        cv::cvtColor(rough, src, cv::COLOR_GRAY2BGR);
        std::vector<double> edges, brush;
        for (int i = 0; i < 6; ++i)
        {
            QElapsedTimer t;
            t.start();
            auto   edge = WatershedRefiner::refineMaskEdge(src, rough, {}, result);
            double ms   = t.nsecsElapsed() / 1.e6;
            QVERIFY(edge.ok);
            QVERIFY(edge.affected_roi.width() < 300);
            if (i)
                edges.push_back(ms);
            t.restart();
            auto stroke = WatershedRefiner::applyEdgeAwareBrush(src, result, {2048, 1536}, {16});
            ms          = t.nsecsElapsed() / 1.e6;
            QVERIFY(stroke.ok);
            if (i)
                brush.push_back(ms);
        }
        std::sort(edges.begin(), edges.end());
        std::sort(brush.begin(), brush.end());
        qInfo() << "4K median ms, edge:" << edges[2] << "brush:" << brush[2];
        QVERIFY(edges[2] < 50.);
        QVERIFY(brush[2] < 5.);
    }

    void brushStopsAtEdge()
    {
        cv::Mat src(90, 90, CV_8UC3, cv::Scalar::all(240));
        src.colRange(45, 90) = cv::Scalar::all(5);
        cv::Mat mask         = cv::Mat::zeros(src.size(), CV_8U);
        QVERIFY(WatershedRefiner::applyEdgeAwareBrush(src, mask, {42, 45}, {}).ok);
        QVERIFY(mask.at<uchar>(45, 42));
        QVERIFY(cv::countNonZero(mask.colRange(45, 90)) < cv::countNonZero(mask) * 0.1);
    }
};
QTEST_APPLESS_MAIN(WatershedTest)
#include "test_WatershedRefiner.moc"
