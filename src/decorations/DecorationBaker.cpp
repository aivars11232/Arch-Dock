#include "DecorationBaker.h"

#include "DecorationWorker.h"
#include "IconPicture.h"
#include "LightMesh.h"

#include <QCoreApplication>
#include <QHash>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <QPointF>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <tuple>
#include <utility>

namespace
{

// A QML value (a JavaScript object or array, or a plain value) as JSON.
QJsonValue jsonOf(const QVariant &value)
{
    QVariant plain = value;
    if (plain.metaType() == QMetaType::fromType<QJSValue>()) plain = plain.value<QJSValue>().toVariant();
    return QJsonValue::fromVariant(plain);
}

// The folder a URL names, as a path the worker can read.
QString folderOf(const QUrl &url)
{
    if (url.isLocalFile()) return url.toLocalFile();
    if (url.scheme() == QLatin1String("qrc")) return QLatin1Char(':') + url.path();
    return url.toString();
}

// A decoration's moving frames are drawn at fewer pixels each than a still
// one, so a whole loop stays a few megabytes.
constexpr qsizetype stillPixels = 3'000'000;
constexpr qsizetype framePixels = 1'200'000;
// Pictures are lit this many times finer than shown, to be averaged, up to so
// many pixels: the few of a small one at once; a larger one's after its plain
// one has shown, and a whole loop's as long as that is a few seconds' work.
constexpr int finerTimes = 2;
constexpr double finePixelsAtOnce = 120'000;
constexpr double finePixels = 1'600'000;
constexpr double fineLoopPixels = 16'000'000;
// How much text of a loop's scenes is kept between its two passes. (A twisted
// vine's are 29 MB; most are 1 to 5.)
constexpr qsizetype keptScenes = 40'000'000;

struct Request
{
    QString input;
    QString directory;
    qreal scale = 1;
    bool finer = false;
    bool relief = false;
    qreal underside = 0;
    int triangles = 60000;
    int generation = 0;
    std::shared_ptr<std::atomic<int>> wanted;
    // The icons that parts of the decoration are shaped as: those of the
    // application launcher and the buttons on its hilt (hiltPiecesIn), and
    // what stands there where one cannot be read.
    QList<ArchDock::IconPictureSource> icons;
    QList<QImage> spareIcons;
    QPointer<DecorationBaker> baker;
};

void deliver(const Request &request, int index, int count, qreal loop, const DecorationBaker::Fitted &fitted,
             const DecorationBaker::Places &places, const ArchDock::DecorationBake &bake,
             DecorationBaker::Pass pass = DecorationBaker::Pass::Only)
{
    QMetaObject::invokeMethod(
        QCoreApplication::instance(),
        [request, index, count, loop, fitted, places, bake, pass]() {
            if (request.baker)
                request.baker->acceptFrame(request.generation, index, count, loop, fitted, places, bake, pass);
        },
        Qt::QueuedConnection);
}

// Whether newer settings, or none, are wanted by now.
std::function<bool()> cancelledFor(const Request &request)
{
    return [wanted = request.wanted, generation = request.generation]() {
        return ArchDock::DecorationWorker::stopping() || wanted->load() != generation;
    };
}

void fail(const Request &request, const QString &error)
{
    ArchDock::DecorationBake failed;
    failed.error = error;
    deliver(request, 0, 1, 0, {}, {}, failed);
}

void deliverSolid(const Request &request, qreal halfWidth, const DecorationBaker::Places &places,
                  const std::shared_ptr<const ArchDock::DecorationSurface> &surface,
                  const std::shared_ptr<const ArchDock::ReliefMesh> &solid,
                  const std::shared_ptr<const ArchDock::DecorationTubes> &tubes, const QVariantList &iconHeights)
{
    QMetaObject::invokeMethod(
        QCoreApplication::instance(),
        [request, halfWidth, places, surface, solid, tubes, iconHeights]() {
            if (request.baker)
                request.baker->acceptSolid(request.generation, halfWidth, places, surface, solid, tubes, iconHeights);
        },
        Qt::QueuedConnection);
}

// The places a scene names (DecorationScene.js).
DecorationBaker::Places placesIn(const QJsonObject &scene)
{
    QVariantList buttons;
    for (const QJsonValue &value : scene.value(QLatin1String("apart")).toArray())
    {
        QJsonObject button = value.toObject();
        button.remove(QLatin1String("elements"));
        buttons.append(button.toVariantMap());
    }
    return {scene.value(QLatin1String("launcher")).toVariant(),
            scene.value(QLatin1String("lightSpots")).toArray().toVariantList(),
            scene.value(QLatin1String("blades")).toArray().toVariantList(),
            scene.value(QLatin1String("buttons")).toVariant(),
            buttons};
}

// The names of the pictures of a bar's button that has its own (`button-0`,
// and `button-0:lights` for a group of its lights).
const QLatin1String buttonPicture("button-");

// How high a surface stands round a point (path pixels): the highest it is
// within a third of the band's half width, where an icon's foot rests.
qreal heightUnder(const ArchDock::DecorationSurface &surface, QPointF point)
{
    const int W = surface.size.width(), H = surface.size.height();
    if (W <= 0 || H <= 0) return 0;
    const double scale = surface.scale;
    const double cx = (point.x() - surface.bounds.x()) * scale, cy = (point.y() - surface.bounds.y()) * scale;
    const int r = std::max(1, int(std::lround(surface.halfWidth / 3)));
    float high = 0;
    for (int y = int(cy) - r; y <= int(cy) + r; ++y)
        for (int x = int(cx) - r; x <= int(cx) + r; ++x)
        {
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > double(r) * r) continue;
            const std::size_t i = std::size_t(y) * W + x;
            if (surface.cover[i] >= 0.5f) high = std::max(high, surface.rise[i]);
        }
    return high / scale;
}

