#include "common/MaskRle.h"

#include <QtTest>
using namespace dltool::common;

class MaskRleTest : public QObject
{
    Q_OBJECT
private slots:

    void topologyAndPersistence()
    {
        cv::Mat m                 = cv::Mat::zeros(60, 80, CV_8UC1);
        m(cv::Rect(4, 4, 30, 40)) = 255;
        m(cv::Rect(10, 10, 5, 5)) = 0;
        m.at<uchar>(59, 79)       = 255;
        const auto mask           = MaskRle::fromCvMat(m);
        QCOMPARE(mask.pixelCount(), 1176LL);
        QVERIFY(!mask.contains(10.9, 10.4));
        QVERIFY(mask.hasHoles());
        const auto parts = mask.splitConnectedComponents();
        QCOMPARE(parts.size(), size_t(2));
        QVERIFY(parts.front().hasHoles());
        QVERIFY(MaskRle::unite(parts) == mask);
        QCOMPARE(mask.fillHoles().pixelCount(), 1201LL);
        auto blob = mask.toByteArray();
        QCOMPARE(blob[5], char(1));
        MaskRle restored;
        QVERIFY(MaskRle::fromByteArray(blob, restored));
        QVERIFY(restored == mask);
        QVERIFY(MaskRle::decodeCocoCompressedRle(mask.encodeCocoCompressedRle(), 80, 60, restored));
        QVERIFY(restored == mask);
        QVERIFY(!MaskRle::fromByteArray(blob.chopped(1), restored));
        blob[5] = char(2);
        QVERIFY(!MaskRle::fromByteArray(blob, restored));
    }

    void literalColumnMajor()
    {
        MaskRle mask;
        QVERIFY(!MaskRle::decodeCocoCompressedRle("2110", 2, 3, mask));
        QVERIFY(MaskRle::decodeCocoCompressedRle("213", 2, 3, mask));
        QCOMPARE(mask.pixelCount(), 1LL);
        QVERIFY(mask.containsPixel(0, 2));
    }

    void canonicalRuns()
    {
        MaskRle m(5, 3,
                  {
                      {1, 3, 6},
                      {1, 1, 2},
                      {1, 1, 1},
                      {9, 1, 3}
        });
        QCOMPARE(m.runs().size(), size_t(1));
        QCOMPARE(m.pixelBounds(), QRect(1, 1, 4, 1));
        QCOMPARE(m.translated(3, 0).pixelCount(), 1LL);
        MaskRle restored;
        QVERIFY(MaskRle::fromByteArray(m.toByteArray(), restored));
        QVERIFY(m == restored);
    }
};
QTEST_APPLESS_MAIN(MaskRleTest)
#include "test_MaskRle.moc"
