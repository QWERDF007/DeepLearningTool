#include "database/DataBase.h"

#include "Repositories/DatabaseContext.h"
#include "Repositories/DatasetRepository.h"
#include "Repositories/ImageRepository.h"
#include "Repositories/LabelRepository.h"
#include "Repositories/ModelRepository.h"
#include "Repositories/ProjectRepository.h"
#include "Repositories/TagIdCodec.h"
#include "Repositories/TagRepository.h"
#include "database/DatabaseSchema.h"
#include "database/ddl/DatasetsTable.h"
#include "database/ddl/ImagesTable.h"
#include "database/ddl/LabelClassesTable.h"
#include "database/ddl/LabelsTable.h"
#include "database/ddl/ModelsTable.h"
#include "database/ddl/ProjectTable.h"
#include "database/ddl/RecentProjectsTable.h"
#include "database/ddl/TagClassesTable.h"
#include "database/ddl/TagsTable.h"

#include <sqlpp11/custom_query.h>
#include <sqlpp11/sqlpp11.h>
#include <sqlpp11/transaction.h>
#include <sqlpp11/verbatim.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QSet>
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>

#include <sqlite3.h>

namespace dltool::database {

const auto ProjectTable         = Project{};
const auto RectentProjectsTable = RecentProjects{};
const auto ImagesTable          = Images{};
const auto DatasetsTable        = Datasets{};
const auto LabelClassesTable    = LabelClasses{};
const auto LabelsTable          = Labels{};
const auto TagClassesTable      = TagClasses{};
const auto TagsTable            = Tags{};
const auto ModelsTable          = Models{};

// SQLite 默认 busy_timeout 为 0，评估线程读取项目库时若 GUI 线程正在写模型状态，
// 会立刻得到 SQLITE_LOCKED。预暖连接池中的连接并为每个连接设置短暂等待，
// 让短事务结束后读取自动继续，而不是把瞬时写锁当作致命错误。
constexpr int kSqliteBusyTimeoutMs = 5000;

DataBase::DataBase(const QString &path, QObject *parent)
    : QObject(parent)
    , path_(path)
{
    createDataBase();
}

DataBase::~DataBase()
{
    if (pool_)
        delete pool_;
}

sqlpp::sqlite3::connection DataBase::connect(const QString &path, const int flags)
{
    auto config              = std::make_shared<sqlpp::sqlite3::connection_config>();
    config->path_to_database = path.toUtf8().constData();
    config->flags            = flags;
    return sqlpp::sqlite3::connection(config);
}

QString DataBase::applicationDatabasePath(const QString &fileName)
{
    const QDir app_dir(QCoreApplication::applicationDirPath());
    return app_dir.filePath(QString("db/%1").arg(fileName));
}

bool DataBase::checkIntegrity(QString &err_msg) const
{
    sqlite3 *db = nullptr;
    int      rc = sqlite3_open_v2(path_.toUtf8().constData(), &db, SQLITE_OPEN_READONLY, nullptr);
    if (rc != SQLITE_OK)
    {
        const QString sqlite_message = db != nullptr ? QString::fromUtf8(sqlite3_errmsg(db))
                                                      : QString("数据库句柄为空");
        err_msg                       = QString("无法打开数据库: %1").arg(sqlite_message);
        if (db != nullptr)
        {
            sqlite3_close(db);
        }
        return false;
    }

    sqlite3_stmt *stmt = nullptr;
    rc                 = sqlite3_prepare_v2(db, "PRAGMA quick_check", -1, &stmt, nullptr);
    if (rc != SQLITE_OK)
    {
        const QString sqlite_message = QString::fromUtf8(sqlite3_errmsg(db));
        err_msg                      = QString("无法检查数据库: %1").arg(sqlite_message);
        sqlite3_close(db);
        return false;
    }

    bool ok = true;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        const unsigned char *text = sqlite3_column_text(stmt, 0);
        const QString message = text != nullptr ? QString::fromUtf8(reinterpret_cast<const char *>(text)) : QString();
        if (message.compare(QStringLiteral("ok"), Qt::CaseInsensitive) != 0)
        {
            err_msg = message;
            ok      = false;
            break;
        }
    }