// The height most of a surface's top lies at, and the highest it stands
// (path pixels): of every pixel it covers, the most common height to a
// tenth of a map pixel, and the greatest.
std::pair<qreal, qreal> reliefLevels(const ArchDock::DecorationSurface &surface)
{
    QHash<int, int> counts;
    float top = 0;
    int bestKey = 0, bestCount = 0;
    for (std::size_t i = 0; i < surface.cover.size() && i < surface.rise.size(); ++i)
    {
        if (surface.cover[i] < 0.5f) continue;
        top = std::max(top, surface.rise[i]);
        const int key = int(std::lround(surface.rise[i] * 10.0f));
        const int count = ++counts[key];
        if (count > bestCount) { bestCount = count; bestKey = key; }
    }
    const qreal scale = surface.scale > 0 ? surface.scale : 1;
    return { bestCount > 0 ? bestKey / 10.0 / scale : 0.0, top / scale };
}

// The solid and its tubes with no more triangles than can be told apart
// (lighten), after picking the points that say where the decoration is.
void makeLighter(ArchDock::ReliefMesh &solid, ArchDock::DecorationTubes &tubes, const ArchDock::DecorationSurface &surface,
                 const QVariantList &blades)
{
    static_assert(ArchDock::ReliefMesh::stride == ArchDock::TubeMesh::stride, "one vertex layout for both");
    constexpr std::size_t stride = ArchDock::ReliefMesh::stride, most = 2400;
    const std::array<const std::vector<float> *, 3> parts{&solid.vertices, &tubes.mesh.vertices, &tubes.plasma.vertices};
    std::size_t count = 0;
    for (const auto *part : parts) count += part->size() / stride;
    const std::size_t step = std::max<std::size_t>(1, count / most);
    for (const auto *part : parts)
        for (std::size_t at = 0; at + stride <= part->size(); at += step * stride)
            solid.places.emplace_back((*part)[at], (*part)[at + 1], (*part)[at + 2]);
    // One of the maps' pixels, which are half the size of the screen's: no
    // point moves further than that.
    const float pixel = 1.0f / std::max(0.01f, float(surface.scale));
    // The vertex shaders move points: the far half (y above 0) folds up, and
    // blades slide back into their hilt. No triangle may span either line,
    // nor a long stretch of a blade, whose picture slides along with it.
    struct Mouth { float wayX, wayY, at; };
    std::vector<Mouth> mouths;
    for (const QVariant &each : blades)
    {
        const QVariantMap blade = each.toMap();
        const auto number = [&blade](const char *name) { return blade.value(QLatin1String(name)).toFloat(); };
        const float wayX = number("dx"), wayY = -number("dy");
        mouths.push_back({wayX, wayY, number("x") * wayX - number("y") * wayY});
    }
    const float stretch = std::max(4 * pixel, float(surface.halfWidth) * pixel);
    const auto lines = [&](const float *vertex) {
        std::array<float, 3> line{std::max(0.0f, vertex[1]), 0.0f, 0.0f};
        for (const Mouth &mouth : mouths)
            line[1] += std::max(0.0f, vertex[0] * mouth.wayX + vertex[1] * mouth.wayY - mouth.at);
        // Up and down evenly, turning after every stretch: straight, and so
        // free to be one triangle, only as far as that.
        const float place = line[1] / stretch;
        line[2] = std::abs(place - 2 * std::round(place / 2)) * stretch;
        return line;
    };
    // A vertex's own seven values, a normal, a place on a picture and two
    // more, and those lines.
    const auto lighter = [&](std::vector<float> &vertices, std::vector<quint32> &indices, const std::array<float, 7> &own,
                             const std::vector<quint32> &outline = {}) {
        std::vector<float> values;
        values.reserve(vertices.size());
        for (std::size_t at = 0; at + stride <= vertices.size(); at += stride)
        {
            values.insert(values.end(), &vertices[at] + 3, &vertices[at] + stride);
            const std::array<float, 3> line = lines(&vertices[at]);
            values.insert(values.end(), line.begin(), line.end());
        }
        std::vector<float> weights(own.begin(), own.end());
        weights.insert(weights.end(), {1.0f, 1.0f, 1.0f});
        ArchDock::lighten(vertices, indices, values, weights, pixel, outline);
    };
    // A normal's turn as far as it would shift what is mirrored there, a
    // place on a picture as far as it would shift the picture.
    const float turn = 8 * pixel;
    lighter(solid.vertices, solid.indices, {turn, turn, turn, float(surface.size.width()) * pixel,
                                            float(surface.size.height()) * pixel, 4 * pixel, 4 * pixel}, solid.outline);
    std::vector<quint32>().swap(solid.outline);
    lighter(tubes.mesh.vertices, tubes.mesh.indices, {turn, turn, turn, 40 * pixel, 40 * pixel, 4 * pixel, 40 * pixel});
    // Plasma's threads are drawn inside its column, where every value shifts
    // them by its share of the column's radius.
    const float radius = std::max(pixel, tubes.plasmaRadius);
    lighter(tubes.plasma.vertices, tubes.plasma.indices, {radius, radius, radius, radius, radius, radius, radius});
}

