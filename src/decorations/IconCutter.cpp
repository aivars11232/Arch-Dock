#include "IconCutter.h"

#include "DecorationWorker.h"
#include "IconPicture.h"
#include "RecentlyUsed.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJSValue>
#include <QPointer>
#include <QtQml/qqmlfile.h>

#include <algorithm>
#include <cstring>

namespace
{

// The pictures are cut at this many pixels a side: the solid's outline and
// its parts, not what it wears.
constexpr int cutSide = 64;

ArchDock::RecentlyUsed<ArchDock::CutSolid> &recentCuts()
{
    static ArchDock::RecentlyUsed<ArchDock::CutSolid> cuts(48);
    return cuts;
}

// Numbers of type T from a script's buffer of them.
template<typename T>
std::vector<T> numbers(const QJSValue &buffer)
{
    const QByteArray bytes = qjsvalue_cast<QByteArray>(buffer);
    std::vector<T> values(std::size_t(bytes.size()) / sizeof(T));
    if (!values.empty()) std::memcpy(values.data(), bytes.constData(), values.size() * sizeof(T));
    return values;
}

// On the worker's thread: the picture's solid, empty when there is nothing
// to cut or the scripts fail.
std::shared_ptr<const ArchDock::CutSolid> cutSolid(ArchDock::DecorationScripts &scripts, const QString &folder,
                                                   const QImage &picture, const QString &relief, bool globe)
{
    auto solid = std::make_shared<ArchDock::CutSolid>();
    QString error;
    const QJSValue job = scripts.module(folder + QStringLiteral("/IconJob.js"), &error);
    if (job.isUndefined())
    {
        qWarning("Arch Dock: an icon's solid cannot be cut: %s", qPrintable(error));
        return solid;
    }
    const QByteArray pixels(reinterpret_cast<const char *>(picture.constBits()), picture.sizeInBytes());
    const QJSValue made = job.property(QStringLiteral("cut"))
                              .call({scripts.bytes(pixels), QJSValue(picture.width()), QJSValue(picture.height()),
                                     QJSValue(relief), QJSValue(globe)});
    if (made.isError())
    {
        qWarning("Arch Dock: an icon's solid cannot be cut: %s", qPrintable(made.toString()));
        return solid;
    }
    auto &mesh = solid->mesh;
    mesh.vertices = numbers<float>(made.property(QStringLiteral("points")));
    mesh.indices = numbers<quint32>(made.property(QStringLiteral("corners")));
    mesh.depth = float(made.property(QStringLiteral("depth")).toNumber());
    solid->reach = float(made.property(QStringLiteral("reach")).toNumber());
    solid->kind = made.property(QStringLiteral("kind")).toString();
    const QJSValue colour = made.property(QStringLiteral("colour"));
    for (quint32 k = 0; k < 4; ++k) mesh.colour[k] = float(colour.property(k).toNumber());
    if (mesh.vertices.empty()) return solid;
    mesh.minimum = mesh.maximum = QVector3D(mesh.vertices[0], mesh.vertices[1], mesh.vertices[2]);
    for (std::size_t v = 0; v < mesh.vertices.size(); v += ArchDock::IconObjectMesh::stride)
        for (int k = 0; k < 3; ++k)
        {
            mesh.minimum[k] = std::min(mesh.minimum[k], mesh.vertices[v + k]);
            mesh.maximum[k] = std::max(mesh.maximum[k], mesh.vertices[v + k]);
        }
    return solid;
}

} // namespace

IconCutSolid::IconCutSolid(std::shared_ptr<const ArchDock::CutSolid> solid, QObject *parent)
    : IconSolidSource(parent)
    , m_solid(std::move(solid))
    , m_mesh(m_solid, &m_solid->mesh)
    , m_reach(m_solid->reach)
{
}

void IconCutSolid::lay(const QRectF &frame, bool onPicture)
{
    if (frame == QRectF(0, 0, 1, 1))
        m_mesh = {m_solid, &m_solid->mesh};
    else
        m_mesh = std::make_shared<const ArchDock::IconObjectMesh>(ArchDock::framed(m_solid->mesh, frame, onPicture));
    m_reach = m_solid->reach * frame.width();
    emit modelled();
}

QVariantList IconCutSolid::colour() const
{
    const float *colour = m_solid->mesh.colour;
    return {colour[0], colour[1], colour[2], colour[3]};
}

IconCutter::IconCutter(QObject *parent)
    : QObject(parent)
{
    connect(&ArchDock::IconThemeWatch::instance(), &ArchDock::IconThemeWatch::changed, this, &IconCutter::iconThemesChanged);
}

int IconCutter::iconThemes() const
{
    return ArchDock::IconThemeWatch::instance().revision();
}

IconCutter::~IconCutter()
{
    cancel();
}

void IconCutter::setDirectory(const QUrl &directory)
{
    if (m_directory == directory) return;
    m_directory = directory;
    emit directoryChanged();
}

void IconCutter::setFrame(const QRectF &frame)
{
    if (m_frame == frame) return;
    m_frame = frame;
    emit frameChanged();
    if (m_given) m_given->lay(m_frame, !m_ownPicture);
}

void IconCutter::setOwnPicture(bool own)
{
    if (m_ownPicture == own) return;
    m_ownPicture = own;
    emit ownPictureChanged();
    if (m_given) m_given->lay(m_frame, !m_ownPicture);
}

void IconCutter::cancel()
{
    m_wanted->fetch_add(1);
}

void IconCutter::ask(const QImage &picture, const QString &relief, bool globe, const QRectF &area)
{
    const int generation = m_wanted->fetch_add(1) + 1;
    if (picture.isNull()) return give(nullptr);
    const QImage small = ArchDock::pictureArea(picture, area, cutSide).convertToFormat(QImage::Format_RGBA8888);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayView(reinterpret_cast<const char *>(small.constBits()), small.sizeInBytes()));
    const QString name = QString::fromLatin1(hash.result().toHex()) + QLatin1Char('|') + relief
        + (globe ? QStringLiteral("|globe") : QString());
    if (auto known = recentCuts().find(name)) return give(known);
    const auto wanted = m_wanted;
    const QString folder = QQmlFile::urlToLocalFileOrQrc(m_directory);
    QPointer<IconCutter> self(this);
    ArchDock::DecorationWorker::post(
        [=](ArchDock::DecorationScripts &scripts) {
            if (ArchDock::DecorationWorker::stopping() || wanted->load() != generation) return;
            auto solid = recentCuts().find(name);
            if (!solid)
            {
                solid = cutSolid(scripts, folder, small, relief, globe);
                recentCuts().keep(name, solid);
            }
            QMetaObject::invokeMethod(
                QCoreApplication::instance(),
                [self, wanted, generation, solid]() {
                    if (self && wanted->load() == generation) self->give(solid);
                },
                Qt::QueuedConnection);
        },
        ArchDock::DecorationWorker::Soon);
}

void IconCutter::give(std::shared_ptr<const ArchDock::CutSolid> solid)
{
    IconCutSolid *last = m_given;
    m_given = solid && !solid->mesh.indices.empty() ? new IconCutSolid(std::move(solid), this) : nullptr;
    if (m_given) m_given->lay(m_frame, !m_ownPicture);
    emit cut(m_given);
    if (last) last->deleteLater();
}
