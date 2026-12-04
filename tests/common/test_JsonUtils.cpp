#include "common/JsonUtils.h"
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

class JsonFileTest : public QObject
{
    Q_OBJECT
private slots:
    void preservesTypesAndReportsInvalidFiles()
    {
        using namespace dltool::common::json;
        QTemporaryDir dir;
        const auto path = dir.filePath("scope.json");
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, loadObject(path));
        const QJsonObject source{{"values", QJsonArray{9007199254740993LL, 0.125, "007", false}}};
        QString error;
        QVERIFY2(writeFileAtomic(path, QJsonDocument(source), &error), qPrintable(error));
        const auto values = loadObject(path).value("values").toArray().toVariantList();
        QCOMPARE(values.at(0).toLongLong(), 9007199254740993LL);
        QCOMPARE(values.at(1).toDouble(), 0.125);
        QCOMPARE(values.at(2).metaType().id(), int(QMetaType::QString));
        QCOMPARE(values.at(2).toString(), QStringLiteral("007"));
        QCOMPARE(values.at(3).metaType().id(), int(QMetaType::Bool));
        for (const auto &invalid : {QByteArray("[]"), QByteArray("{broken")})
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(invalid), invalid.size());
            file.close();
            QVERIFY_THROWS_EXCEPTION(std::runtime_error, loadObject(path));
        }
        QVERIFY(!writeFileAtomic(dir.filePath("missing/test.json"), QJsonDocument(source), &error));
        QVERIFY(error.contains("test.json"));
    }
};

QTEST_GUILESS_MAIN(JsonFileTest)
#include "test_JsonUtils.moc"