// On the worker's thread: the decoration worked out as one still scene and
// made a solid with its surface maps, for a 3D scene.
void makeSolid(const QJSValue &job, const Request &request, qreal halfWidth, const std::function<bool()> &cancelled)
{
    const QJSValue text = job.property(QStringLiteral("sceneText"))
                              .call({QJSValue(request.input), QJSValue(-1.0), QJSValue(halfWidth)});
    if (text.isError()) return fail(request, QStringLiteral("scripts-failed: ") + text.toString());
    const QJsonObject scene = QJsonDocument::fromJson(text.toString().toUtf8()).object();
    if (scene.isEmpty()) return fail(request, QStringLiteral("scripts-failed"));
    auto surface = std::make_shared<ArchDock::DecorationSurface>(ArchDock::decorationSurface(
        scene, request.directory + QStringLiteral("/materials"), request.scale, stillPixels, cancelled));
    if (surface->error == QLatin1String("cancelled") || cancelled()) return;
    if (!surface->error.isEmpty()) return fail(request, surface->error);
    // Its maps carried past its outline; a soft decoration (a nebula) with no
    // straight wall round it, its edge rounded, the top curving down and the
    // underside up to meet halfway round the outline.
    ArchDock::fillSurfaceMargins(*surface);
    if (scene.value(QLatin1String("roundEdges")).toBool()) ArchDock::roundSurfaceEdges(*surface, float(request.underside));
    if (cancelled()) return;
    auto solid = std::make_shared<ArchDock::ReliefMesh>(
        ArchDock::reliefMesh(*surface, float(request.underside), request.triangles,
                             scene.value(QLatin1String("wallsTurnBack")).toBool()));
    if (cancelled()) return;
    // What is round all the way round, swept as tubes.
    auto tubes = std::make_shared<ArchDock::DecorationTubes>(ArchDock::decorationTubes(
        scene.value(QLatin1String("tubes")).toArray(), scene.value(QLatin1String("tubeMarks")).toArray(), float(halfWidth),
        request.directory + QStringLiteral("/materials")));
    ArchDock::addPlasma(*tubes, scene.value(QLatin1String("plasma")).toObject());
    if (cancelled()) return;
    if (solid->indices.empty() && tubes->mesh.indices.empty() && tubes->plasma.indices.empty()) return fail(request, QStringLiteral("empty-solid"));
    makeLighter(*solid, *tubes, *surface, scene.value(QLatin1String("blades")).toArray().toVariantList());
    if (cancelled()) return;
    QVariantList heights;
    for (const QJsonValue &point : scene.value(QLatin1String("iconPoints")).toArray())
    {
        const QJsonArray pair = point.toArray();
        const QPointF at(pair.at(0).toDouble(), pair.at(1).toDouble());
        heights.append(std::max(heightUnder(*surface, at), qreal(ArchDock::tubeHeightAt(*tubes, at))));
    }
    // Its round lights, each with how high it stands, to be found under the
    // pointer in the scene.
    DecorationBaker::Places places = placesIn(scene);
    for (QVariant &each : places.lightSpots)
    {
        QVariantMap spot = each.toMap();
        spot.insert(QStringLiteral("z"), heightUnder(*surface, QPointF(spot.value(QStringLiteral("x")).toDouble(),
                                                                        spot.value(QStringLiteral("y")).toDouble())));
        each = spot;
    }
    std::tie(surface->levelMost, surface->levelTop) = reliefLevels(*surface);
    for (std::vector<float> *used : { &surface->cover, &surface->rise, &surface->edgeAlong, &surface->edgeLevel })
        std::vector<float>().swap(*used);
    deliverSolid(request, halfWidth, places, surface, solid, tubes, heights);
}

// The shape an input's outline makes (rings of {x, y} or [x, y] points, path
// pixels; even-odd, so a ring inside another is a hole), empty when it has
// none.
QPainterPath outlineOf(const QJsonValue &value)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    for (const QJsonValue &ring : value.toArray())
    {
        QPolygonF polygon;
        for (const QJsonValue &point : ring.toArray())
        {
            if (point.isArray())
                polygon << QPointF(point.toArray().at(0).toDouble(), point.toArray().at(1).toDouble());
            else
                polygon << QPointF(point.toObject().value(QLatin1String("x")).toDouble(),
                                   point.toObject().value(QLatin1String("y")).toDouble());
        }
        if (polygon.size() < 3) continue;
        path.addPolygon(polygon);
        path.closeSubpath();
    }
    return path;
}

// Every picture of a lit frame cut to `outline` (path pixels), its edge
// smoothed: what lies outside, the cast shadow and the halos included, is
// gone; what lies inside is as lit. Each picture keeps only the outline's
// box (a stand uploads no more than its top), and a group of lights left
// with nothing is dropped.
void cutToOutline(ArchDock::DecorationBake &bake, const QPainterPath &outline)
{
    QStringList emptied;
    for (auto layer = bake.layers.begin(); layer != bake.layers.end(); ++layer)
    {
        QImage &picture = layer.value();
        if (picture.isNull()) continue;
        if (picture.format() != QImage::Format_ARGB32_Premultiplied)
            picture = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const QRect rect = bake.rects.value(layer.key()).toRect();
        // Path pixels to this picture's own: from the bounds' corner, at the
        // pictures' scale, less where the picture lies in the whole.
        const QTransform toPicture = QTransform::fromTranslate(-bake.bounds.x(), -bake.bounds.y())
                                     * QTransform::fromScale(bake.scale, bake.scale)
                                     * QTransform::fromTranslate(-rect.x(), -rect.y());
        // The outline as a mask over the whole picture (nothing outside it),
        // then the picture kept only where the mask is: every channel at
        // once, as its colours are premultiplied.
        QImage mask(picture.size(), QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::transparent);
        {
            QPainter shape(&mask);
            shape.setRenderHint(QPainter::Antialiasing);
            shape.setTransform(toPicture);
            shape.fillPath(outline, Qt::white);
        }
        {
            QPainter painter(&picture);
            painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            painter.drawImage(0, 0, mask);
        }
        const QRect box = toPicture.map(outline).boundingRect().toAlignedRect().intersected(picture.rect());
        if (box.isEmpty())
        {
            if (layer.key() != QLatin1String("base")) emptied.append(layer.key());
            continue;
        }
        if (box != picture.rect())
        {
            picture = picture.copy(box);
            bake.rects.insert(layer.key(), box.translated(rect.topLeft()));
        }
        if (layer.key() == QLatin1String("base")) continue;
        bool lit = false;
        for (int y = 0; y < picture.height() && !lit; ++y)
        {
            const QRgb *line = reinterpret_cast<const QRgb *>(picture.constScanLine(y));
            for (int x = 0; x < picture.width() && !lit; ++x)
                lit = qAlpha(line[x]) != 0;
        }
        if (!lit) emptied.append(layer.key());
    }
    for (const QString &name : std::as_const(emptied))
    {
        bake.layers.remove(name);
        bake.rects.remove(name);
    }
}

