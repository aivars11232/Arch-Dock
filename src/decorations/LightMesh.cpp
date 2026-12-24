#include "LightMesh.h"

#include <meshoptimizer.h>

#include <QVector3D>

#include <algorithm>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace ArchDock
{
namespace
{

constexpr std::size_t stride = 10;

QVector3D placeOf(const std::vector<float> &vertices, quint32 vertex)
{
    const float *p = &vertices[std::size_t(vertex) * stride];
    return QVector3D(p[0], p[1], p[2]);
}

// The points a line needs to stay within `most` of where it runs, marked in
// `kept`; its two ends are (Douglas and Peucker, "Algorithms for the Reduction
// of the Number of Points Required to Represent a Digitized Line", 1973).
void keepLine(const std::vector<float> &vertices, const std::vector<quint32> &line, float most, std::vector<unsigned char> &kept)
{
    if (line.empty()) return;
    kept[line.front()] = kept[line.back()] = meshopt_SimplifyVertex_Lock;
    std::vector<std::pair<std::size_t, std::size_t>> stretches{{0, line.size() - 1}};
    while (!stretches.empty())
    {
        const auto [from, to] = stretches.back();
        stretches.pop_back();
        const QVector3D a = placeOf(vertices, line[from]), way = placeOf(vertices, line[to]) - a;
        const float length = way.lengthSquared();
        std::size_t furthest = from;
        float off = most * most;
        for (std::size_t k = from + 1; k < to; ++k)
        {
            const QVector3D p = placeOf(vertices, line[k]) - a;
            const float share = length > 0 ? std::clamp(QVector3D::dotProduct(p, way) / length, 0.0f, 1.0f) : 0.0f;
            const float away = (p - way * share).lengthSquared();
            if (away <= off) continue;
            off = away;
            furthest = k;
        }
        if (furthest == from) continue;
        kept[line[furthest]] = meshopt_SimplifyVertex_Lock;
        stretches.push_back({from, furthest});
        stretches.push_back({furthest, to});
    }
}

// The vertices the outline needs to stay as it is: its edges followed from one
// to the next, round each closed line or from end to end.
std::vector<unsigned char> outlineKept(const std::vector<float> &vertices, const std::vector<quint32> &outline, float most)
{
    std::vector<unsigned char> kept(vertices.size() / stride, 0);
    std::unordered_map<quint32, std::vector<quint32>> beside;
    for (std::size_t k = 0; k + 1 < outline.size(); k += 2)
    {
        beside[outline[k]].push_back(outline[k + 1]);
        beside[outline[k + 1]].push_back(outline[k]);
    }
    std::unordered_set<quint32> walked;
    const auto follow = [&](quint32 from, quint32 next) {
        std::vector<quint32> line{from};
        for (;;)
        {
            line.push_back(next);
            const std::vector<quint32> &on = beside[next];
            if (on.size() != 2 || next == from || !walked.insert(next).second) break;
            const quint32 after = on[0] == line[line.size() - 2] ? on[1] : on[0];
            next = after;
        }
        // A closed line in two halves, from its start to the point furthest
        // from it and back.
        const auto far = std::max_element(line.begin(), line.end(), [&](quint32 a, quint32 b) {
            const QVector3D start = placeOf(vertices, from);
            return (placeOf(vertices, a) - start).lengthSquared() < (placeOf(vertices, b) - start).lengthSquared();
        });
        keepLine(vertices, std::vector<quint32>(line.begin(), far + 1), most, kept);
        keepLine(vertices, std::vector<quint32>(far, line.end()), most, kept);
    };
    for (const auto &[vertex, others] : beside)
        if (others.size() != 2)
            for (const quint32 other : others) follow(vertex, other);
    for (const auto &[vertex, others] : beside)
        if (others.size() == 2 && walked.insert(vertex).second) follow(vertex, others[0]);
    return kept;
}

} // namespace

void lighten(std::vector<float> &vertices, std::vector<quint32> &indices, const std::vector<float> &values,
             const std::vector<float> &weights, float most, const std::vector<quint32> &outline)
{
    constexpr std::size_t bytes = stride * sizeof(float);
    const std::size_t points = vertices.size() / stride, count = weights.size();
    if (points == 0 || indices.size() < 3 || values.size() != points * count || !(most > 0)) return;
    // The simplifier weighs the values against the whole mesh's size.
    float extent = 0;
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        float least = vertices[axis], greatest = least;
        for (std::size_t at = axis; at < vertices.size(); at += stride)
        {
            least = std::min(least, vertices[at]);
            greatest = std::max(greatest, vertices[at]);
        }
        extent = std::max(extent, greatest - least);
    }
    if (!(extent > 0)) return;
    std::vector<float> shares(weights);
    for (float &share : shares) share /= extent;
    const std::vector<unsigned char> locked = outlineKept(vertices, outline, most / 8);
    std::vector<quint32> kept(indices.size());
    kept.resize(meshopt_simplifyWithAttributes(kept.data(), indices.data(), indices.size(), vertices.data(), points, bytes,
                                               values.data(), count * sizeof(float), shares.data(), count, locked.data(), 0, most,
                                               meshopt_SimplifyErrorAbsolute, nullptr));
    if (kept.empty() || kept.size() >= indices.size()) return;
    constexpr quint32 unused = std::numeric_limits<quint32>::max();
    std::vector<quint32> place(points, unused);
    std::vector<float> used;
    used.reserve(kept.size() * stride / 4);
    for (quint32 &index : kept)
    {
        quint32 &at = place[index];
        if (at == unused)
        {
            at = quint32(used.size() / stride);
            const float *from = &vertices[std::size_t(index) * stride];
            used.insert(used.end(), from, from + stride);
        }
        index = at;
    }
    vertices = std::move(used);
    indices = std::move(kept);
}

} // namespace ArchDock
