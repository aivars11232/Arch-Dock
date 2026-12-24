#include "IconModel.h"

#include "DecorationWorker.h"
#include "RecentlyUsed.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QFileSystemWatcher>
#include <QHash>
#include <QIcon>
#include <QImageReader>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <utility>

namespace
{

// The pictures the helper is given: square, this many pixels a side.
constexpr int pictureSide = 512;
// Named into each object's fingerprint, so objects made another way are
// made anew.
constexpr char madeHow[] = "triposr two fronts 1";
// The helper's exit code when too little memory is free for it now.
constexpr int tooLittleMemory = 5;
// How often a picture is asked for again after the helper failed over it for
// another reason, without a verdict on the picture.
constexpr int mostRetries = 3;

// How long a refused picture waits before it is asked for again
// (ARCHDOCK_ICON_OBJECT_RETRY_MS: for the tests).
int retryAfter()
{
    bool set = false;
    const int chosen = qEnvironmentVariableIntValue("ARCHDOCK_ICON_OBJECT_RETRY_MS", &set);
    return set && chosen > 0 ? chosen : 10 * 60 * 1000;
}

QString objectsFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/arch-dock/icon-objects");
}

QString objectFile(const QString &name)
{
    return objectsFolder() + QLatin1Char('/') + name + QStringLiteral(".adicon");
}

QString pictureFile(const QString &name)
{
    return objectsFolder() + QLatin1Char('/') + name + QStringLiteral(".png");
}

// Left by the helper when a picture gives no object (not when the helper
// itself failed), so that no program asks for it again: the name carries
// the way objects are made, so a helper that makes them another way tries
// afresh.
QString failedFile(const QString &name)
{
    return objectsFolder() + QLatin1Char('/') + name + QStringLiteral(".failed");
}

// How the helper is started: in a scope of its own under the user's
// background slice when the user's service manager runs (systemd-run --user
// --scope, the way KDE keeps Baloo in background.slice). Its memory limit is
// then the kernel's own for it alone: running out of memory ends the helper,
// never the program that started it (Plasma, whose service the kernel's
// out-of-memory killer would otherwise stop), and it gets the processor only
// when nothing else wants it. Elsewhere, and for a helper chosen by
// ARCHDOCK_ICON_OBJECT_HELPER, it is started directly and limits itself.
QStringList helperScope()
{
    if (!qEnvironmentVariableIsEmpty("ARCHDOCK_ICON_OBJECT_HELPER")) return {};
    const QString runner = QStandardPaths::findExecutable(QStringLiteral("systemd-run"));
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runner.isEmpty() || runtime.isEmpty() || !QFileInfo::exists(runtime + QStringLiteral("/systemd/private")))
        return {};
    return {runner, QStringLiteral("--user"), QStringLiteral("--scope"), QStringLiteral("--quiet"),
            QStringLiteral("--collect"), QStringLiteral("--slice=background.slice"),
            QStringLiteral("--property=CPUWeight=idle"), QStringLiteral("--property=MemoryMax=5G"),
            QStringLiteral("--property=MemorySwapMax=0"), QStringLiteral("--")};
}

QString helperProgram()
{
    const QString chosen = qEnvironmentVariable("ARCHDOCK_ICON_OBJECT_HELPER");
    if (!chosen.isEmpty()) return QFileInfo(chosen).isExecutable() ? chosen : QString();
#ifdef ARCHDOCK_ICON_OBJECT_HELPER
    if (QFileInfo(QStringLiteral(ARCHDOCK_ICON_OBJECT_HELPER)).isExecutable()) return QStringLiteral(ARCHDOCK_ICON_OBJECT_HELPER);
#endif
    return QStandardPaths::findExecutable(QStringLiteral("arch-dock-icon-object"));
}

// The picture as the helper takes it: as large as fits the square, centred
// on a clear ground, as an icon is drawn.
QImage squared(const QImage &picture)
{
    QImage square(pictureSide, pictureSide, QImage::Format_RGBA8888);
    square.fill(Qt::transparent);
    const QImage fitted = picture.convertToFormat(QImage::Format_RGBA8888)
                              .scaled(pictureSide, pictureSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&square);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage((pictureSide - fitted.width()) / 2, (pictureSide - fitted.height()) / 2, fitted);
    painter.end();
    return square.convertToFormat(QImage::Format_RGBA8888);
}