// Which of the choices names what stands on a blade's hilt in a bar, or comes
// out of what stands there, by icon: [{icon, button}] each.
QString hiltPiecesIn(const QJsonObject &choices)
{
    return choices.contains(QLatin1String("hiltButtons")) ? QStringLiteral("hiltButtons") : QStringLiteral("hiltPieces");
}

// What the scripts ask of those icons: how each is made a piece of the hilt.
void tellOfIcons(QString &input, const QList<QImage> &icons)
{
    QJsonObject object = QJsonDocument::fromJson(input.toUtf8()).object();
    QJsonObject choices = object.value(QLatin1String("choices")).toObject();
    const QString list = hiltPiecesIn(choices);
    QJsonArray pieces = choices.value(list).toArray();
    for (qsizetype k = 0; k < pieces.size(); ++k)
    {
        QJsonObject piece = pieces.at(k).toObject();
        static const QRegularExpression symbol(QStringLiteral("-symbolic(\\.svgz?)?$"));
        piece.insert(QStringLiteral("kind"),
                     piece.value(QLatin1String("button")).toBool() ? ArchDock::hiltPieceOf(icons.value(k))
                         : ArchDock::launcherPieceOf(icons.value(k), piece.value(QLatin1String("icon")).toString().contains(symbol)));
        // A dark picture needs light behind it, and a disc is a button already.
        piece.insert(QStringLiteral("dark"), ArchDock::lightnessOf(icons.value(k)) < 0.35f);
        piece.insert(QStringLiteral("disc"), ArchDock::isDisc(icons.value(k)));
        pieces.replace(k, piece);
    }
    choices.insert(list, pieces);
    object.insert(QStringLiteral("choices"), choices);
    input = QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

// A decoration's frames as they are worked out: what they share, and which
// is next.
struct Loop
{
    Request request;
    QList<QImage> icons;
    QPainterPath outline;
    int frames = 0, next = 0;
    // How many times finer than shown its pictures are lit, and which these are.
    int times = 1;
    DecorationBaker::Pass pass = DecorationBaker::Pass::Only;
    qreal length = 0;
    DecorationBaker::Fitted fitted;
    QJsonValue bounds;
    // Each frame's scene from the first pass, for the finer one: a whole loop's
    // take seconds to work out. Empty where that would be too much to keep.
    QList<QByteArray> scenes;
    qsizetype kept = 0;
    // The buttons with pictures of their own as they were last lit, and what of.
    QList<std::pair<QJsonObject, ArchDock::DecorationBake>> buttons;
    ArchDock::DecorationStill still;
};

// How many pixels a scene has, lit the finer way.
double finerPixelsOf(const QJsonObject &scene, qreal scale)
{
    const QJsonObject box = scene.value(QLatin1String("bounds")).toObject();
    return box.value(QLatin1String("width")).toDouble() * box.value(QLatin1String("height")).toDouble()
        * scale * scale * finerTimes * finerTimes;
}

// A scene lit `times` finer than it is shown, and averaged.
ArchDock::DecorationBake lit(const Loop &loop, const QJsonObject &scene, qreal scale, int times, qsizetype pixels,
                             const std::function<bool()> &cancelled, ArchDock::DecorationStill *still = nullptr)
{
    return ArchDock::averaged(ArchDock::bakeDecoration(scene, loop.request.directory + QStringLiteral("/materials"), scale * times,
                                                       pixels * times * times, cancelled, loop.icons, still, times), times);
}

// A bar's buttons apart from the rest (`apart`, DecorationScene.buttonsApart):
// each lit by itself into pictures of its own, which move under the pointer,
// and laid into the whole's. One that stays as it is through a loop is lit once.
bool bakeButtons(Loop &loop, QJsonObject scene, ArchDock::DecorationBake &whole, const std::function<bool()> &cancelled)
{
    const QJsonArray apart = scene.take(QLatin1String("apart")).toArray();
    scene.insert(QStringLiteral("shine"), true);
    for (qsizetype k = 0; k < apart.size(); ++k)
    {
        const QJsonObject own = apart.at(k).toObject();
        if (k == loop.buttons.size()) loop.buttons.append(std::pair(QJsonObject(), ArchDock::DecorationBake()));
        auto &[made, bake] = loop.buttons[k];
        if (made != own)
        {
            scene.insert(QStringLiteral("elements"), own.value(QLatin1String("elements")));
            scene.insert(QStringLiteral("bounds"), own.value(QLatin1String("bounds")));
            const bool finer = loop.request.finer && finerPixelsOf(scene, whole.scale) <= finePixelsAtOnce;
            bake = lit(loop, scene, whole.scale, finer ? finerTimes : loop.times, framePixels, cancelled);
            made = own;
        }
        if (bake.error == QLatin1String("cancelled")) return false;
        const QPointF corner = QPointF(bake.bounds.topLeft() - whole.bounds.topLeft()) * whole.scale;
        const qreal larger = whole.scale / bake.scale;
        for (auto it = bake.layers.cbegin(); it != bake.layers.cend(); ++it)
        {
            const QString name = buttonPicture + QString::number(k)
                + (it.key() == QLatin1String("base") ? QString() : QLatin1Char(':') + it.key());
            const QRectF rect = bake.rects.value(it.key());
            whole.layers.insert(name, it.value());
            whole.rects.insert(name, QRectF(rect.topLeft() * larger + corner, rect.size() * larger));
        }
    }
    return true;
}

// One frame, handed back as soon as it is lit. The next is a job of its own,
// at the end of the queue: another panel's first picture, or an icon, does
// not wait for a whole loop.
void bakeFrame(ArchDock::DecorationScripts &scripts, Loop loop)
{
    const Request &request = loop.request;
    const std::function<bool()> cancelled = cancelledFor(request);
    if (cancelled()) return;
    QByteArray made;
    if (loop.pass == DecorationBaker::Pass::Finer && loop.next < loop.scenes.size()) made = std::exchange(loop.scenes[loop.next], {});
    if (made.isEmpty())
    {
        QString error;
        const QJSValue job = scripts.module(request.directory + QStringLiteral("/DecorationJob.js"), &error);
        if (job.isUndefined()) return fail(request, QStringLiteral("scripts-unavailable: ") + error);
        const QJSValue text = job.property(QStringLiteral("sceneText"))
                                  .call({QJSValue(request.input), QJSValue(loop.frames ? double(loop.next) / loop.frames : -1.0),
                                         QJSValue(loop.fitted.halfWidth)});
        if (text.isError()) return fail(request, QStringLiteral("scripts-failed: ") + text.toString());
        made = text.toString().toUtf8();
    }
    QJsonObject scene = QJsonDocument::fromJson(made).object();
    if (scene.isEmpty()) return fail(request, QStringLiteral("scripts-failed"));
    if (loop.frames)
    {
        // Every frame of a loop lies in the same box: the first frame's,
        // with room for what moves out of it.
        if (loop.next == 0)
        {
            QJsonObject box = scene.value(QLatin1String("bounds")).toObject();
            const double room = std::ceil(loop.fitted.halfWidth);
            box.insert(QStringLiteral("x"), box.value(QLatin1String("x")).toDouble() - room);
            box.insert(QStringLiteral("y"), box.value(QLatin1String("y")).toDouble() - room);
            box.insert(QStringLiteral("width"), box.value(QLatin1String("width")).toDouble() + 2 * room);
            box.insert(QStringLiteral("height"), box.value(QLatin1String("height")).toDouble() + 2 * room);
            loop.bounds = box;
        }
        scene.insert(QStringLiteral("bounds"), loop.bounds);
    }
    const DecorationBaker::Places places = placesIn(scene);
    if (request.finer && loop.next == 0 && loop.pass == DecorationBaker::Pass::Only)
    {
        const double pixels = finerPixelsOf(scene, request.scale), all = pixels * std::max(1, loop.frames);
        if (all <= finePixelsAtOnce) loop.times = finerTimes;
        else if (pixels <= finePixels && all <= fineLoopPixels) loop.pass = DecorationBaker::Pass::First;
    }
    if (loop.pass == DecorationBaker::Pass::First)
    {
        const bool keep = loop.kept + made.size() <= keptScenes;
        if (keep)
        {
            // toUtf8() takes room for three bytes a character.
            made.squeeze();
            loop.kept += made.size();
        }
        loop.scenes.append(keep ? made : QByteArray());
    }
    ArchDock::DecorationBake frame = lit(loop, scene, request.scale, loop.times, loop.frames ? framePixels : stillPixels,
                                         cancelled, loop.frames ? &loop.still : nullptr);
    if (frame.error == QLatin1String("cancelled")) return;
    if (frame.error.isEmpty() && !bakeButtons(loop, scene, frame, cancelled)) return;
    if (!loop.outline.isEmpty() && frame.error.isEmpty()) cutToOutline(frame, loop.outline);
    const int count = std::max(1, loop.frames);
    deliver(request, loop.next, count, loop.length, loop.fitted, places, frame, loop.pass);
    if (!frame.error.isEmpty()) return;
    if (++loop.next >= count)
    {
        if (loop.pass != DecorationBaker::Pass::First) return;
        // All of them once more, finer.
        loop.pass = DecorationBaker::Pass::Finer;
        loop.times = finerTimes;
        loop.next = 0;
        loop.buttons.clear();
        loop.still = {};
    }
    ArchDock::DecorationWorker::post([loop](ArchDock::DecorationScripts &later) { bakeFrame(later, loop); });
}

// On the worker's thread: the decoration laid out, and its first frame lit.
void bake(ArchDock::DecorationScripts &scripts, Request request)
{
    const std::function<bool()> cancelled = cancelledFor(request);
    if (cancelled()) return;
    Loop loop;
    for (const ArchDock::IconPictureSource &source : request.icons)
    {
        loop.icons.append(ArchDock::withoutEmptyRoom(ArchDock::iconPicture(source)));
        if (loop.icons.last().isNull())
            loop.icons.last() = ArchDock::withoutEmptyRoom(request.spareIcons.value(loop.icons.size() - 1));
    }
    if (!loop.icons.isEmpty()) tellOfIcons(request.input, loop.icons);
    QString error;
    const QJSValue job = scripts.module(request.directory + QStringLiteral("/DecorationJob.js"), &error);
    if (job.isUndefined()) return fail(request, QStringLiteral("scripts-unavailable: ") + error);
    const QJsonObject prepared =
        QJsonDocument::fromJson(job.property(QStringLiteral("prepare")).call({QJSValue(request.input)}).toString().toUtf8()).object();
    if (prepared.contains(QLatin1String("error")) || prepared.isEmpty())
        return fail(request, prepared.value(QLatin1String("error")).toString(QStringLiteral("scripts-failed")));
    loop.frames = prepared.value(QLatin1String("frames")).toInt();
    loop.length = prepared.value(QLatin1String("loop")).toDouble();
    loop.fitted = {prepared.value(QLatin1String("halfWidth")).toDouble(),
                   prepared.value(QLatin1String("reachIn")).toDouble(), prepared.value(QLatin1String("reachOut")).toDouble(),
                   prepared.value(QLatin1String("clearStart")).toDouble(), prepared.value(QLatin1String("clearEnd")).toDouble(),
                   prepared.value(QLatin1String("designedIn")).toDouble(),
                   prepared.value(QLatin1String("designedOut")).toDouble(),
                   prepared.value(QLatin1String("look")).toString(), prepared.value(QLatin1String("length")).toDouble()};
    if (request.relief) return makeSolid(job, request, loop.fitted.halfWidth, cancelled);
    loop.outline = outlineOf(
        QJsonDocument::fromJson(request.input.toUtf8()).object().value(QLatin1String("outline")));
    loop.request = std::move(request);
    bakeFrame(scripts, std::move(loop));
}

} // namespace

