// A decoration's round solids (a trunk, its branches) as swept tubes for a 3D
// scene: along each centre line a frame - the line's way, a side across it
// in the panel's plane and an up - carries a ring of points round it at the
// radius there, the rings joined into the tube's skin. The bark's picture is
// wrapped round it, its grain along the tube, as many whole times round and
// along a closed one as fit its size, so it meets itself without a seam; its
// heights move the skin in and out, so the bark stands out of the tube, and
// the normals are then taken from the faces round each point.
#include "DecorationTubes.h"

#include "DecorationLighting.h"

#include <QColor>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <utility>

namespace ArchDock
{
namespace
{

// Points round a tube.
constexpr int around = 24;

// A grey picture's value (0 to 1) at a texture coordinate, repeating.
float heightIn(const QImage &picture, float u, float v)
{
    if (picture.isNull()) return 0.5f;
    const int w = picture.width(), h = picture.height();
    const float x = (u - std::floor(u)) * float(w) - 0.5f, y = (v - std::floor(v)) * float(h) - 0.5f;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const float fx = x - float(x0), fy = y - float(y0);
    const auto at = [&](int xx, int yy) {
        xx = ((xx % w) + w) % w;
        yy = ((yy % h) + h) % h;
        return float(picture.constScanLine(yy)[xx]) / 255.0f;
    };
    return (at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy)
           + (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy;
}

class Builder
{
public:
    quint32 vertex(const QVector3D &p, const QVector3D &n, float u, float v, float kind, bool smooth)
    {
        const quint32 at = quint32(mesh.vertices.size() / TubeMesh::stride);
        mesh.vertices.insert(mesh.vertices.end(), {p.x(), p.y(), p.z(), n.x(), n.y(), n.z(), u, v, kind, 0.0f});
        smoothed.push_back(smooth);
        return at;
    }

    QVector3D position(quint32 v) const
    {
        const float *p = &mesh.vertices[std::size_t(v) * TubeMesh::stride];
        return QVector3D(p[0], p[1], p[2]);
    }

    QVector3D normal(quint32 v) const
    {
        const float *p = &mesh.vertices[std::size_t(v) * TubeMesh::stride];
        return QVector3D(p[3], p[4], p[5]);
    }

    // The last vertex's spare value (a mark's blue, a column's way's y).
    float &lastSpare() { return mesh.vertices.back(); }

    // A mark's point, in its own colour.
    quint32 marked(const QVector3D &p, const QVector3D &n, const QColor &colour, bool smooth)
    {
        const quint32 at = vertex(p, n, float(colour.redF()), float(colour.greenF()), 3, smooth);
        lastSpare() = float(colour.blueF());
        return at;
    }

    // The skin between two closed rows of as many points each, and between a
    // row and a point, facing each point's own way.
    void joinRows(const std::vector<quint32> &from, const std::vector<quint32> &to)
    {
        const std::size_t count = from.size();
        for (std::size_t k = 0; k < count; ++k)
        {
            const std::size_t next = (k + 1) % count;
            const QVector3D facing = normal(from[k]);
            triangle(from[k], from[next], to[k], facing);
            triangle(from[next], to[next], to[k], facing);
        }
    }
    void fan(const std::vector<quint32> &row, quint32 middle)
    {
        for (std::size_t k = 0; k < row.size(); ++k) triangle(row[k], row[(k + 1) % row.size()], middle, normal(middle));
    }

    // A triangle facing `facing`'s way; one with no area is left out.
    void triangle(quint32 a, quint32 b, quint32 c, const QVector3D &facing)
    {
        const QVector3D n = QVector3D::crossProduct(position(b) - position(a), position(c) - position(a));
        if (n.lengthSquared() < 1e-12f) return;
        if (QVector3D::dotProduct(n, facing) < 0) std::swap(b, c);
        mesh.indices.insert(mesh.indices.end(), {a, b, c});
    }

    // Points that are one point of the skin twice (where its picture's
    // edges meet), smoothed as one.
    void twins(quint32 a, quint32 b) { pairs.emplace_back(a, b); }

    TubeMesh finish()
    {
        // Each skin point's normal from the faces round it, weighted by
        // their size; a cut end keeps its own.
        const std::size_t count = mesh.vertices.size() / TubeMesh::stride;
        std::vector<QVector3D> sum(count);
        for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
        {
            const quint32 a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
            const QVector3D n = QVector3D::crossProduct(position(b) - position(a), position(c) - position(a));
            for (quint32 v : {a, b, c}) if (smoothed[v]) sum[v] += n;
        }
        for (const auto &[a, b] : pairs)
        {
            const QVector3D both = sum[a] + sum[b];
            sum[a] = sum[b] = both;
        }
        QVector3D lo(1e30f, 1e30f, 1e30f), hi(-1e30f, -1e30f, -1e30f);
        for (std::size_t v = 0; v < count; ++v)
        {
            float *p = &mesh.vertices[v * TubeMesh::stride];
            if (smoothed[v] && sum[v].lengthSquared() > 1e-20f)
            {
                const QVector3D n = sum[v].normalized();
                p[3] = n.x();
                p[4] = n.y();
                p[5] = n.z();
            }
            lo = QVector3D(std::min(lo.x(), p[0]), std::min(lo.y(), p[1]), std::min(lo.z(), p[2]));
            hi = QVector3D(std::max(hi.x(), p[0]), std::max(hi.y(), p[1]), std::max(hi.z(), p[2]));
        }
        if (count)
        {
            mesh.minimum = lo;
            mesh.maximum = hi;
        }
        return std::move(mesh);
    }

private:
    TubeMesh mesh;
    std::vector<bool> smoothed;
    std::vector<std::pair<quint32, quint32>> pairs;
};

// The frame at each point of a centre line: its way along, a side in the
// panel's plane, and its up.
struct Frames
{
    std::vector<QVector3D> way, side, up;
};

Frames framesAlong(const std::vector<QVector3D> &centre, bool closed)
{
    const int count = int(centre.size());
    Frames frames;
    for (int k = 0; k < count; ++k)
    {
        const QVector3D before = closed ? centre[(k - 1 + count) % count] : centre[std::max(0, k - 1)];
        const QVector3D after = closed ? centre[(k + 1) % count] : centre[std::min(count - 1, k + 1)];
        QVector3D t = after - before;
        t = t.lengthSquared() > 1e-12f ? t.normalized() : QVector3D(1, 0, 0);
        QVector3D s = QVector3D::crossProduct(QVector3D(0, 0, 1), t);
        s = s.lengthSquared() > 1e-8f ? s.normalized() : QVector3D(0, 1, 0);
        frames.way.push_back(t);
        frames.side.push_back(s);
        frames.up.push_back(QVector3D::crossProduct(t, s).normalized());
    }
    return frames;
}

// A tube's skin, to lay on it what is drawn on it: its centre line, how thick
// it is there and how its bark's picture runs.
struct Skin
{
    std::vector<QVector3D> centre;
    std::vector<float> radius, along;
    Frames frames;
    bool closed = false;
    bool grain = false;
    float length = 1;
    float roundRepeats = 1;
};

// The place on a tube under a point of the panel (y down), `above` the tube
// there: with the way out of it, and where the bark's picture is there.
struct Laid
{
    QVector3D at, out;
    float u = 0, v = 0;
    // How far the point lies past the tube's side (below 0: over it), and how
    // high the tube is under it.
    float past = 0, high = 0;
};

Laid laidOn(const std::vector<Skin> &skins, float x, float y, float above)
{
    Laid laid;
    float best = 1e30f;
    const QVector3D p(x, -y, 0);
    for (const Skin &skin : skins)
    {
        const std::size_t count = skin.centre.size();
        for (std::size_t k = 0; k + (skin.closed ? 0 : 1) < count; ++k)
        {
            const std::size_t n = (k + 1) % count;
            const QVector3D a = skin.centre[k], way = skin.centre[n] - a;
            const float long2 = way.x() * way.x() + way.y() * way.y();
            const float f = long2 > 1e-9f ? std::clamp(((p.x() - a.x()) * way.x() + (p.y() - a.y()) * way.y()) / long2, 0.0f, 1.0f) : 0.0f;
            const QVector3D c = a + way * f, off(p.x() - c.x(), p.y() - c.y(), 0);
            const float r = skin.radius[k] + (skin.radius[n] - skin.radius[k]) * f, d = off.length();
            if (d - r >= best) continue;
            best = d - r;
            const QVector3D side = (skin.frames.side[k] * (1 - f) + skin.frames.side[n] * f).normalized();
            const QVector3D up = (skin.frames.up[k] * (1 - f) + skin.frames.up[n] * f).normalized();
            const float across = std::copysign(std::min(d, 0.98f * r), QVector3D::dotProduct(off, side)) / r;
            const float theta = std::acos(across), u = (skin.along[k] + (skin.along[k + 1] - skin.along[k]) * f) / skin.length;
            const float v = theta / float(2 * M_PI) * skin.roundRepeats;
            laid.out = side * across + up * std::sin(theta);
            laid.at = c + laid.out * (r + above);
            laid.u = skin.grain ? v : u;
            laid.v = skin.grain ? u : v;
            laid.past = d - r;
            laid.high = c.z() + r * std::sin(theta);
        }
    }
    return laid;
}

std::vector<QPointF> ringOf(const QJsonValue &value)
{
    std::vector<QPointF> ring;
    for (const QJsonValue &pointValue : value.toArray())
    {
        const QJsonArray p = pointValue.toArray();
        const QPointF at(p.at(0).toDouble(), p.at(1).toDouble());
        // (Its first point again closes it.)
        if (ring.empty() || std::hypot(at.x() - ring.back().x(), at.y() - ring.back().y()) > 1e-3) ring.push_back(at);
    }
    while (ring.size() > 1 && std::hypot(ring.front().x() - ring.back().x(), ring.front().y() - ring.back().y()) <= 1e-3) ring.pop_back();
    return ring;
}

QPointF middleOf(const std::vector<QPointF> &ring)
{
    QPointF sum;
    for (const QPointF &p : ring) sum += p;
    return ring.empty() ? sum : sum / double(ring.size());
}

// How far a ring reaches from a point of it seen under an angle.
double reachOf(const std::vector<QPointF> &ring, const QPointF &from, double angle)
{
    const QPointF way(std::cos(angle), std::sin(angle));
    double reach = 0;
    for (std::size_t k = 0; k < ring.size(); ++k)
    {
        const QPointF a = ring[k] - from, b = ring[(k + 1) % ring.size()] - from, side = b - a;
        const double turn = way.x() * side.y() - way.y() * side.x();
        if (std::abs(turn) < 1e-9) continue;
        const double t = (a.x() * side.y() - a.y() * side.x()) / turn, s = (a.x() * way.y() - a.y() * way.x()) / turn;
        if (t > 0 && s >= 0 && s <= 1) reach = std::max(reach, t);
    }
    return reach;
}

// A knot hole: a dark hollow with a lip of the tube's own bark round it. The
// lip rises out of the bark, `lip` its outer edge, and sinks into the hollow,
// which lies over the bark's ridges (`relief` high) and is lit as the inside
// of a bowl is.
void addHollow(Builder &builder, const std::vector<Skin> &skins, const std::vector<QPointF> &hole, const std::vector<QPointF> &lip,
               const QColor &colour, float relief, float halfWidth)
{
    constexpr int round = 40, steps = 8, deep = 6;
    const QPointF middle = middleOf(hole);
    const float floor = relief + 0.35f, rise = 0.2f * halfWidth;
    const auto place = [&](double share, int k, float above, bool outside) {
        const double angle = 2 * M_PI * k / round, inner = reachOf(hole, middle, angle);
        const double reach = outside ? inner + (std::max(inner, reachOf(lip, middle, angle)) - inner) * share : inner * share;
        return laidOn(skins, float(middle.x() + reach * std::cos(angle)), float(middle.y() + reach * std::sin(angle)), above);
    };
    std::vector<quint32> before;
    for (int j = 0; j <= steps && !lip.empty(); ++j)
    {
        const float in = float(j) / steps;
        const float above = -relief - 0.5f + (floor + relief + 0.5f) * in + rise * std::sin(float(M_PI) * std::pow(in, 0.8f));
        std::vector<quint32> row;
        for (int k = 0; k < round; ++k)
        {
            const Laid at = place(1 - in, k, above, true);
            row.push_back(builder.vertex(at.at, at.out, at.u, at.v, 1, true));
        }
        if (j > 0) builder.joinRows(before, row);
        before = row;
    }
    before.clear();
    const Laid centre = place(0, 0, floor, false);
    for (int j = 0; j < deep; ++j)
    {
        const float share = 1 - float(j) / deep;
        std::vector<quint32> row;
        for (int k = 0; k < round; ++k)
        {
            const Laid at = place(share, k, floor, false);
            // Its side leans in: steep at the lip, level in the middle.
            const QVector3D in = (centre.at - at.at).normalized();
            row.push_back(builder.marked(at.at, (at.out * (1 - 0.75f * share * share) + in * share * share).normalized(), colour, false));
        }
        if (j > 0) builder.joinRows(before, row);
        before = row;
    }
    builder.fan(before, builder.marked(centre.at, centre.out, colour, false));
}

// What stands out of a tube's side, a mushroom: a thick rounded shelf with this
// outline, as high on the tube as its foot lies in the bark.
void addShelf(Builder &builder, const std::vector<Skin> &skins, const std::vector<QPointF> &outline, const QColor &colour, float halfWidth)
{
    constexpr int round = 40, steps = 6;
    const QPointF middle = middleOf(outline);
    float past = 1e30f, high = 0;
    for (const QPointF &p : outline)
        if (const Laid at = laidOn(skins, float(p.x()), float(p.y()), 0); at.past < past)
        {
            past = at.past;
            high = at.high;
        }
    const QColor under = QColor::fromRgbF(0.35f + 0.65f * float(colour.redF()), 0.35f + 0.65f * float(colour.greenF()),
                                          0.35f + 0.65f * float(colour.blueF()));
    for (const bool top : {true, false})
    {
        const float thick = (top ? 0.2f : -0.1f) * halfWidth;
        const QVector3D way(0, 0, top ? 1 : -1);
        const auto place = [&](double share, int k) {
            const double angle = 2 * M_PI * k / round, reach = reachOf(outline, middle, angle) * share;
            return QVector3D(float(middle.x() + reach * std::cos(angle)), -float(middle.y() + reach * std::sin(angle)),
                             high + thick * float(std::sqrt(1 - share * share)));
        };
        std::vector<quint32> before;
        for (int j = 0; j < steps; ++j)
        {
            // (Close rows where it turns down to its edge.)
            const double share = std::cos(M_PI / 2 * j / steps);
            std::vector<quint32> row;
            for (int k = 0; k < round; ++k) row.push_back(builder.marked(place(share, k), way, top ? colour : under, true));
            if (j > 0) builder.joinRows(before, row);
            before = row;
        }
        builder.fan(before, builder.marked(place(0, 0), way, top ? colour : under, true));
    }
}

// The skin between a tube's rings of points (`round` + 1 each, the last its
// first again), `firsts` each ring's first point; a closed tube's last ring
// is its first again.
void joinRings(Builder &builder, const std::vector<quint32> &firsts, const std::vector<QVector3D> &centre, int round,
               bool closed)
{
    const int rings = int(firsts.size()), count = int(centre.size());
    for (int k = 0; k < rings; ++k) builder.twins(firsts[k], firsts[k] + quint32(round));
    if (closed)
        for (int j = 0; j <= round; ++j) builder.twins(firsts[0] + quint32(j), firsts[rings - 1] + quint32(j));
    for (int k = 0; k + 1 < rings; ++k)
        for (int j = 0; j < round; ++j)
        {
            const quint32 a = firsts[k] + quint32(j), b = a + 1;
            const quint32 c = firsts[k + 1] + quint32(j), d = c + 1;
            const QVector3D outward = builder.position(a) - centre[k % count];
            builder.triangle(a, c, b, outward);
            builder.triangle(b, c, d, outward);
        }
}

} // namespace

DecorationTubes decorationTubes(const QJsonArray &tubes, const QJsonArray &marks, float halfWidth,
                                const QString &materialDirectory)
{
    DecorationTubes result;
    if (tubes.isEmpty()) return result;
    // What they are made of: the body's (its branches are of the same wood).
    QJsonObject looks = tubes.first().toObject();
    for (const QJsonValue &value : tubes)
        if (value.toObject().value(QLatin1String("body")).toBool())
        {
            looks = value.toObject();
            break;
        }
    const QJsonObject albedo = looks.value(QLatin1String("albedo")).toObject();
    result.bark = materialAlbedo(materialDirectory, albedo, looks.value(QLatin1String("recolour")).toObject(),
                                 looks.value(QLatin1String("adjust")).toObject());
    result.relief = materialHeights(materialDirectory, albedo.value(QLatin1String("texture")).toString());
    if (looks.value(QLatin1String("cap")).isObject())
        result.cap = materialAlbedo(materialDirectory, looks.value(QLatin1String("cap")).toObject(), {}, {});
    const QJsonObject surface = albedo.value(QLatin1String("surface")).toObject();
    result.metalness = float(looks.value(QLatin1String("metal")).toDouble(surface.value(QLatin1String("metal")).toDouble(0)));
    result.roughness = float(looks.value(QLatin1String("rough")).toDouble(surface.value(QLatin1String("rough")).toDouble(0.7)));
    // An upright grain (bark, wood) runs along the tube; one repeat of the
    // picture is as long as on a flat panel; the bark stands out of the tube
    // as far as its relief stands out of a flat one.
    const bool grain = albedo.value(QLatin1String("grain")).toBool();
    const float repeat = std::max(8.0f, 128.0f * (halfWidth / 24.0f) * float(albedo.value(QLatin1String("scale")).toDouble(1)));
    const float relief = result.relief.isNull() ? 0.0f
        : float(albedo.value(QLatin1String("relief")).toDouble(0.4)) * halfWidth * 0.09f;
    result.reliefDepth = relief;

    // The bodies' centre lines, which the branches rise away from.
    std::vector<QVector3D> bodies;
    for (const QJsonValue &value : tubes)
    {
        const QJsonObject tube = value.toObject();
        if (!tube.value(QLatin1String("body")).toBool()) continue;
        for (const QJsonValue &point : tube.value(QLatin1String("points")).toArray())
        {
            const QJsonArray p = point.toArray();
            bodies.emplace_back(float(p.at(0).toDouble()), float(p.at(1).toDouble()), float(p.at(2).toDouble()));
        }
    }
    // A branch grows out of the trunk's middle and rises as it grows away:
    // a lift by its distance beyond the trunk's skin, so a twig forking off
    // it starts where it is.
    const auto riseAt = [&](float x, float y) {
        if (bodies.empty()) return 0.0f;
        float beyond = 1e30f;
        for (const QVector3D &b : bodies) beyond = std::min(beyond, float(std::hypot(x - b.x(), y - b.y())) - b.z());
        return 0.3f * std::max(0.0f, beyond);
    };

    Builder builder;
    std::vector<Skin> skins;
    for (const QJsonValue &value : tubes)
    {
        const QJsonObject tube = value.toObject();
        const bool body = tube.value(QLatin1String("body")).toBool();
        const bool closed = tube.value(QLatin1String("closed")).toBool();
        std::vector<QVector3D> centre;
        std::vector<float> radius, lift;
        DecorationTubes::Spine spine;
        // A body that ends before its line does has no width beyond: it closes at
        // the first point without any.
        const QJsonArray points = tube.value(QLatin1String("points")).toArray();
        const auto none = [&points](qsizetype k) { return points.at(k).toArray().at(2).toDouble() <= 0; };
        qsizetype first = 0, last = points.size() - 1;
        while (body && !closed && first < last && none(first) && none(first + 1)) ++first;
        while (body && !closed && last > first && none(last) && none(last - 1)) --last;
        for (qsizetype k = first; k <= last; ++k)
        {
            const QJsonArray p = points.at(k).toArray();
            const float x = float(p.at(0).toDouble()), y = float(p.at(1).toDouble());
            const float r = std::max(0.3f, float(p.at(2).toDouble()));
            const float z = body ? 0.0f : riseAt(x, y);
            const QVector3D at(x, -y, z);
            // A point no further on than the last is the last again.
            if (!centre.empty() && (at - centre.back()).lengthSquared() < 1e-6f) continue;
            centre.push_back(at);
            radius.push_back(r);
            lift.push_back(z);
            spine.points.emplace_back(x, y, r);
            spine.lift.push_back(z);
        }
        if (closed && centre.size() > 2 && (centre.front() - centre.back()).lengthSquared() < 1e-4f)
        {
            centre.pop_back();
            radius.pop_back();
            lift.pop_back();
        }
        const int count = int(centre.size());
        if (count < 2) continue;
        result.spines.push_back(std::move(spine));

        // How far along each point lies, and the repeat that fits a closed
        // tube a whole number of times.
        std::vector<float> along(std::size_t(count) + 1, 0.0f);
        for (int k = 1; k < count; ++k) along[k] = along[k - 1] + (centre[k] - centre[k - 1]).length();
        along[count] = along[count - 1] + (closed ? (centre[0] - centre[count - 1]).length() : 0.0f);
        const float total = closed ? along[count] : along[count - 1];
        const float length = closed ? total / std::max(1.0f, std::round(total / repeat)) : repeat;
        float meanRadius = 0;
        for (float r : radius) meanRadius += r;
        meanRadius /= float(count);
        const float roundRepeats = std::max(1.0f, std::round(float(2 * M_PI) * meanRadius / repeat));

        const auto [way, side, up] = framesAlong(centre, closed);

        // The skin: a ring of points at each point (a closed tube's first
        // ring again at its end, where the picture's last repeat ends).
        const int rings = closed ? count + 1 : count;
        std::vector<quint32> firsts(rings);
        for (int k = 0; k < rings; ++k)
        {
            const int c = k % count;
            firsts[k] = 0;
            for (int j = 0; j <= around; ++j)
            {
                const float theta = float(2 * M_PI) * float(j) / float(around);
                const QVector3D out = side[c] * std::cos(theta) + up[c] * std::sin(theta);
                const float u = along[k] / length, v = float(j) / float(around) * roundRepeats;
                const float tu = grain ? v : u, tv = grain ? u : v;
                // A thin twig is not broken up by bark deeper than itself.
                const float bump = relief > 0
                    ? (heightIn(result.relief, tu, tv) - 0.5f) * 2 * relief * std::min(1.0f, radius[c] / (3 * relief))
                    : 0.0f;
                const quint32 at = builder.vertex(centre[c] + out * (radius[c] + bump), out, tu, tv, 1, true);
                if (j == 0) firsts[k] = at;
            }
        }
        joinRings(builder, firsts, centre, around, closed);
        skins.push_back({centre, radius, along, {way, side, up}, closed, grain, length, roundRepeats});

        // A cut end: a disc, its face the design's cut end where it has one.
        if (!closed)
            for (const bool start : {true, false})
            {
                const int c = start ? 0 : count - 1;
                const QVector3D facing = start ? -way[c] : way[c];
                const float kind = start && body && !result.cap.isNull() ? 2.0f : 1.0f;
                const quint32 middle = builder.vertex(centre[c], facing, 0.5f, 0.5f, kind, false);
                std::vector<quint32> rim;
                for (int j = 0; j <= around; ++j)
                {
                    const float theta = float(2 * M_PI) * float(j) / float(around);
                    const QVector3D out = side[c] * std::cos(theta) + up[c] * std::sin(theta);
                    rim.push_back(builder.vertex(centre[c] + out * radius[c], facing, 0.5f + 0.5f * std::cos(theta),
                                                 0.5f + 0.5f * std::sin(theta), kind, false));
                }
                for (int j = 0; j < around; ++j) builder.triangle(middle, rim[j], rim[j + 1], facing);
            }
    }
    // The marks, each point laid on the bark under it, a little above it,
    // facing out of the tube there.
    for (const QJsonValue &value : marks)
    {
        const QJsonObject mark = value.toObject();
        const QColor colour(mark.value(QLatin1String("colour")).toString().left(7));
        const std::vector<QPointF> outline = ringOf(mark.value(QLatin1String("rings")).toArray().at(0));
        if (outline.size() > 2 && !skins.empty() && mark.value(QLatin1String("hollow")).toBool())
        {
            addHollow(builder, skins, outline, ringOf(mark.value(QLatin1String("lip"))), colour, relief, halfWidth);
            continue;
        }
        if (outline.size() > 2 && !skins.empty() && mark.value(QLatin1String("stands")).toBool())
        {
            addShelf(builder, skins, outline, colour, halfWidth);
            continue;
        }
        for (const QJsonValue &ringValue : mark.value(QLatin1String("rings")).toArray())
        {
            std::vector<quint32> ring;
            for (const QJsonValue &pointValue : ringValue.toArray())
            {
                const QJsonArray p = pointValue.toArray();
                const float x = float(p.at(0).toDouble()), y = float(p.at(1).toDouble());
                // The tube under it: the nearest point of any centre line,
                // how far across from it the point lies.
                float best = 1e30f, z = 0;
                QVector3D axis;
                for (const DecorationTubes::Spine &spine : result.spines)
                    for (std::size_t k = 0; k < spine.points.size(); ++k)
                    {
                        const QVector3D &c = spine.points[k];
                        const float d = float(std::hypot(x - c.x(), y - c.y()));
                        if (d - c.z() < best)
                        {
                            best = d - c.z();
                            const float r = c.z(), across = std::min(d, r * 0.98f);
                            z = spine.lift[k] + std::sqrt(std::max(0.0f, r * r - across * across)) + 0.35f;
                            axis = QVector3D(c.x(), -c.y(), spine.lift[k]);
                        }
                    }
                if (best > 1e29f) continue;
                const QVector3D at(x, -y, z);
                QVector3D out = at - axis;
                out = out.lengthSquared() > 1e-8f ? out.normalized() : QVector3D(0, 0, 1);
                ring.push_back(builder.vertex(at, out, float(colour.redF()), float(colour.greenF()), 3, false));
                builder.lastSpare() = float(colour.blueF());
            }
            for (std::size_t k = 1; k + 1 < ring.size(); ++k)
            {
                const QVector3D facing = builder.normal(ring[0]);
                builder.triangle(ring[0], ring[k], ring[k + 1], facing);
            }
        }
    }
    result.mesh = builder.finish();
    return result;
}

void addPlasma(DecorationTubes &tubes, const QJsonObject &plasma)
{
    // How much wider than the flat blade the column is, and the points round
    // it (its outline shows, where a trunk's bark hides it).
    constexpr float wider = 1.25f;
    constexpr int round = 32;
    const QJsonArray lines = plasma.value(QLatin1String("lines")).toArray();
    float radius = 0;
    for (const QJsonValue &line : lines)
        for (const QJsonValue &point : line.toObject().value(QLatin1String("points")).toArray())
            radius = std::max(radius, wider * float(point.toArray().at(2).toDouble()));
    if (radius < 0.5f) return;
    tubes.plasmaRadius = radius;
    tubes.plasmaColour = QColor(plasma.value(QLatin1String("colour")).toString());
    tubes.plasmaCore = QColor(plasma.value(QLatin1String("core")).toString());
    tubes.plasmaFinish = plasma.value(QLatin1String("finish")).toString();

    Builder builder;
    // How long the lines with ends before this one are together: the next is
    // measured on from there, so two blades never show the same threads.
    float before = 0;
    for (const QJsonValue &value : lines)
    {
        const QJsonObject line = value.toObject();
        const bool closed = line.value(QLatin1String("closed")).toBool();
        const QJsonArray points = line.value(QLatin1String("points")).toArray();
        std::vector<QVector3D> centre;
        std::vector<float> share; // of the column's radius
        for (qsizetype k = 0; k < points.size(); ++k)
        {
            const QJsonArray p = points.at(k).toArray();
            const QVector3D at(float(p.at(0).toDouble()), -float(p.at(1).toDouble()), 0);
            const float r = std::clamp(wider * float(p.at(2).toDouble()) / radius, 0.02f, 1.0f);
            // No finer than a fifth of its radius along it, except where it
            // narrows to its tip.
            const bool end = k == 0 || (!closed && k + 1 == points.size());
            if (!centre.empty() && !end && std::abs(r - share.back()) < 0.02f
                && (at - centre.back()).length() < radius * 0.2f)
                continue;
            if (!centre.empty() && (at - centre.back()).lengthSquared() < 1e-6f) continue;
            centre.push_back(at);
            share.push_back(r);
        }
        if (centre.size() < 3) continue;
        DecorationTubes::Spine spine;
        for (std::size_t k = 0; k < centre.size(); ++k)
        {
            spine.points.emplace_back(centre[k].x(), -centre[k].y(), radius * share[k]);
            spine.lift.push_back(0);
        }
        tubes.spines.push_back(std::move(spine));
        // An end cut off square (in a hilt's mouth) is closed by half a ball,
        // which reaches back into the hilt.
        if (!closed)
            for (const bool start : {true, false})
            {
                const float r = start ? share.front() : share.back();
                if (r < 0.3f) continue;
                const QVector3D end = start ? centre.front() : centre.back();
                const QVector3D way = (end - (start ? centre[1] : centre[centre.size() - 2])).normalized();
                for (int k = 1; k <= 6; ++k)
                {
                    const float turn = float(M_PI_2) * float(k) / 6;
                    const QVector3D at = end + way * (radius * r * std::sin(turn));
                    const float narrow = std::max(0.02f, r * std::cos(turn));
                    centre.insert(start ? centre.begin() : centre.end(), at);
                    share.insert(start ? share.begin() : share.end(), narrow);
                }
            }
        const int count = int(centre.size());
        std::vector<float> along(std::size_t(count) + 1, closed ? 0.0f : before);
        for (int k = 1; k < count; ++k) along[k] = along[k - 1] + (centre[k] - centre[k - 1]).length();
        if (!closed) before = along[count - 1];
        along[count] = along[count - 1] + (centre[0] - centre[count - 1]).length();
        // Measured in its radii; a closed one's threads meet themselves after
        // a whole number of steps of every noise they are bent by.
        float unit = radius;
        if (closed)
        {
            const float whole = 8 * std::max(1.0f, std::round(along[count] / radius / 8));
            unit = along[count] / whole;
            tubes.plasmaRound = whole;
        }
        const auto [way, side, up] = framesAlong(centre, closed);
        const int rings = closed ? count + 1 : count;
        std::vector<quint32> firsts(rings);
        for (int k = 0; k < rings; ++k)
        {
            const int c = k % count;
            for (int j = 0; j <= round; ++j)
            {
                const float theta = float(2 * M_PI) * float(j) / float(round);
                const QVector3D out = side[c] * std::cos(theta) + up[c] * std::sin(theta);
                const quint32 at = builder.vertex(centre[c] + out * (radius * share[c]), out, along[k] / unit, share[c],
                                                  way[c].x(), true);
                builder.lastSpare() = way[c].y();
                if (j == 0) firsts[k] = at;
            }
        }
        joinRings(builder, firsts, centre, round, closed);
    }
    tubes.plasma = builder.finish();
}

float tubeHeightAt(const DecorationTubes &tubes, QPointF point)
{
    float high = 0;
    for (const DecorationTubes::Spine &spine : tubes.spines)
        for (std::size_t k = 0; k < spine.points.size(); ++k)
        {
            const QVector3D &p = spine.points[k];
            const float d = float(std::hypot(point.x() - p.x(), point.y() - p.y()));
            if (d < p.z()) high = std::max(high, spine.lift[k] + std::sqrt(p.z() * p.z() - d * d));
        }
    return high;
}

} // namespace ArchDock