QString fingerprint(const QImage &square)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayView(reinterpret_cast<const char *>(square.constBits()), square.sizeInBytes()));
    hash.addData(QByteArrayView(madeHow));
    return QString::fromLatin1(hash.result().toHex());
}

QImage readPicture(const QString &path)
{
    QImageReader reader(path);
    // A drawing (an SVG) is drawn at the size it is wanted at.
    const QSize size = reader.size();
    if (size.isValid() && reader.format().startsWith("svg"))
        reader.setScaledSize(size.scaled(pictureSide, pictureSide, Qt::KeepAspectRatio));
    return reader.read();
}

// The objects read last, by name, each as it is shown (forDisplay: a few
// thousand triangles).
ArchDock::RecentlyUsed<ArchDock::IconObjectMesh> &readObjects()
{
    static ArchDock::RecentlyUsed<ArchDock::IconObjectMesh> objects(48);
    return objects;
}

// The objects this program waits for: one helper at a time is given every
// picture waiting; an object another program's helper makes is taken as
// its file appears.
class Making
{
public:
    static Making &instance()
    {
        static Making making;
        return making;
    }

    void want(const QString &name, IconModel *model)
    {
        if (m_failed.contains(name) || QFileInfo::exists(failedFile(name)))
        {
            model->objectFailed(name);
            return;
        }
        if (m_refused.contains(name))
        {
            m_refused[name].append(QPointer<IconModel>(model));
            model->objectFailed(name);
            return;
        }
        m_waiting[name].append(QPointer<IconModel>(model));
        if (QFileInfo::exists(objectFile(name)))
        {
            done(name);
            return;
        }
        if (!m_running.contains(name) && !m_queue.contains(name)) m_queue.append(name);
        watch();
        start();
    }

    // The picture could not be written (a full disk): asked for again later.
    void refuse(const QString &name, IconModel *model)
    {
        m_refused[name].append(QPointer<IconModel>(model));
        retryLater();
    }

private:
    // The objects' folder watched for objects other programs' helpers make;
    // the watcher goes with the application, before this.
    void watch()
    {
        if (m_watcher) return;
        m_watcher = new QFileSystemWatcher(QCoreApplication::instance());
        m_watcher->addPath(objectsFolder());
        QObject::connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_watcher, [this]() {
            const QStringList names = m_waiting.keys();
            for (const QString &name : names)
                if (QFileInfo::exists(objectFile(name))) done(name);
        });
    }

    void start()
    {
        if (m_helper || m_queue.isEmpty()) return;
        const QString program = helperProgram();
        if (program.isEmpty())
        {
            const QStringList names = m_queue;
            m_queue.clear();
            for (const QString &name : names) fail(name, true);
            return;
        }
        m_running = m_queue;
        m_queue.clear();
        // Its own pictures, which it writes again when they cannot be read.
        QStringList arguments{QStringLiteral("--remove-unreadable")};
        for (const QString &name : std::as_const(m_running)) arguments << pictureFile(name) << objectFile(name);
        m_helper = new QProcess;
        const QStringList scope = helperScope();
        m_helper->setProgram(scope.isEmpty() ? program : scope.first());
        m_helper->setArguments(scope.isEmpty() ? arguments : scope.mid(1) + QStringList{program} + arguments);
        m_helper->setStandardOutputFile(QProcess::nullDevice());
        m_helper->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        QObject::connect(m_helper, &QProcess::finished, m_helper, [this]() { finished(); });
        QObject::connect(m_helper, &QProcess::errorOccurred, m_helper, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) finished();
        });
        m_helper->start();
    }

    void finished()
    {
        if (!m_helper) return;
        const bool noMemory = m_helper->exitStatus() == QProcess::NormalExit && m_helper->exitCode() == tooLittleMemory;
        m_helper->deleteLater();
        m_helper = nullptr;
        const QStringList names = m_running;
        m_running.clear();
        for (const QString &name : names)
        {
            if (QFileInfo::exists(objectFile(name))) done(name);
            else fail(name, QFileInfo::exists(failedFile(name)) || (!noMemory && ++m_retries[name] > mostRetries));
        }
        start();
    }

    void done(const QString &name)
    {
        m_retries.remove(name);
        const auto models = m_waiting.take(name);
        for (const auto &model : models)
            if (model) model->objectMade(name);
    }

    // The picture gives no object, or (not `forGood`) the helper could not
    // work: the icon does without for now, and is asked for again later.
    void fail(const QString &name, bool forGood)
    {
        const auto models = m_waiting.take(name);
        if (forGood)
        {
            m_retries.remove(name);
            m_failed.insert(name);
        }
        else
        {
            m_refused[name] += models;
            retryLater();
        }
        for (const auto &model : models)
            if (model) model->objectFailed(name);
    }

    // One timer for every refused picture, from the last refusal on; it goes
    // with the application, before this. The icons still showing a refused
    // picture look for its object from the start, which also writes a picture
    // the helper removed. Without such an icon nothing is asked, and the
    // timer rests.
    void retryLater()
    {
        if (!m_retry)
        {
            m_retry = new QTimer(QCoreApplication::instance());
            m_retry->setSingleShot(true);
            QObject::connect(m_retry, &QTimer::timeout, m_retry, [this]() {
                const auto refused = std::exchange(m_refused, {});
                for (auto entry = refused.cbegin(); entry != refused.cend(); ++entry)
                    for (const auto &model : entry.value())
                        if (model) model->objectRetried(entry.key());
            });
        }
        m_retry->start(retryAfter());
    }

    QPointer<QFileSystemWatcher> m_watcher;
    // Not the application's: a helper at work when the program ends goes on
    // and keeps what it makes.
    QProcess *m_helper = nullptr;
    QStringList m_queue;
    QStringList m_running;
    QHash<QString, QList<QPointer<IconModel>>> m_waiting;
    QSet<QString> m_failed;
    // The pictures the helper refused for now with the icons that want them,
    // and how often each was asked for again for another reason than memory.
    QHash<QString, QList<QPointer<IconModel>>> m_refused;
    QHash<QString, int> m_retries;
    QPointer<QTimer> m_retry;
};