DecorationBaker::DecorationBaker(QObject *parent)
    : QObject(parent)
{
    // Settings that change together (a new path and a new size while a
    // panel is laid out) are worked out once.
    m_delay.setSingleShot(true);
    m_delay.setInterval(0);
    connect(&m_delay, &QTimer::timeout, this, &DecorationBaker::start);
}

DecorationBaker::~DecorationBaker()
{
    // Nothing more is wanted: a job still running stops.
    m_wanted->store(-1);
}

void DecorationBaker::setDirectory(const QUrl &directory)
{
    if (m_directory == directory) return;
    m_directory = directory;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setDecoration(const QString &decoration)
{
    if (m_decoration == decoration) return;
    m_decoration = decoration;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setDecorationData(const QVariant &data)
{
    m_decorationData = data;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setPath(const QVariant &path)
{
    m_path = path;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setHalfWidth(qreal halfWidth)
{
    if (qFuzzyCompare(m_halfWidth, halfWidth)) return;
    m_halfWidth = halfWidth;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setIconPlaces(const QVariant &places)
{
    m_iconPlaces = places;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setChoices(const QVariant &choices)
{
    m_choices = choices;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setAnimated(bool animated)
{
    if (m_animated == animated) return;
    m_animated = animated;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setEnds(qreal ends)
{
    if (qFuzzyCompare(m_ends, ends)) return;
    m_ends = ends;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setFit(const QVariant &fit)
{
    m_fit = fit;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setHolds(const QString &holds)
{
    if (m_holds == holds) return;
    m_holds = holds;
    emit inputChanged();
}

void DecorationBaker::setClip(const QVariant &clip)
{
    m_clip = clip;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setOutline(const QVariant &outline)
{
    m_outline = outline;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setScale(qreal scale)
{
    if (qFuzzyCompare(m_scale, scale)) return;
    m_scale = scale;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setFiner(bool finer)
{
    if (m_finer == finer) return;
    m_finer = finer;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setRelief(bool relief)
{
    if (m_relief == relief) return;
    m_relief = relief;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setUnderside(qreal underside)
{
    if (qFuzzyCompare(m_underside, underside)) return;
    m_underside = underside;
    emit inputChanged();
    schedule();
}

void DecorationBaker::setTriangles(int triangles)
{
    if (m_triangles == triangles) return;
    m_triangles = triangles;
    emit inputChanged();
    schedule();
}

void DecorationBaker::schedule()
{
    m_delay.start();
}

void DecorationBaker::takeNewSettings()
{
    if (!m_delay.isActive()) return;
    m_delay.stop();
    start();
}

void DecorationBaker::setBusy(bool busy)
{
    if (m_busy == busy) return;
    m_busy = busy;
    emit busyChanged();
}

void DecorationBaker::clearPictures(const QString &error)
{
    m_frames.clear();
    m_finerFrames.clear();
    m_refining = false;
    m_bounds = QRectF();
    m_layers.clear();
    m_buttonPictures.clear();
    m_frameCount = 0;
    m_loop = 0;
    m_fitted = {};
    m_places = {};
    m_rooms.clear();
    m_surface.reset();
    m_solid.reset();
    m_tubes.reset();
    m_iconHeights.clear();
    m_reliefBase = 0;
    m_reliefTop = 0;
    m_error = error;
    ++m_revision;
    emit baked();
}

void DecorationBaker::start()
{
    const QJsonValue path = jsonOf(m_path);
    const QJsonValue data = jsonOf(m_decorationData);
    const bool hasData = data.isObject() && !data.toObject().isEmpty();
    const QJsonObject input{{QStringLiteral("decoration"), hasData ? data : QJsonValue(m_decoration)},
                            {QStringLiteral("path"), path},
                            {QStringLiteral("halfWidth"), m_halfWidth},
                            {QStringLiteral("slots"), jsonOf(m_iconPlaces)},
                            {QStringLiteral("choices"), jsonOf(m_choices)},
                            {QStringLiteral("animated"), m_animated && !m_relief},
                            {QStringLiteral("relief"), m_relief},
                            {QStringLiteral("ends"), m_ends},
                            {QStringLiteral("fit"), jsonOf(m_fit)},
                            {QStringLiteral("clip"), jsonOf(m_clip)},
                            // A solid's maps are never cut: no outline in its
                            // settings, so a new one starts no bake.
                            {QStringLiteral("outline"), m_relief ? QJsonValue() : jsonOf(m_outline)}};
    // A theme's icon has the same name in the next theme, and in other colours.
    const QJsonObject choices = input.value(QLatin1String("choices")).toObject();
    const QJsonArray pieces = choices.value(hiltPiecesIn(choices)).toArray();
    const bool themed = std::any_of(pieces.begin(), pieces.end(), [](const QJsonValue &piece) {
        return ArchDock::isThemeIcon(piece.toObject().value(QLatin1String("icon")).toString());
    });
    if (themed && !m_followsIconTheme)
    {
        m_followsIconTheme = true;
        connect(&ArchDock::IconThemeWatch::instance(), &ArchDock::IconThemeWatch::changed, this, &DecorationBaker::schedule);
        connect(&ArchDock::IconThemeWatch::instance(), &ArchDock::IconThemeWatch::coloursChanged, this, &DecorationBaker::schedule);
    }
    const QString text = QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact))
                         + QLatin1Char('|') + QString::number(m_scale) + QLatin1Char('|') + m_directory.toString()
                         + (m_finer ? QStringLiteral("|finer") : QString())
                         + (m_relief ? QStringLiteral("|solid|%1|%2").arg(m_underside).arg(m_triangles) : QString())
                         + (themed ? QStringLiteral("|icons|%1|").arg(ArchDock::IconThemeWatch::instance().revision())
                                         + ArchDock::themeIconColours()
                                   : QString());
    // The same settings again (a panel laid out anew where it was): the
    // pictures stand.
    if (text == m_input) return;
    m_input = text;
    const int generation = ++m_generation;
    m_wanted->store(generation);
    if ((m_decoration.isEmpty() && !hasData) || !path.isObject() || m_directory.isEmpty())
    {
        setBusy(false);
        if (!m_frames.isEmpty() || m_solid || m_tubes || !m_error.isEmpty()) clearPictures(QString());
        return;
    }
    setBusy(true);
    Request request;
    request.input = QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact));
    request.directory = folderOf(m_directory);
    request.scale = m_scale;
    request.finer = m_finer && m_scale < 1.5;
    request.relief = m_relief;
    request.underside = m_underside;
    request.triangles = m_triangles;
    request.generation = generation;
    request.wanted = m_wanted;
    for (const QJsonValue &value : pieces)
    {
        const QJsonObject piece = value.toObject();
        request.icons.append(ArchDock::iconPictureSource(piece.value(QLatin1String("icon")).toString()));
        // The launcher or a button stands there all the same: a common icon for
        // a file that is gone, or one its theme does not have.
        QImage spare;
        if (request.icons.last().themed.isNull())
            for (const char *name : {piece.value(QLatin1String("button")).toBool() ? "system-shutdown" : "start-here-kde",
                                     "application-x-executable"})
                if (spare.isNull()) spare = ArchDock::iconPictureSource(QLatin1String(name)).themed;
        request.spareIcons.append(spare);
    }
    request.baker = this;
    ArchDock::DecorationWorker::whenTidied([] { ArchDock::forgetMaterialPictures(); });
    ArchDock::DecorationWorker::post([request](ArchDock::DecorationScripts &scripts) { bake(scripts, request); });
}

void DecorationBaker::keepRoom(Fitted &fitted, Places &places)
{
    if (fitted.look.isEmpty()) return;
    const QString of = fitted.look + m_holds;
    const auto before = std::find_if(m_rooms.cbegin(), m_rooms.cend(), [&of](const Rooms &rooms) { return rooms.of == of; });
    Rooms rooms = before == m_rooms.cend() ? Rooms{of, 0, {}} : *before;
    if (before != m_rooms.cend()) m_rooms.erase(before);
    const auto near = [&fitted, this](qreal length) { return length > 0 && std::abs(fitted.length - length) <= 6 * m_halfWidth; };
    const bool known = near(rooms.length);
    rooms.length = fitted.length;
    QVariantMap buttons = places.buttons.toMap(), hold = buttons.value(QStringLiteral("hold")).toMap();
    const QString start = QStringLiteral("start"), end = QStringLiteral("end");
    std::array<qreal, 6> room{fitted.clearStart, fitted.clearEnd, -fitted.reachIn, -fitted.reachOut,
                              hold.value(start).toReal(), hold.value(end).toReal()};
    for (std::size_t k = 0; k < room.size(); ++k)
    {
        Room &kept = rooms.room[k];
        if (known && room[k] > kept.given)
            kept.length = fitted.length;
        else if (known && near(kept.length))
            room[k] = kept.given;
        kept.given = room[k];
    }
    m_rooms.prepend(rooms);
    if (m_rooms.size() > 6) m_rooms.removeLast();
    fitted.clearStart = room[0];
    fitted.clearEnd = room[1];
    fitted.reachIn = -room[2];
    fitted.reachOut = -room[3];
    if (hold.isEmpty()) return;
    hold.insert(start, room[4]);
    hold.insert(end, room[5]);
    buttons.insert(QStringLiteral("hold"), hold);
    places.buttons = buttons;
}

void DecorationBaker::acceptFrame(int generation, int index, int count, qreal loop, const Fitted &fitted,
                                  const Places &places, const ArchDock::DecorationBake &bake, Pass pass)
{
    // Only the newest settings' pictures are kept.
    takeNewSettings();
    if (generation != m_generation) return;
    if (!bake.error.isEmpty())
    {
        setBusy(false);
        clearPictures(bake.error);
        return;
    }
    QList<ArchDock::DecorationBake> &frames = pass == Pass::Finer ? m_finerFrames : m_frames;
    if (index == 0) m_finerFrames.clear();
    if (index == 0 && pass != Pass::Finer)
    {
        m_frames.clear();
        m_refining = pass == Pass::First;
        m_surface.reset();
        m_solid.reset();
        m_tubes.reset();
        m_iconHeights.clear();
        m_bounds = QRectF(bake.bounds);
        m_pictureScale = bake.scale;
        m_frameCount = count;
        m_loop = loop;
        m_fitted = fitted;
        m_places = places;
        keepRoom(m_fitted, m_places);
        m_error.clear();
    }
    else if (index != frames.size())
    {
        return;
    }
    ArchDock::DecorationBake frame = bake;
    // A picture no different from the first frame's is the first frame's,
    // so a loop keeps one copy of what does not move.
    if (!frames.isEmpty())
        for (auto it = frame.layers.begin(); it != frame.layers.end(); ++it)
        {
            const ArchDock::DecorationBake &first = frames.constFirst();
            const auto same = first.layers.constFind(it.key());
            if (same != first.layers.constEnd() && first.rects.value(it.key()) == frame.rects.value(it.key()) && *same == *it)
                *it = *same;
        }
    frames.append(frame);
    const bool complete = frames.size() >= m_frameCount;
    // The first frame shows at once; the others when the loop is whole, and
    // finer ones when all of them are.
    if ((index != 0 || pass == Pass::Finer) && !complete) return;
    if (pass == Pass::Finer)
    {
        m_frames = std::exchange(m_finerFrames, {});
        m_pictureScale = bake.scale;
        m_refining = false;
    }
    QStringList names;
    for (const ArchDock::DecorationBake &each : std::as_const(m_frames))
        for (auto it = each.layers.cbegin(); it != each.layers.cend(); ++it)
            if (it.key() != QLatin1String("base") && !names.contains(it.key())) names.append(it.key());
    names.sort();
    // A button's own pictures go with that button.
    m_layers = names.filter(QRegularExpression(QStringLiteral("^(?!%1)").arg(buttonPicture)));
    m_buttonPictures.clear();
    for (qsizetype k = 0; k < m_places.apart.size(); ++k)
    {
        const QString picture = buttonPicture + QString::number(k);
        QStringList lights;
        for (const QString &name : std::as_const(names))
            if (name.startsWith(picture + QLatin1Char(':')) && !name.endsWith(QLatin1String(":shine")))
                lights.append(name.mid(picture.size() + 1));
        const bool moving = std::any_of(names.cbegin(), names.cend(), [this, &picture](const QString &name) {
            return name.startsWith(picture) && layerKeys(name).size() > 1; });
        QVariantMap own = m_places.apart.at(k).toMap();
        own.insert({{QStringLiteral("picture"), picture}, {QStringLiteral("lights"), lights}, {QStringLiteral("moving"), moving}});
        m_buttonPictures.append(own);
    }
    if (complete) setBusy(false);
    ++m_revision;
    emit baked();
}

void DecorationBaker::acceptSolid(int generation, qreal halfWidth, const Places &places,
                                  const std::shared_ptr<const ArchDock::DecorationSurface> &surface,
                                  const std::shared_ptr<const ArchDock::ReliefMesh> &solid,
                                  const std::shared_ptr<const ArchDock::DecorationTubes> &tubes, const QVariantList &iconHeights)
{
    takeNewSettings();
    if (generation != m_generation) return;
    m_frames.clear();
    m_surface = surface;
    m_solid = solid;
    m_tubes = tubes;
    m_refining = false;
    m_finerFrames.clear();
    m_iconHeights = iconHeights;
    m_reliefBase = surface->levelMost;
    m_reliefTop = surface->levelTop;
    m_bounds = QRectF(surface->bounds);
    m_pictureScale = surface->scale;
    m_frameCount = 1;
    m_loop = 0;
    m_fitted = {};
    m_fitted.halfWidth = halfWidth;
    m_places = places;
    m_buttonPictures.clear();
    m_error.clear();
    QStringList names = surface->lights.keys();
    names.sort();
    m_layers = names;
    setBusy(false);
    ++m_revision;
    emit baked();
}

QVariantList DecorationBaker::solidBox() const
{
    QVector3D least, greatest;
    bool found = false;
    const auto take = [&](const auto &mesh) {
        if (mesh.vertices.empty()) return;
        for (int axis = 0; axis < 3; ++axis)
        {
            least[axis] = found ? std::min(least[axis], mesh.minimum[axis]) : mesh.minimum[axis];
            greatest[axis] = found ? std::max(greatest[axis], mesh.maximum[axis]) : mesh.maximum[axis];
        }
        found = true;
    };
    if (m_solid) take(*m_solid);
    if (m_tubes) take(m_tubes->mesh);
    if (m_tubes) take(m_tubes->plasma);
    if (!found) return {};
    return {least.x(), least.y(), least.z(), greatest.x(), greatest.y(), greatest.z()};
}

QVariantMap DecorationBaker::plasma() const
{
    if (!m_tubes || m_tubes->plasma.indices.empty()) return {};
    return {{QStringLiteral("colour"), m_tubes->plasmaColour}, {QStringLiteral("core"), m_tubes->plasmaCore},
            {QStringLiteral("finish"), m_tubes->plasmaFinish}, {QStringLiteral("radius"), qreal(m_tubes->plasmaRadius)},
            {QStringLiteral("round"), qreal(m_tubes->plasmaRound)}};
}

QVariantList DecorationBaker::solidPoints(int most) const
{
    QVariantList points;
    if (!m_solid) return points;
    const std::vector<QVector3D> &places = m_solid->places;
    const std::size_t step = std::max<std::size_t>(1, places.size() / std::size_t(std::max(1, most)));
    for (std::size_t at = 0; at < places.size(); at += step)
        for (int axis = 0; axis < 3; ++axis) points.append(qreal(places[at][axis]));
    return points;
}

QRectF DecorationBaker::lightRect(const QString &name) const
{
    if (!m_surface || m_surface->size.isEmpty()) return {};
    const auto light = m_surface->lights.constFind(name);
    if (light == m_surface->lights.constEnd()) return {};
    const double w = m_surface->size.width(), h = m_surface->size.height();
    return QRectF(light->rect.x() / w, light->rect.y() / h, light->rect.width() / w, light->rect.height() / h);
}

QString DecorationBaker::colourOf(const QVariantMap &surface) const
{
    const QJsonObject asked = QJsonObject::fromVariantMap(surface);
    const QImage picture = ArchDock::materialAlbedo(folderOf(m_directory) + QStringLiteral("/materials"),
                                                    asked.value(QLatin1String("albedo")).toObject(),
                                                    asked.value(QLatin1String("recolour")).toObject(),
                                                    asked.value(QLatin1String("adjust")).toObject(), true);
    // The mean of what is seen of it.
    qint64 sum[3] = {0, 0, 0}, seen = 0;
    for (int y = 0; y < picture.height(); ++y)
        for (const uchar *pixel = picture.constScanLine(y), *end = pixel + picture.width() * 4; pixel != end; pixel += 4)
        {
            for (int k = 0; k < 3; ++k) sum[k] += pixel[k] * pixel[3];
            seen += pixel[3];
        }
    seen = std::max<qint64>(1, seen);
    return QColor(int(sum[0] / seen), int(sum[1] / seen), int(sum[2] / seen)).name();
}

QImage DecorationBaker::layerImage(const QString &name, int frame) const
{
    if (m_frames.isEmpty()) return {};
    return m_frames.at(std::clamp(frame, 0, int(m_frames.size()) - 1)).layers.value(name);
}

QRectF DecorationBaker::layerRect(const QString &name, int frame) const
{
    if (m_frames.isEmpty() || m_pictureScale <= 0) return {};
    const QRectF rect = m_frames.at(std::clamp(frame, 0, int(m_frames.size()) - 1)).rects.value(name);
    return QRectF(rect.x() / m_pictureScale, rect.y() / m_pictureScale, rect.width() / m_pictureScale,
                  rect.height() / m_pictureScale);
}

QList<qint64> DecorationBaker::layerKeys(const QString &name) const
{
    QList<qint64> keys;
    for (const ArchDock::DecorationBake &frame : m_frames)
    {
        const QImage image = frame.layers.value(name);
        if (!image.isNull() && !keys.contains(image.cacheKey())) keys.append(image.cacheKey());
    }
    return keys;
}