    if (ok && rc != SQLITE_DONE)
    {
        const QString sqlite_message = QString::fromUtf8(sqlite3_errmsg(db));
        err_msg                      = QString("数据库检查失败: %1").arg(sqlite_message);
        ok      = false;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return ok;
}

void DataBase::createDataBase()
{
    auto config              = std::make_shared<sqlpp::sqlite3::connection_config>();
    config->path_to_database = path_.toUtf8().constData();
    config->flags            = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;

    const QDir &dir = QFileInfo(path_).dir();
    dir.mkpath(dir.path());

    pool_ = new sqlpp::sqlite3::connection_pool{config, capacity_};
    for (std::size_t i = 0; i < capacity_; ++i)
    {
        auto db = pool_->get();
        sqlite3_busy_timeout(db.native_handle(), kSqliteBusyTimeoutMs);
    }
}

ProjectDataBase::ProjectDataBase(const QString &path, QObject *parent)
    : DataBase(path, parent)
{
    if (pool_ != nullptr)
    {
        auto db = pool_->get();
        detail::ensureProjectSchema(db, &schema_error_);
    }
}

ProjectDataBase::~ProjectDataBase() {}

bool ProjectDataBase::initProject(const QString &name, const int method, const QString &path,
                                  const QString &description, const QString image_base_path, const qint64 ctime,
                                  const qint64 mtime, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ProjectRepository::initProject(context, name, method, path, description, image_base_path, ctime, mtime, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::openProject(QString &name, int &method, QString &path, QString &description,
                                  QString image_base_path, qint64 &ctime, qint64 &mtime, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ProjectRepository::openProject(context, path_, name, method, path, description, image_base_path, ctime, mtime, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateProject(const QString &name, const QString &path, const QString &description,
                                    const QString &image_base_path, const qint64 mtime, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ProjectRepository::updateProject(context, name, path, description, image_base_path, mtime, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getProjectBaseInfo(const QString &path, QString &name, qint64 &mtime, QString &err_msg)
{
    return ProjectRepository::getProjectBaseInfo(path, name, mtime, err_msg);
}

bool ProjectDataBase::updateProjectBaseInfo(const QString &path, const QString &new_name, const QString &new_description,
                                      const qint64 new_mtime, QString &err_msg)
{
    return ProjectRepository::updateProjectBaseInfo(path, new_name, new_description, new_mtime, err_msg);
}

bool ProjectDataBase::getProjectInfo(const QString &path, QVariantMap &project_info, QString &err_msg)
{
    return ProjectRepository::getProjectInfo(path, project_info, err_msg);
}

bool ProjectDataBase::getLabelInfo(const QString &path, QVariantMap &label_info, QString &err_msg)
{
    return ProjectRepository::getLabelInfo(path, label_info, err_msg);
}

bool ProjectDataBase::getAllDatasets(std::vector<int64_t> &dataset_ids, std::vector<QString> &names,
                                     QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::getAllDatasets(context, dataset_ids, names, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addDataset(const QString &name, int64_t &dataset_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::addDataset(context, name, dataset_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addDatasets(const std::vector<QString> &names, std::vector<int64_t> &dataset_ids,
                                  QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::addDatasets(context, names, dataset_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

// std::optional<int64_t> ProjectDataBase::getDatasetId(const QString &name, QString &err_msg) const
// {
//     try
//     {
//         if (pool_ == nullptr)
//         {
//             err_msg = QString("打开数据库失败, %1").arg(path_);
//             return std::nullopt;
//         }
//         auto db   = pool_->get();
//         auto data = db(sqlpp::select(DatasetsTable.id)
//                            .from(DatasetsTable)
//                            .where(DatasetsTable.name == name.toUtf8().toStdString()));
//         if (!data.empty())
//         {
//             const auto &row = data.front();
//             return row.id;
//         }
//         return std::nullopt;
//     }
//     catch (const std::exception &e)
//     {
//         err_msg = e.what();
//         return std::nullopt;
//     }
// }

int64_t ProjectDataBase::getImagesCount(const int64_t dataset_id) const
{
    try
    {
        auto db = pool_->get();
        DatabaseContext context(db);
        return ImageRepository::getImagesCount(context, dataset_id);
    }
    catch (const std::exception &)
    {
        return 0;
    }
}

bool ProjectDataBase::updateDataset(const int64_t dataset_id, const QString &name, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::updateDataset(context, dataset_id, name, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteDataset(const int64_t dataset_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::deleteDataset(context, dataset_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteDatasetsWithContents(const std::vector<int64_t> &dataset_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!DatasetRepository::deleteDatasetsWithContents(context, dataset_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addImages(const int64_t dataset_id, const std::vector<QString> &paths,
                                std::vector<int64_t> &image_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::addImages(context, dataset_id, paths, image_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addImages(const std::vector<int64_t> &dataset_ids, const std::vector<QString> &paths,
                                std::vector<int64_t> &image_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::addImages(context, dataset_ids, paths, image_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateImagesDataset(const std::vector<int64_t> &image_ids, const int64_t dataset_id,
                                          QString &err_msg) const
{
    return moveImagesAtomic(image_ids, dataset_id, err_msg, nullptr);
}

bool ProjectDataBase::moveImagesAtomic(const std::vector<int64_t> &image_ids,
                                       const int64_t target_dataset_id,
                                       QString &err_msg,
                                       const std::function<bool()> &is_cancelled) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败: %1").arg(path_);
        return false;
    }
    if (is_cancelled && is_cancelled())
    {
        err_msg = QStringLiteral("操作已取消");
        return false;
    }
    if (image_ids.empty())
    {
        return true;
    }

    try
    {
        auto db = pool_->get();

        bool target_exists = false;
        {
            DatabaseContext context(db);
            if (!DatasetRepository::datasetExistsById(context, target_dataset_id, target_exists))
                return false;
        }
        if (!target_exists)
        {
            err_msg = QString("目标数据集不存在: %1").arg(target_dataset_id);
            return false;
        }

        auto tx = sqlpp::start_transaction(db);
        try
        {
            constexpr size_t kBatchSize = 500;
            for (size_t i = 0; i < image_ids.size(); i += kBatchSize)
            {
                if (is_cancelled && is_cancelled())
                {
                    tx.rollback();
                    err_msg = QStringLiteral("操作已取消");
                    return false;
                }
                const size_t count = std::min(kBatchSize, image_ids.size() - i);
                std::vector<int64_t> batch(image_ids.begin() + i, image_ids.begin() + i + count);
                {
                    DatabaseContext context(db);
                    ImageRepository::updateImagesDatasetId(context, batch, target_dataset_id);
                }
            }

            if (is_cancelled && is_cancelled())
            {
                tx.rollback();
                err_msg = QStringLiteral("操作已取消");
                return false;
            }

            tx.commit();
            return true;
        }
        catch (...)
        {
            tx.rollback();
            throw;
        }
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::copyImagesAtomic(const int64_t target_dataset_id,
                                       const std::vector<ImageSnapshot> &images,
                                       AtomicCopyOutput &output,
                                       QString &err_msg,
                                       const std::function<bool()> &is_cancelled) const
{
    output.image_ids.clear();
    output.label_ids.clear();
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败: %1").arg(path_);
        return false;
    }
    if (is_cancelled && is_cancelled())
    {
        err_msg = QStringLiteral("操作已取消");
        return false;
    }
    if (images.empty())
    {
        return true;
    }

    try
    {
        auto db = pool_->get();

        bool target_exists = false;
        {
            DatabaseContext context(db);
            if (!DatasetRepository::datasetExistsById(context, target_dataset_id, target_exists))
                return false;
        }
        if (!target_exists)
        {
            err_msg = QString("目标数据集不存在: %1").arg(target_dataset_id);
            return false;
        }

        auto tx = sqlpp::start_transaction(db);
        try
        {
            output.image_ids.reserve(images.size());
            for (const auto &image : images)
            {
                if (is_cancelled && is_cancelled())
                {
                    tx.rollback();
                    output.image_ids.clear();
                    output.label_ids.clear();
                    err_msg = QStringLiteral("操作已取消");
                    return false;
                }

                int64_t new_image_id = -1;
                {
                    DatabaseContext context(db);
                    ImageRepository::insertImageSnapshot(context, target_dataset_id, image, new_image_id,
                                                         output.label_ids);
                }
                output.image_ids.push_back(new_image_id);
            }

            if (is_cancelled && is_cancelled())
            {
                tx.rollback();
                output.image_ids.clear();
                output.label_ids.clear();
                err_msg = QStringLiteral("操作已取消");
                return false;
            }

            tx.commit();
            return true;
        }
        catch (...)
        {
            tx.rollback();
            output.image_ids.clear();
            output.label_ids.clear();
            throw;
        }
    }
    catch (const std::exception &e)
    {
        output.image_ids.clear();
        output.label_ids.clear();
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::splitDatasetAtomic(const std::vector<DatasetSplitTarget> &targets,
                                         AtomicSplitOutput &output,
                                         QString &err_msg,
                                         const std::function<bool()> &is_cancelled) const
{
    output.dataset_ids.clear();
    output.image_ids.clear();
    output.label_ids.clear();
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败: %1").arg(path_);
        return false;
    }
    if (is_cancelled && is_cancelled())
    {
        err_msg = QStringLiteral("操作已取消");
        return false;
    }
    if (targets.empty())
    {
        return true;
    }

    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        try
        {
            output.dataset_ids.reserve(targets.size());
            for (const auto &target : targets)
            {
                if (is_cancelled && is_cancelled())
                {
                    tx.rollback();
                    output.dataset_ids.clear();
                    output.image_ids.clear();
                    output.label_ids.clear();
                    err_msg = QStringLiteral("操作已取消");
                    return false;
                }

                if (target.name.trimmed().isEmpty())
                {
                    tx.rollback();
                    output.dataset_ids.clear();
                    output.image_ids.clear();
                    output.label_ids.clear();
                    err_msg = QStringLiteral("子数据集名称不能为空");
                    return false;
                }

                {
                    DatabaseContext context(db);
                    int64_t existing_id = -1;
                    if (DatasetRepository::findDatasetIdByName(context, target.name, existing_id))
                    {
                        tx.rollback();
                        output.dataset_ids.clear();
                        output.image_ids.clear();
                        output.label_ids.clear();
                        err_msg = QString("子数据集已存在: %1").arg(target.name);
                        return false;
                    }

                    int64_t new_dataset_id = -1;
                    if (!DatasetRepository::addDataset(context, target.name, new_dataset_id, err_msg))
                    {
                        tx.rollback();
                        output.dataset_ids.clear();
                        output.image_ids.clear();
                        output.label_ids.clear();
                        return false;
                    }
                    output.dataset_ids.push_back(new_dataset_id);

                    for (const auto &image : target.images)
                    {
                        if (is_cancelled && is_cancelled())
                        {
                            tx.rollback();
                            output.dataset_ids.clear();
                            output.image_ids.clear();
                            output.label_ids.clear();
                            err_msg = QStringLiteral("操作已取消");
                            return false;
                        }

                        int64_t new_image_id = -1;
                        ImageRepository::insertImageSnapshot(context, new_dataset_id, image, new_image_id,
                                                             output.label_ids);
                        output.image_ids.push_back(new_image_id);
                    }
                }
            }

            if (is_cancelled && is_cancelled())
            {
                tx.rollback();
                output.dataset_ids.clear();
                output.image_ids.clear();
                output.label_ids.clear();
                err_msg = QStringLiteral("操作已取消");
                return false;
            }

            tx.commit();
            return true;
        }
        catch (...)
        {
            tx.rollback();
            output.dataset_ids.clear();
            output.image_ids.clear();
            output.label_ids.clear();
            throw;
        }
    }
    catch (const std::exception &e)
    {
        output.dataset_ids.clear();
        output.image_ids.clear();
        output.label_ids.clear();
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::applyClusterAtomic(const std::vector<ClusterTarget> &targets,
                                         AtomicClusterOutput &output,
                                         QString &err_msg,
                                         const std::function<bool()> &is_cancelled) const
{
    output.dataset_ids_by_name.clear();
    output.created_dataset_ids.clear();
    output.moved_image_count = 0;
    output.copied_image_count = 0;
    output.new_image_ids.clear();
    output.new_label_ids.clear();
    err_msg.clear();

    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败: %1").arg(path_);
        return false;
    }
    if (is_cancelled && is_cancelled())
    {
        err_msg = QStringLiteral("操作已取消");
        return false;
    }
    if (targets.empty())
    {
        return true;
    }

    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        try
        {
            for (const auto &target : targets)
            {
                if (is_cancelled && is_cancelled())
                {
                    tx.rollback();
                    output.dataset_ids_by_name.clear();
                    output.created_dataset_ids.clear();
                    output.new_image_ids.clear();
                    output.new_label_ids.clear();
                    err_msg = QStringLiteral("操作已取消");
                    return false;
                }

                if (target.target_dataset_name.trimmed().isEmpty())
                {
                    tx.rollback();
                    output.dataset_ids_by_name.clear();
                    output.created_dataset_ids.clear();
                    output.new_image_ids.clear();
                    output.new_label_ids.clear();
                    err_msg = QStringLiteral("聚类目标数据集名称不能为空");
                    return false;
                }

                DatabaseContext context(db);

                int64_t target_dataset_id = -1;
                if (DatasetRepository::findDatasetIdByName(context, target.target_dataset_name, target_dataset_id))
                {
                    // 目标数据集已存在，复用。
                }
                else
                {
                    if (!DatasetRepository::addDataset(context, target.target_dataset_name, target_dataset_id,
                                                       err_msg))
                    {
                        tx.rollback();
                        output.dataset_ids_by_name.clear();
                        output.created_dataset_ids.clear();
                        output.new_image_ids.clear();
                        output.new_label_ids.clear();
                        return false;
                    }
                    output.created_dataset_ids.push_back(target_dataset_id);
                }
                output.dataset_ids_by_name[target.target_dataset_name] = target_dataset_id;

                if (!target.move_image_ids.empty())
                {
                    constexpr size_t kBatchSize = 500;
                    for (size_t i = 0; i < target.move_image_ids.size(); i += kBatchSize)
                    {
                        if (is_cancelled && is_cancelled())
                        {
                            tx.rollback();
                            output.dataset_ids_by_name.clear();
                            output.created_dataset_ids.clear();
                            output.new_image_ids.clear();
                            output.new_label_ids.clear();
                            err_msg = QStringLiteral("操作已取消");
                            return false;
                        }
                        const size_t count = std::min(kBatchSize, target.move_image_ids.size() - i);
                        std::vector<int64_t> batch(target.move_image_ids.begin() + i,
                                                   target.move_image_ids.begin() + i + count);
                        ImageRepository::updateImagesDatasetId(context, batch, target_dataset_id);
                    }
                    output.moved_image_count += target.move_image_ids.size();
                }

                if (!target.copy_images.empty())
                {
                    for (const auto &image : target.copy_images)
                    {
                        if (is_cancelled && is_cancelled())
                        {
                            tx.rollback();
                            output.dataset_ids_by_name.clear();
                            output.created_dataset_ids.clear();
                            output.new_image_ids.clear();
                            output.new_label_ids.clear();
                            err_msg = QStringLiteral("操作已取消");
                            return false;
                        }
                        int64_t new_image_id = -1;
                        ImageRepository::insertImageSnapshot(context, target_dataset_id, image, new_image_id,
                                                             output.new_label_ids);
                        output.new_image_ids.push_back(new_image_id);
                        output.copied_image_count += 1;
                    }
                }
            }

            if (is_cancelled && is_cancelled())
            {
                tx.rollback();
                output.dataset_ids_by_name.clear();
                output.created_dataset_ids.clear();
                output.new_image_ids.clear();
                output.new_label_ids.clear();
                err_msg = QStringLiteral("操作已取消");
                return false;
            }

            tx.commit();
            return true;
        }
        catch (...)
        {
            tx.rollback();
            output.dataset_ids_by_name.clear();
            output.created_dataset_ids.clear();
            output.new_image_ids.clear();
            output.new_label_ids.clear();
            throw;
        }
    }
    catch (const std::exception &e)
    {
        output.dataset_ids_by_name.clear();
        output.created_dataset_ids.clear();
        output.new_image_ids.clear();
        output.new_label_ids.clear();
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateImagesDataset(const std::vector<int64_t> &image_ids,
                                          const std::vector<int64_t> &dataset_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::updateImagesDataset(context, image_ids, dataset_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getImage(const int64_t image_id, std::pair<int64_t, QString> &image, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::getImage(context, image_id, image, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteImages(const std::vector<int64_t> &image_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::deleteImages(context, image_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getImages(const int64_t dataset_id, std::vector<int64_t> &image_ids, std::vector<QString> &paths,
                                QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::getImages(context, dataset_id, image_ids, paths, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllImages(std::vector<int64_t> &dataset_ids, std::vector<int64_t> &image_ids,
                                   std::vector<QString> &paths, std::vector<std::vector<uint8_t>> &extra_data,
                                   QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::getAllImages(context, dataset_ids, image_ids, paths, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateImagesExtraData(const std::vector<int64_t>              &image_ids,
                                            const std::vector<std::vector<uint8_t>> &extra_data,
                                            QString                                &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::updateImagesExtraData(context, image_ids, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllLabelClasses(std::vector<int64_t> &label_class_ids, std::vector<QString> &names,
                                         std::vector<QString> &colors, std::vector<QString> &shortcuts,
                                         std::vector<int64_t> &ordinal_indices,
                                         std::vector<std::vector<uint8_t>> &extra_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::getAllLabelClasses(context, label_class_ids, names, colors, shortcuts, ordinal_indices, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::labelClassIdsForDataset(const int64_t dataset_id, std::vector<int64_t> &label_class_ids,
                                              QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::labelClassIdsForDataset(context, dataset_id, label_class_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addLabelClass(const QString &name, const QString &color, const QString &shortcut,
                                    const int64_t ordinal_index, const std::vector<uint8_t> &extra_data,
                                    int64_t &label_class_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::addLabelClass(context, name, color, shortcut, ordinal_index, extra_data, label_class_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateLabelClass(const int64_t label_class_id, const QString &name, const QString &color,
                                       const QString &shortcut, const int64_t ordinal_index,
                                       const std::vector<uint8_t> &extra_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::updateLabelClass(context, label_class_id, name, color, shortcut, ordinal_index, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateLabelClass(const std::vector<int64_t> &label_class_ids,
                                       const std::vector<int64_t> &ordinal_indexes, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::updateLabelClass(context, label_class_ids, ordinal_indexes, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteLabelClass(const int64_t label_class_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::deleteLabelClass(context, label_class_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getImagesByIds(const std::vector<int64_t> &requested_image_ids,
                                    std::vector<int64_t>       &dataset_ids,
                                    std::vector<int64_t>       &image_ids,
                                    std::vector<QString>       &paths,
                                    std::vector<std::vector<uint8_t>> &extra_data,
                                    QString                    &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ImageRepository::getImagesByIds(context, requested_image_ids, dataset_ids, image_ids, paths, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteLabelClasses(const std::vector<int64_t> &label_class_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::deleteLabelClasses(context, label_class_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllTagClasses(std::vector<int64_t> &tag_class_ids, std::vector<QString> &names,
                                       std::vector<std::vector<uint8_t>> &extra_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::getAllTagClasses(context, tag_class_ids, names, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addTagClass(const QString &name, const std::vector<uint8_t> &extra_data,
                                  int64_t &tag_class_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::addTagClass(context, name, extra_data, tag_class_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateTagClass(const int64_t tag_class_id, const QString &name,
                                     const std::vector<uint8_t> &extra_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::updateTagClass(context, tag_class_id, name, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteTagClass(const int64_t tag_class_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::deleteTagClass(context, tag_class_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllTags(std::vector<int64_t> &image_ids,
                                 std::vector<std::vector<int64_t>> &image_tag_ids,
                                 std::vector<int64_t> &label_ids,
                                 std::vector<std::vector<int64_t>> &label_tag_ids,
                                 QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::getAllTags(context, image_ids, image_tag_ids, label_ids, label_tag_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addTagsToImages(const std::vector<int64_t> &image_ids, const int64_t tag_id,
                                      QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::addTagsToImages(context, image_ids, tag_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::removeTagsFromImages(const std::vector<int64_t> &image_ids, const int64_t tag_id,
                                           QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::removeTagsFromImages(context, image_ids, tag_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::removeTagsForImages(const std::vector<int64_t> &image_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::removeTagsForImages(context, image_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addTagsToLabels(const std::vector<int64_t> &label_ids, const int64_t tag_id,
                                      QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::addTagsToLabels(context, label_ids, tag_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::replaceLabelsTag(const std::vector<int64_t> &label_ids, const int64_t tag_id,
                                       QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::replaceLabelsTag(context, label_ids, tag_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::removeTagsFromLabels(const std::vector<int64_t> &label_ids, const int64_t tag_id,
                                           QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::removeTagsFromLabels(context, label_ids, tag_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::removeTagsForLabels(const std::vector<int64_t> &label_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!TagRepository::removeTagsForLabels(context, label_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllModels(std::vector<int64_t> &model_ids, std::vector<QString> &uuids,
                                   std::vector<QString> &names, std::vector<QString> &framework_names,
                                   std::vector<QString> &model_architectures,
                                   std::vector<qint64> &ctimes, std::vector<qint64> &mtimes,
                                   std::vector<std::vector<uint8_t>> &extra_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::getAllModels(context, model_ids, uuids, names, framework_names, model_architectures, ctimes, mtimes, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addModel(const QString &uuid, const QString &name, const QString &framework_name,
                               const QString &model_architecture, const qint64 ctime, const qint64 mtime,
                               int64_t &model_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::addModel(context, uuid, name, framework_name, model_architecture, ctime, mtime, model_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateModelName(const int64_t model_id, const QString &name, const qint64 mtime,
                                      QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::updateModelName(context, model_id, name, mtime, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateModelExtraData(const int64_t model_id, const std::vector<uint8_t> &extra_data,
                                           QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::updateModelExtraData(context, model_id, extra_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateModelMtime(const int64_t model_id, const qint64 mtime, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::updateModelMtime(context, model_id, mtime, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteModel(const int64_t model_id, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("open database failed: ").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        if (!detail::ensureProjectSchema(db, &err_msg))
            return false;
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!ModelRepository::deleteModel(context, model_id, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getAllLabels(std::vector<int64_t> &label_ids, std::vector<int64_t> &image_ids,
                                   std::vector<int64_t> &label_class_ids, std::vector<int64_t> &label_types,
                                   std::vector<std::vector<uint8_t>> &labels_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::getAllLabels(context, label_ids, image_ids, label_class_ids, label_types, labels_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getLabelsByImageIds(const std::vector<int64_t> &requested_image_ids,
                                         std::vector<int64_t>       &label_ids,
                                         std::vector<int64_t>       &image_ids,
                                         std::vector<int64_t>       &label_class_ids,
                                         std::vector<int64_t>       &label_types,
                                         std::vector<std::vector<uint8_t>> &labels_data,
                                         QString                    &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::getLabelsByImageIds(context, requested_image_ids, label_ids, image_ids, label_class_ids, label_types, labels_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::addLabels(const std::vector<int64_t> &image_ids, const std::vector<int64_t> &label_class_ids,
                                const std::vector<int64_t>              &label_types,
                                const std::vector<std::vector<uint8_t>> &labels_data, std::vector<int64_t> &label_ids,
                                QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::addLabels(context, image_ids, label_class_ids, label_types, labels_data, label_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::replaceLabelsAtomic(const ReplaceLabelsPlan &plan, std::vector<int64_t> &added_label_ids,
                                          QString &err_msg) const
{
    added_label_ids.clear();
    err_msg.clear();
    if (!pool_)
    {
        err_msg = "项目数据库不可用";
        return false;
    }
    try
    {
        auto                              db = pool_->get();
        auto                              tx = sqlpp::start_transaction(db);
        DatabaseContext                   ctx(db);
        std::vector<int64_t>              ids;
        std::vector<std::vector<uint8_t>> blobs;
        std::set<int64_t>                 targets(plan.delete_label_ids.begin(), plan.delete_label_ids.end());
        if (targets.size() != plan.delete_label_ids.size())
        {
            err_msg = "删除目标重复";
            return false;
        }
        for (const auto &u : plan.updates)
        {
            if (!targets.insert(u.label_id).second)
            {
                err_msg = "标注目标重复";
                return false;
            }
            ids.push_back(u.label_id);
            blobs.push_back(u.region_blob);
        }
        if (!LabelRepository::updateLabelsData(ctx, ids, blobs, err_msg))
        {
            tx.rollback();
            return false;
        }
        ids.clear();
        blobs.clear();
        std::vector<int64_t> classes, types, added;
        for (const auto &i : plan.inserts)
        {
            ids.push_back(i.image_id);
            classes.push_back(i.label_class_id);
            types.push_back(i.region_type);
            blobs.push_back(i.region_blob);
        }
        if (!ids.empty() && !LabelRepository::addLabels(ctx, ids, classes, types, blobs, added, err_msg))
        {
            tx.rollback();
            return false;
        }
        std::map<int64_t, std::vector<int64_t>> tags;
        for (size_t n = 0; n < added.size(); ++n)
            for (auto tag : plan.inserts[n].tag_ids) tags[tag].push_back(added[n]);
        for (const auto &[tag, labels] : tags)
            if (!TagRepository::addTagsToLabels(ctx, labels, tag, err_msg))
            {
                tx.rollback();
                return false;
            }
        if (!LabelRepository::deleteLabels(ctx, plan.delete_label_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        added_label_ids = std::move(added);
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = QString::fromUtf8(e.what());
        return false;
    }
}

bool ProjectDataBase::updateLabelsData(const std::vector<int64_t>              &label_ids,
                                       const std::vector<std::vector<uint8_t>> &labels_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::updateLabelsData(context, label_ids, labels_data, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::updateLabelsClass(const std::vector<int64_t> &label_ids,
                                        const std::vector<int64_t> &label_class_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::updateLabelsClass(context, label_ids, label_class_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::deleteLabels(const std::vector<int64_t> &label_ids, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }
    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        DatabaseContext context(db);
        if (!LabelRepository::deleteLabels(context, label_ids, err_msg))
        {
            tx.rollback();
            return false;
        }
        tx.commit();
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool ProjectDataBase::getGroundTruthFingerprint(QString &fingerprint, QString *err_msg) const
{
    fingerprint.clear();
    if (pool_ == nullptr)
    {
        if (err_msg != nullptr)
            *err_msg = QString("打开数据库失败, %1").arg(path_);
        return false;
    }

    try
    {
        auto db = pool_->get();
        sqlite3 *handle = db.native_handle();
        if (handle == nullptr)
        {
            if (err_msg != nullptr)
                *err_msg = QStringLiteral("数据库句柄为空");
            return false;
        }

        const char *sql = "SELECT "
                          "(SELECT count(*) FROM images), "
                          "(SELECT coalesce(max(id), 0) FROM images), "
                          "(SELECT coalesce(total(length(extra_data)), 0) FROM images), "
                          "(SELECT coalesce(total(length(path)), 0) FROM images), "
                          "(SELECT count(*) FROM labels), "
                          "(SELECT coalesce(max(id), 0) FROM labels), "
                          "(SELECT coalesce(total(label_class_id), 0) FROM labels), "
                          "(SELECT coalesce(total(length(region)), 0) FROM labels), "
                          "(SELECT count(*) FROM label_classes), "
                          "(SELECT coalesce(total(length(name)), 0) FROM label_classes), "
                          "(SELECT coalesce(total(length(extra_data)), 0) FROM label_classes), "
                          "(SELECT count(*) FROM datasets), "
                          "(SELECT coalesce(total(length(name)), 0) FROM datasets)";

        sqlite3_stmt *stmt = nullptr;
        int rc = sqlite3_prepare_v2(handle, sql, -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            if (err_msg != nullptr)
                *err_msg = QString::fromUtf8(sqlite3_errmsg(handle));
            return false;
        }

        rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW)
        {
            QStringList parts;
            const int cols = sqlite3_column_count(stmt);
            for (int i = 0; i < cols; ++i)
            {
                const unsigned char *text = sqlite3_column_text(stmt, i);
                parts.push_back(text != nullptr ? QString::fromUtf8(reinterpret_cast<const char *>(text)) : QStringLiteral("0"));
            }
            fingerprint = parts.join(QLatin1Char('|'));
        }
        sqlite3_finalize(stmt);
        return true;
    }
    catch (const std::exception &e)
    {
        if (err_msg != nullptr)
            *err_msg = e.what();
        return false;
    }
}

RecentProjectsDataBase::RecentProjectsDataBase(const QString &path, QObject *parent)
    : DataBase(path, parent)
{
    if (pool_ != nullptr)
    {
        auto db = pool_->get();
        detail::ensureRecentProjectsSchema(db, &schema_error_);
    }
}

RecentProjectsDataBase::~RecentProjectsDataBase() {}

bool RecentProjectsDataBase::addProject(const QString &path, QString &err_msg) const
{
    try
    {
        if (!schema_error_.isEmpty())
        {
            err_msg = schema_error_;
            return false;
        }
        if (pool_ == nullptr)
        {
            err_msg = QString("打开数据库失败, %1").arg(path_);
            return false;
        }
        auto db = pool_->get();
        db(sqlpp::insert_into(RectentProjectsTable).set(RectentProjectsTable.path = path.toUtf8().constData()));
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

bool RecentProjectsDataBase::removeProject(const QString &path, QString &err_msg) const
{
    try
    {
        if (!schema_error_.isEmpty())
        {
            err_msg = schema_error_;
            return false;
        }
        if (pool_ == nullptr)
        {
            err_msg = QString("打开数据库失败, %1").arg(path_);
            return false;
        }
        auto db = pool_->get();
        db(sqlpp::remove_from(RectentProjectsTable).where(RectentProjectsTable.path == path.toUtf8().toStdString()));
        return true;
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

int RecentProjectsDataBase::getProjects(std::vector<QString> &paths, QString &err_msg) const
{
    try
    {
        if (!schema_error_.isEmpty())
        {
            err_msg = schema_error_;
            return 0;
        }
        if (pool_ == nullptr)
        {
            err_msg = QString("打开数据库失败, %1").arg(path_);
            return 0;
        }
        auto db   = pool_->get();
        auto data = db(sqlpp::select(RectentProjectsTable.path).from(RectentProjectsTable).unconditionally());
        for (const auto &row : data)
        {
            QString path = QString::fromStdString(row.path);
            paths.emplace_back(path);
        }
        return static_cast<int>(paths.size());
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

SettingsDataBase::SettingsDataBase(const QString &path, QObject *parent)
    : DataBase(path, parent)
{
}

SettingsDataBase::~SettingsDataBase() {}

namespace {

QString variantToText(const QVariant &v)
{
    if (!v.isValid() || v.isNull())
        return {};
    if (v.userType() == QMetaType::Bool)
        return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (v.userType() == QMetaType::Double || v.userType() == QMetaType::Float)
        return QString::number(v.toDouble(), 'g', 17);
    if (v.canConvert<QVariantMap>() && v.userType() != QMetaType::QString)
        return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(v.toMap())).toJson(QJsonDocument::Compact));
    if (v.canConvert<QVariantList>() && v.userType() != QMetaType::QString)
        return QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(v.toList())).toJson(QJsonDocument::Compact));
    return v.toString();
}

/// 每个 key-value 表通用的 save 逻辑
QString sqlString(const QString &value)
{
    QString escaped = value;
    escaped.replace(QStringLiteral("'"), QStringLiteral("''"));
    return QStringLiteral("'%1'").arg(escaped);
}

} // namespace

// ── Load / save (key-value 表，每表结构相同) ──

bool SettingsDataBase::ensureSettingsTable(const QString &table_name, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QStringLiteral("settings database is not open: %1").arg(path_);
        return false;
    }

    try
    {
        auto db = pool_->get();
        return detail::ensureSettingsTable(db, table_name, &err_msg);
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
        return false;
    }
}

QVariantMap SettingsDataBase::loadSettings(const QString &table_name, QString &err_msg) const
{
    QVariantMap result;
    if (!ensureSettingsTable(table_name, err_msg))
        return result;

    try
    {
        auto          db  = pool_->get();
        const QString sql = QStringLiteral("SELECT name_en AS a, value AS b FROM %1").arg(table_name);
        auto rows = db(sqlpp::custom_query(sqlpp::verbatim(sql.toStdString()))
                           .with_result_type_of(sqlpp::select(sqlpp::value("").as(sqlpp::alias::a),
                                                              sqlpp::value("").as(sqlpp::alias::b))));
        for (const auto &row : rows) result.insert(QString::fromStdString(row.a), QString::fromStdString(row.b));
    }
    catch (const std::exception &e)
    {
        err_msg = e.what();
    }
    return result;
}

bool SettingsDataBase::saveSettings(const QString &table_name, const QVariantMap &row, QString &err_msg) const
{
    QMap<QString, QVariantMap> tables_data;
    tables_data.insert(table_name, row);
    return saveAllSettings(tables_data, err_msg);
}

bool SettingsDataBase::saveAllSettings(const QMap<QString, QVariantMap> &tables_data, QString &err_msg) const
{
    if (pool_ == nullptr)
    {
        err_msg = QStringLiteral("settings database is not open: %1").arg(path_);
        return false;
    }

    for (auto it = tables_data.cbegin(); it != tables_data.cend(); ++it)
    {
        if (!ensureSettingsTable(it.key(), err_msg))
            return false;
    }

    try
    {
        auto db = pool_->get();
        auto tx = sqlpp::start_transaction(db);
        try
        {
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            for (auto table_it = tables_data.cbegin(); table_it != tables_data.cend(); ++table_it)
            {
                const QString     &table_name = table_it.key();
                const QVariantMap &row        = table_it.value();
                for (auto it = row.cbegin(); it != row.cend(); ++it)
                {
                    const QString name  = it.key();
                    const QString value = variantToText(it.value());
                    if (name.isEmpty())
                        continue;

                    const QString sql
                        = QStringLiteral("INSERT OR REPLACE INTO %1 (name_en, value, mtime) VALUES (%2, %3, %4)")
                              .arg(table_name, sqlString(name), sqlString(value), QString::number(now));
                    db.execute(sql.toStdString());
                }
            }
            tx.commit();
            return true;
        }
        catch (...)
        {
            tx.rollback();
            throw;
        }
    }
    catch (const std::exception &e)
    {
        err_msg = QString::fromStdString(e.what());
        return false;
    }
}

} // namespace dltool::database