// The object laid in the frame: its picture's square (100 across, the
// middle at 0) made the frame's rectangle within the scene's square, its
// depth as wide as the frame, where on the picture each point lies made
// where on the scene's square.
std::shared_ptr<const ArchDock::IconObjectMesh> framed(const ArchDock::IconObjectMesh &object, const QRectF &frame)
{
    auto mesh = std::make_shared<ArchDock::IconObjectMesh>(object);
    const float left = float(frame.x()), top = float(frame.y()), width = float(frame.width()),
                height = float(frame.height());
    QVector3D lowest(1e9f, 1e9f, 1e9f), highest(-1e9f, -1e9f, -1e9f);
    for (std::size_t v = 0; v < mesh->vertices.size(); v += ArchDock::IconObjectMesh::stride)
    {
        float *p = &mesh->vertices[v];
        p[0] = (left + (p[0] / 100 + 0.5f) * width - 0.5f) * 100;
        p[1] = (0.5f - (top + (0.5f - p[1] / 100) * height)) * 100;
        p[2] *= width;
        p[6] = left + p[6] * width;
        p[7] = 1 - (top + (1 - p[7]) * height);
        for (int k = 0; k < 3; ++k)
        {
            lowest[k] = std::min(lowest[k], p[k]);
            highest[k] = std::max(highest[k], p[k]);
        }
    }
    mesh->minimum = lowest;
    mesh->maximum = highest;
    mesh->depth = object.depth * width;
    return mesh;
}

} // namespace

IconModel::IconModel(QObject *parent)
    : IconSolidSource(parent)
{
}

IconModel::~IconModel()
{
    // An object still being looked for for this one is no longer wanted.
    m_wanted->fetch_add(1);
}

bool IconModel::available()
{
    static const bool there = !helperProgram().isEmpty() && !ArchDock::iconObjectModels().isEmpty();
    return there;
}

void IconModel::setIconSource(const QString &source)
{
    if (m_source == source) return;
    m_source = source;
    emit iconSourceChanged();
    restart();
}

void IconModel::setFrame(const QRectF &frame)
{
    if (m_frame == frame) return;
    m_frame = frame;
    emit frameChanged();
    if (m_object) show(m_object);
}

QVariantList IconModel::colour() const
{
    if (!m_mesh) return {1.0, 1.0, 1.0, 1.0};
    return {m_mesh->colour[0], m_mesh->colour[1], m_mesh->colour[2], m_mesh->colour[3]};
}

void IconModel::restart()
{
    const int generation = m_wanted->fetch_add(1) + 1;
    m_name.clear();
    m_looking = false;
    setMaking(false);
    if (m_source.isEmpty() || !available())
    {
        m_object = nullptr;
        show(nullptr);
        return;
    }
    // A theme's icon is drawn here, where its theme is; a file is read off
    // this thread.
    const QUrl url(m_source);
    QString file;
    QImage themed;
    if (url.isLocalFile()) file = url.toLocalFile();
    else if (url.scheme() == QLatin1String("qrc")) file = QLatin1Char(':') + url.path();
    else if (m_source.startsWith(QLatin1Char('/')) || m_source.startsWith(QLatin1Char(':'))) file = m_source;
    else if (url.scheme().isEmpty())
        themed = QIcon::fromTheme(m_source).pixmap(QSize(pictureSide, pictureSide), 1.0).toImage();
    if (file.isEmpty() && themed.isNull())
    {
        m_object = nullptr;
        show(nullptr);
        return;
    }
    const auto wanted = m_wanted;
    QPointer<IconModel> self(this);
    m_looking = true;
    ArchDock::DecorationWorker::post([=](ArchDock::DecorationScripts &) {
        if (ArchDock::DecorationWorker::stopping() || wanted->load() != generation) return;
        const QImage picture = themed.isNull() ? readPicture(file) : themed;
        QString name;
        std::shared_ptr<const ArchDock::IconObjectMesh> object;
        bool waiting = false;
        if (!picture.isNull())
        {
            const QImage square = squared(picture);
            name = fingerprint(square);
            object = readObjects().find(name);
            if (!object && QFileInfo::exists(objectFile(name)))
            {
                if (auto loaded = ArchDock::loadIconObject(objectFile(name)))
                {
                    object = std::make_shared<const ArchDock::IconObjectMesh>(ArchDock::forDisplay(*loaded));
                    readObjects().keep(name, object);
                }
            }
            if (!object)
            {
                QDir().mkpath(objectsFolder());
                // Written whole or not at all: the helper (of this program or
                // another) never reads a picture cut short.
                waiting = QFileInfo::exists(pictureFile(name));
                if (!waiting)
                {
                    QSaveFile file(pictureFile(name));
                    waiting = file.open(QIODevice::WriteOnly) && square.save(&file, "PNG") && file.commit();
                }
            }
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, wanted, generation, name, object, waiting]() {
                if (!self || wanted->load() != generation) return;
                self->m_name = name;
                self->m_object = object;
                self->m_looking = false;
                self->show(object);
                if (!object && waiting)
                {
                    self->setMaking(true);
                    Making::instance().want(name, self);
                }
                else if (!object && !name.isEmpty())
                {
                    Making::instance().refuse(name, self);
                }
            },
            Qt::QueuedConnection);
    }, ArchDock::DecorationWorker::Soon);
}

void IconModel::objectMade(const QString &name)
{
    if (name != m_name) return;
    load(name, m_wanted->load());
}

void IconModel::objectFailed(const QString &name)
{
    if (name == m_name) setMaking(false);
}

void IconModel::objectRetried(const QString &name)
{
    if (name == m_name) restart();
}

void IconModel::load(const QString &name, int generation)
{
    const auto wanted = m_wanted;
    QPointer<IconModel> self(this);
    ArchDock::DecorationWorker::post([=](ArchDock::DecorationScripts &) {
        if (ArchDock::DecorationWorker::stopping() || wanted->load() != generation) return;
        std::shared_ptr<const ArchDock::IconObjectMesh> object = readObjects().find(name);
        if (!object)
            if (auto loaded = ArchDock::loadIconObject(objectFile(name)))
            {
                object = std::make_shared<const ArchDock::IconObjectMesh>(ArchDock::forDisplay(*loaded));
                readObjects().keep(name, object);
            }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, wanted, generation, object]() {
                if (!self || wanted->load() != generation) return;
                self->m_object = object;
                self->setMaking(false);
                self->show(object);
            },
            Qt::QueuedConnection);
    }, ArchDock::DecorationWorker::Soon);
}

void IconModel::show(std::shared_ptr<const ArchDock::IconObjectMesh> object)
{
    m_mesh = object ? framed(*object, m_frame) : nullptr;
    emit modelled();
}

void IconModel::setMaking(bool making)
{
    if (m_making == making) return;
    m_making = making;
    emit makingChanged();
}
