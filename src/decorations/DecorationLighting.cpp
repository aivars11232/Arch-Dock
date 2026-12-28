// The decoration lighting: a decoration's scene lit per pixel, the way its
// reference design pictures were lit.
//
// Methods, by their textbook formulas: exact Euclidean distance transform by
// lower envelopes of parabolas (Felzenszwalb and Huttenlocher, "Distance
// Transforms of Sampled Functions", 2012); separable Gaussian blur, with
// three box passes for wide radii (Kovesi, "Fast Almost-Gaussian Filtering",
// 2010); sliding-window maximum with a monotonic queue; Blinn-Phong
// highlights normalised by (n + 8) / 8 pi with Schlick's Fresnel
// approximation (1994); thin-film colours drawn round the hue wheel.
#include "DecorationLighting.h"

#include <QColor>
#include <QFileInfo>
#include <QFloat16>
#include <QJsonArray>
#include <QLineF>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPen>
#include <QRadialGradient>
#include <QTransform>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <limits>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace ArchDock
{
namespace
{

using Rgb = std::array<float, 3>;

// A float picture of `channels` values per pixel.
struct Plane
{
    int width = 0;
    int height = 0;
    int channels = 1;
    std::vector<float> data;

    Plane() = default;
    Plane(int w, int h, int c = 1, float value = 0)
        : width(w), height(h), channels(c), data(std::size_t(w) * std::size_t(h) * std::size_t(c), value) {}
    float &at(int x, int y, int c = 0) { return data[(std::size_t(y) * width + x) * channels + c]; }
    float at(int x, int y, int c = 0) const { return data[(std::size_t(y) * width + x) * channels + c]; }
};

float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
float smoothstep01(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }

Rgb colourOf(const QString &text, float *alpha = nullptr)
{
    // #rrggbbaa (the scene's own way of writing a colour with its opacity)
    // or anything QColor reads.
    QString value = text.trimmed();
    float a = 1;
    if (value.size() == 9 && value.startsWith(QLatin1Char('#')))
    {
        bool ok = false;
        a = float(value.mid(7, 2).toInt(&ok, 16)) / 255.0f;
        value = value.left(7);
    }
    const QColor colour(value);
    if (alpha) *alpha = a;
    if (!colour.isValid()) return {0.5f, 0.5f, 0.5f};
    return {float(colour.redF()), float(colour.greenF()), float(colour.blueF())};
}

// HSV with every value in 0..1.
Rgb rgbToHsv(const Rgb &c)
{
    const float r = clamp01(c[0]), g = clamp01(c[1]), b = clamp01(c[2]);
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    float h = 0;
    if (d > 1e-6f)
    {
        if (mx == r) h = std::fmod((g - b) / d, 6.0f);
        else if (mx == g) h = (b - r) / d + 2;
        else h = (r - g) / d + 4;
        h /= 6;
        if (h < 0) h += 1;
    }
    return {h - std::floor(h), mx > 1e-6f ? d / mx : 0, mx};
}

Rgb hsvToRgb(const Rgb &hsv)
{
    const float h = (hsv[0] - std::floor(hsv[0])) * 6, s = hsv[1], v = hsv[2];
    const int i = int(std::floor(h)) % 6;
    const float f = h - std::floor(h);
    const float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    switch (i)
    {
    case 0: return {v, t, p};
    case 1: return {q, v, p};
    case 2: return {p, v, t};
    case 3: return {p, q, v};
    case 4: return {t, p, v};
    default: return {v, p, q};
    }
}

// A material's strength of colour, or its brightness, at one place, moved so
// that it is `asked` on average: how far it lies from its own average (`mean`),
// the material's grain, stays. What it has next to none of itself, as concrete
// has no colour, it gets evenly.
float movedTo(float own, float mean, float asked, float least)
{
    const float whole = std::max(0.05f, mean);
    return clamp01((own * std::max(least, asked) + (whole - mean) * asked) / whole);
}

// The app's rainbow: a bright spectral colour round the wheel.
Rgb spectrum(float hue) { return hsvToRgb({hue - std::floor(hue), 0.85f, 1.0f}); }

// The rows of a plane being filtered from the top down in place: the last
// `reach` rows as they were before, those below as they still are.
class RowsBefore
{
public:
    RowsBefore(std::vector<float> &plane, std::size_t row, int count, int reach)
        : m_plane(plane), m_row(row), m_count(count), m_kept(reach + 1), m_rows(row * std::size_t(reach + 1)) {}
    // To be called for each row in turn, before anything is written there.
    void keep(int y)
    {
        m_last = y;
        std::copy_n(&m_plane[std::size_t(y) * m_row], m_row, &m_rows[std::size_t(y % m_kept) * m_row]);
    }
    // The plane's ends are held.
    const float *at(int y) const
    {
        y = std::clamp(y, 0, m_count - 1);
        return y > m_last ? &m_plane[std::size_t(y) * m_row] : &m_rows[std::size_t(y % m_kept) * m_row];
    }

private:
    std::vector<float> &m_plane;
    std::size_t m_row;
    int m_count, m_kept, m_last = -1;
    std::vector<float> m_rows;
};

// Both filters below go along the rows and then down the columns, a whole
// row at a time and every channel at once, so that the processor takes many
// values in one step and memory in its own order.
void convolve(Plane &plane, const std::vector<float> &kernel)
{
    const int w = plane.width, h = plane.height, r = int(kernel.size() / 2);
    const std::size_t c = std::size_t(plane.channels), row = std::size_t(w) * c;
    std::vector<float> held((std::size_t(w) + 2 * std::size_t(r)) * c), sum(row);
    const auto add = [&sum, row](const float *in, float share) {
        float *to = sum.data();
        for (std::size_t i = 0; i < row; ++i) to[i] += in[i] * share;
    };
    for (int y = 0; y < h; ++y)
    {
        float *line = &plane.data[std::size_t(y) * row];
        std::copy_n(line, row, &held[std::size_t(r) * c]);
        for (std::size_t k = 0; k < std::size_t(r); ++k)
        {
            std::copy_n(line, c, &held[k * c]);
            std::copy_n(line + row - c, c, &held[(std::size_t(r) + std::size_t(w) + k) * c]);
        }
        std::fill(sum.begin(), sum.end(), 0.0f);
        for (std::size_t k = 0; k < kernel.size(); ++k) add(&held[k * c], kernel[k]);
        std::copy(sum.begin(), sum.end(), line);
    }
    RowsBefore before(plane.data, row, h, r);
    for (int y = 0; y < h; ++y)
    {
        before.keep(y);
        std::fill(sum.begin(), sum.end(), 0.0f);
        for (int k = -r; k <= r; ++k) add(before.at(y + k), kernel[std::size_t(k + r)]);
        std::copy(sum.begin(), sum.end(), &plane.data[std::size_t(y) * row]);
    }
}

// The mean over [i - radius, i + radius] both ways, a running sum.
void boxFilter(Plane &plane, int radius)
{
    const int w = plane.width, h = plane.height;
    const std::size_t c = std::size_t(plane.channels), row = std::size_t(w) * c;
    const float scale = 1.0f / float(2 * radius + 1);
    std::vector<float> line(row);
    std::vector<double> sum(row);
    const auto pixel = [c, w](int x) { return std::size_t(std::clamp(x, 0, w - 1)) * c; };
    for (int y = 0; y < h; ++y)
    {
        float *out = &plane.data[std::size_t(y) * row];
        std::copy_n(out, row, line.data());
        std::fill_n(sum.begin(), c, 0.0);
        for (int k = -radius; k <= radius; ++k)
            for (std::size_t ch = 0; ch < c; ++ch) sum[ch] += line[pixel(k) + ch];
        for (int x = 0; x < w; ++x, out += c)
        {
            const float *add = &line[pixel(x + radius + 1)], *drop = &line[pixel(x - radius)];
            for (std::size_t ch = 0; ch < c; ++ch)
            {
                out[ch] = float(sum[ch]) * scale;
                sum[ch] += add[ch] - drop[ch];
            }
        }
    }
    RowsBefore before(plane.data, row, h, radius);
    std::fill(sum.begin(), sum.end(), 0.0);
    for (int k = -radius; k <= radius; ++k)
    {
        const float *in = before.at(k);
        for (std::size_t i = 0; i < row; ++i) sum[i] += in[i];
    }
    for (int y = 0; y < h; ++y)
    {
        before.keep(y);
        const float *add = before.at(y + radius + 1), *drop = before.at(y - radius);
        float *out = &plane.data[std::size_t(y) * row];
        for (std::size_t i = 0; i < row; ++i)
        {
            out[i] = float(sum[i]) * scale;
            sum[i] += add[i] - drop[i];
        }
    }
}

// A Gaussian blur of every channel, sigma in pixels.
Plane gaussian(Plane result, float sigma)
{
    if (sigma < 0.25f || result.width == 0 || result.height == 0) return result;
    if (sigma <= 2.0f)
    {
        const int r = int(std::ceil(sigma * 3.0f));
        std::vector<float> kernel(std::size_t(2 * r + 1));
        float sum = 0;
        for (int k = -r; k <= r; ++k)
        {
            const float v = std::exp(-0.5f * float(k * k) / (sigma * sigma));
            kernel[std::size_t(k + r)] = v;
            sum += v;
        }
        for (float &v : kernel) v /= sum;
        convolve(result, kernel);
        return result;
    }
    // Three box passes whose widths average to the Gaussian's variance.
    const int n = 3;
    const float ideal = std::sqrt(12.0f * sigma * sigma / n + 1);
    int lower = int(std::floor(ideal));
    if (lower % 2 == 0) --lower;
    const int upper = lower + 2;
    const int m = int(std::lround((12.0f * sigma * sigma - n * lower * lower - 4.0f * n * lower - 3.0f * n)
                                  / (-4.0f * lower - 4.0f)));
    for (int pass = 0; pass < n; ++pass) boxFilter(result, ((pass < m ? lower : upper) - 1) / 2);
    return result;
}

// The exact distance from every pixel inside a mask to the nearest pixel
// outside it (0 outside): how far away the nearest one in each column is,
// then along each row the lowest of the parabolas those stand for
// (Felzenszwalb and Huttenlocher, "Distance Transforms of Sampled
// Functions", 2012). Nothing past a pixel outside is nearer than that pixel,
// so each run of pixels inside is worked out by itself.
std::vector<float> distanceInside(const std::vector<uint8_t> &inside, int w, int h)
{
    const std::size_t row = std::size_t(w), count = row * std::size_t(h);
    // Further than any pixel; its square is exact.
    constexpr float far = 1e6f;
    std::vector<float> away(count);
    for (int y = 0; y < h; ++y)
    {
        const uint8_t *in = &inside[std::size_t(y) * row];
        const float *above = y > 0 ? &away[(std::size_t(y) - 1) * row] : nullptr;
        float *to = &away[std::size_t(y) * row];
        for (std::size_t x = 0; x < row; ++x) to[x] = in[x] ? (above ? std::min(far, above[x] + 1) : far) : 0;
    }
    for (int y = h - 2; y >= 0; --y)
    {
        const float *below = &away[(std::size_t(y) + 1) * row];
        float *to = &away[std::size_t(y) * row];
        for (std::size_t x = 0; x < row; ++x) to[x] = std::min(to[x], below[x] + 1);
    }
    std::vector<double> height(row), from(row + 1);
    std::vector<int> foot(row);
    for (int y = 0; y < h; ++y)
    {
        float *line = &away[std::size_t(y) * row];
        for (int start = 0; start < w;)
        {
            if (line[start] == 0) { ++start; continue; }
            int end = start;
            while (end < w && line[end] != 0) ++end;
            // The parabolas from the pixel outside before the run to that
            // after it, none for a column with nothing outside.
            int k = -1;
            for (int q = std::max(0, start - 1); q < std::min(w, end + 1); ++q)
            {
                if (line[q] >= far) continue;
                height[std::size_t(q)] = double(line[q]) * line[q];
                double s = 0;
                while (k >= 0)
                {
                    const int v = foot[std::size_t(k)];
                    s = ((height[std::size_t(q)] + double(q) * q) - (height[std::size_t(v)] + double(v) * v)) / (2.0 * q - 2.0 * v);
                    if (s > from[std::size_t(k)]) break;
                    --k;
                }
                ++k;
                foot[std::size_t(k)] = q;
                from[std::size_t(k)] = k > 0 ? s : -1e20;
            }
            const int most = k;
            k = 0;
            for (int q = start; q < end; ++q)
            {
                if (most < 0) { line[q] = far; continue; }
                while (k < most && from[std::size_t(k) + 1] < q) ++k;
                const double d = double(q - foot[std::size_t(k)]);
                line[q] = float(std::sqrt(d * d + height[std::size_t(foot[std::size_t(k)])]));
            }
            start = end;
        }
    }
    return away;
}

// The largest value in a square window of `size` pixels round each pixel.
std::vector<float> maximumFilter(const std::vector<float> &source, int w, int h, int size)
{
    std::vector<float> rows(source.size()), result(source.size());
    const int before = size / 2, after = (size - 1) / 2;
    auto pass = [&](const float *in, float *out, int n, int stride) {
        std::deque<int> window;
        int next = 0;
        for (int i = 0; i < n; ++i)
        {
            const int end = std::min(n - 1, i + after);
            while (next <= end)
            {
                while (!window.empty() && in[std::size_t(window.back()) * stride] <= in[std::size_t(next) * stride])
                    window.pop_back();
                window.push_back(next++);
            }
            while (window.front() < i - before) window.pop_front();
            out[std::size_t(i) * stride] = in[std::size_t(window.front()) * stride];
        }
    };
    for (int y = 0; y < h; ++y) pass(&source[std::size_t(y) * w], &rows[std::size_t(y) * w], w, 1);
    for (int x = 0; x < w; ++x) pass(&rows[std::size_t(x)], &result[std::size_t(x)], h, w);
    return result;
}

// For every pixel, the nearest pixel of a mask (its index; -1 when the mask
// is empty): the distance transform's two passes, each remembering which
// pixel gave it its distance (a feature transform) - first the nearest down
// each column, then the lower envelope of those columns' parabolas along
// each row.
std::vector<int> nearestOf(const std::vector<uint8_t> &mask, int w, int h)
{
    std::vector<int> nearestRow(std::size_t(w) * h, -1);
    for (int x = 0; x < w; ++x)
    {
        int last = -1;
        for (int y = 0; y < h; ++y)
        {
            if (mask[std::size_t(y) * w + x]) last = y;
            nearestRow[std::size_t(y) * w + x] = last;
        }
        last = -1;
        for (int y = h - 1; y >= 0; --y)
        {
            if (mask[std::size_t(y) * w + x]) last = y;
            int &best = nearestRow[std::size_t(y) * w + x];
            if (last >= 0 && (best < 0 || last - y < y - best)) best = last;
        }
    }
    const double big = 1e20;
    std::vector<int> nearest(std::size_t(w) * h, -1);
    const std::size_t columns = std::size_t(w);
    std::vector<double> f(columns), z(columns + 1);
    std::vector<int> v(columns);
    for (int y = 0; y < h; ++y)
    {
        const int *row = &nearestRow[std::size_t(y) * w];
        // The columns holding a pixel of the mask, each a parabola.
        int k = -1;
        for (int q = 0; q < w; ++q)
        {
            if (row[q] < 0) continue;
            f[std::size_t(q)] = double(row[q] - y) * (row[q] - y);
            if (k < 0)
            {
                k = 0;
                v[0] = q;
                z[0] = -big;
                z[1] = big;
                continue;
            }
            const auto meet = [&](int a) {
                return ((f[std::size_t(q)] + double(q) * q) - (f[std::size_t(a)] + double(a) * a)) / (2.0 * q - 2.0 * a);
            };
            double s = meet(v[std::size_t(k)]);
            while (k > 0 && s <= z[std::size_t(k)])
            {
                --k;
                s = meet(v[std::size_t(k)]);
            }
            ++k;
            v[std::size_t(k)] = q;
            z[std::size_t(k)] = s;
            z[std::size_t(k) + 1] = big;
        }
        if (k < 0) continue;
        int j = 0;
        for (int q = 0; q < w; ++q)
        {
            while (z[std::size_t(j) + 1] < q) ++j;
            const int x = v[std::size_t(j)];
            nearest[std::size_t(y) * w + q] = row[x] * w + x;
        }
    }
    return nearest;
}

// How wide a shape's part is at each of its pixels, as the distance from
// its middle to its outline: each ridge of the distance to the outline
// carried down that distance's slope to the outline (the pixels taken from
// the farthest in, each keeping the widest its farther-in neighbours hold),
// close to the radius of the widest disc inside the shape over the pixel,
// the "local thickness" of Hildebrand and Ruegsegger ("A new method for the
// model-independent assessment of thickness in three-dimensional images",
// 1997).
std::vector<float> partHalfWidth(const std::vector<float> &distance, int w, int h)
{
    std::vector<float> widest(distance);
    float farthest = 0;
    for (float d : distance) farthest = std::max(farthest, d);
    if (farthest <= 0) return widest;
    // A counting sort by the distance in quarter pixels, farthest first.
    const int buckets = int(farthest * 4) + 1;
    const auto bucketOf = [&](float d) { return buckets - 1 - std::min(buckets - 1, int(d * 4)); };
    std::vector<int> start(std::size_t(buckets) + 1, 0);
    for (float d : distance)
        if (d > 0) ++start[std::size_t(bucketOf(d)) + 1];
    for (int b = 0; b < buckets; ++b) start[std::size_t(b) + 1] += start[std::size_t(b)];
    std::vector<int> order(static_cast<std::size_t>(start[std::size_t(buckets)]));
    for (std::size_t i = 0; i < distance.size(); ++i)
        if (distance[i] > 0) order[std::size_t(start[std::size_t(bucketOf(distance[i]))]++)] = int(i);
    for (int p : order)
    {
        const int x = p % w, y = p / w;
        float best = widest[std::size_t(p)];
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
            {
                const int xx = x + dx, yy = y + dy;
                if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                const std::size_t q = std::size_t(yy) * w + xx;
                if (distance[q] > distance[std::size_t(p)]) best = std::max(best, widest[q]);
            }
        widest[std::size_t(p)] = best;
    }
    return widest;
}

// How high a shape stands that is round everywhere as thick as it is there
// (a trunk dividing into limbs, those into twigs): the top of all the balls
// that just fit inside its outline, one about every pixel, as high as they are
// wide. It has no step where a thin part leaves a thick one. The squares of
// those heights are the highest of parabolas standing on the pixels, found as
// distanceInside finds the lowest of them, along the columns and then the rows.
// `soft`: how far about where two of them meet is rounded off, in pixels.
std::vector<float> roundHeights(const std::vector<float> &distance, int w, int h, int soft)
{
    std::vector<double> square(distance.size());
    for (std::size_t i = 0; i < distance.size(); ++i) square[i] = double(distance[i]) * distance[i];
    const std::size_t most = std::size_t(std::max(w, h));
    std::vector<double> line(most), from(most + 1);
    std::vector<int> foot(most);
    const auto highest = [&](std::size_t start, std::size_t step, int count) {
        int k = -1;
        for (int q = 0; q < count; ++q)
        {
            line[std::size_t(q)] = square[start + std::size_t(q) * step];
            if (line[std::size_t(q)] <= 0) continue;
            double s = -1e20;
            while (k >= 0)
            {
                const int v = foot[std::size_t(k)];
                s = ((double(q) * q - line[std::size_t(q)]) - (double(v) * v - line[std::size_t(v)])) / (2.0 * q - 2.0 * v);
                if (s > from[std::size_t(k)]) break;
                --k;
            }
            if (k < 0) s = -1e20;
            ++k;
            foot[std::size_t(k)] = q;
            from[std::size_t(k)] = s;
        }
        for (int q = 0, at = 0; q < count && k >= 0; ++q)
        {
            while (at < k && from[std::size_t(at) + 1] < q) ++at;
            const int v = foot[std::size_t(at)];
            square[start + std::size_t(q) * step] = std::max(0.0, line[std::size_t(v)] - double(q - v) * (q - v));
        }
    };
    for (int x = 0; x < w; ++x) highest(std::size_t(x), std::size_t(w), h);
    for (int y = 0; y < h; ++y) highest(std::size_t(y) * std::size_t(w), 1, w);
    std::vector<float> top(distance.size());
    for (std::size_t i = 0; i < top.size(); ++i) top[i] = distance[i] > 0 ? float(std::sqrt(square[i])) : 0.0f;
    if (soft < 1) return top;
    // The bark runs on from the one into the other: the crease between them is
    // evened out, less and less toward the outline.
    std::vector<float> even(top), weight(distance.size());
    for (std::size_t i = 0; i < weight.size(); ++i) weight[i] = distance[i] > 0 ? 1.0f : 0.0f;
    for (int pass = 0; pass < 2; ++pass)
        for (const bool along : {true, false})
        {
            const int lines = along ? h : w, count = along ? w : h;
            const std::size_t step = along ? 1 : std::size_t(w);
            std::vector<float> one(static_cast<std::size_t>(count));
            for (int l = 0; l < lines; ++l)
            {
                const std::size_t start = along ? std::size_t(l) * std::size_t(w) : std::size_t(l);
                double sum = 0, all = 0;
                const auto take = [&](int q, double sign) {
                    if (q < 0 || q >= count) return;
                    const std::size_t i = start + std::size_t(q) * step;
                    sum += sign * even[i] * weight[i];
                    all += sign * weight[i];
                };
                for (int q = 0; q < soft; ++q) take(q, 1);
                for (int q = 0; q < count; ++q)
                {
                    take(q + soft, 1);
                    take(q - soft - 1, -1);
                    one[std::size_t(q)] = all > 0.5 ? float(sum / all) : 0.0f;
                }
                for (int q = 0; q < count; ++q) even[start + std::size_t(q) * step] = one[std::size_t(q)];
            }
        }
    for (std::size_t i = 0; i < top.size(); ++i)
    {
        const float share = smoothstep01(distance[i] / (3.0f * float(soft)));
        top[i] += (even[i] - top[i]) * share;
    }
    return top;
}

// The materials' pictures, read once while looks are being built.
struct MaterialPictures
{
    QMutex mutex;
    QHash<QString, QImage> cache;
};
MaterialPictures &materialPictures()
{
    static MaterialPictures kept;
    return kept;
}

QImage materialPicture(const QString &directory, const QString &texture, bool heights)
{
    auto &[mutex, cache] = materialPictures();
    const QString key = directory + QLatin1Char('|') + texture + (heights ? QStringLiteral("|h") : QString());
    QMutexLocker lock(&mutex);
    const auto found = cache.constFind(key);
    if (found != cache.constEnd()) return found.value();
    QImage image;
    if (heights)
        image.load(directory + QStringLiteral("/deco-") + texture + QStringLiteral("-height.png"));
    else
    {
        const QString jpeg = directory + QStringLiteral("/deco-") + texture + QStringLiteral(".jpg");
        image.load(QFileInfo::exists(jpeg) ? jpeg : directory + QStringLiteral("/deco-") + texture + QStringLiteral(".png"));
    }
    if (!image.isNull()) image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    cache.insert(key, image);
    return image;
}

// A material's picture as it is drawn at `scale` times its size: drawn
// smaller, each pixel is the mean of those it stands for. A painter's brush
// reads at most four of them, so fine grain came out as speckles and bright
// lines as rows of dots.
QImage drawnAt(const QImage &picture, double scale)
{
    if (picture.isNull() || !(scale > 0) || scale >= 1) return picture;
    return picture.scaled(std::max(1, int(std::lround(picture.width() * scale))),
                          std::max(1, int(std::lround(picture.height() * scale))),
                          Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// The band's path in the pictures' pixels: its points, the length along it
// at each, and which way it mostly runs.
struct BandPath
{
    // Its straight pieces, for a picture laid along it: where each begins, how
    // long it is, and how its two ends run across the band.
    struct Piece { QPointF a, dir, fromEdge, toEdge; double s0, len; };
    std::vector<QPointF> points;
    std::vector<double> at;
    std::vector<Piece> pieces;
    bool closed = false;
    double length = 0;
    QRectF box;
    QPointF centre;
    bool horizontal = true;
    // Whether parts of it lie near each other that are far apart along it, and
    // how far two long sides lie apart that run back beside each other.
    bool near = false;
    double facing = std::numeric_limits<double>::max();

    // Its pieces, each as far as the middle of the turn to the next one.
    void cut(double hw)
    {
        const std::size_t count = points.size();
        if (count < 2) return;
        for (std::size_t i = 1; i < at.size(); ++i)
        {
            const double s0 = at[i - 1], len = at[i] - s0;
            if (len < 0.01) continue;
            const QPointF dir = (points[i % count] - points[i - 1]) / len, across(-dir.y(), dir.x());
            // A long side the picture turns back on is two pieces.
            const double turn = closed && len > hw ? length / 2 - s0 : 0;
            const bool two = turn > 1 && turn < len - 1;
            pieces.push_back({points[i - 1], dir, across, across, s0, two ? turn : len});
            if (two) pieces.push_back({points[i - 1] + dir * turn, dir, across, across, s0 + turn, len - turn});
        }
        // (Places no farther apart than the band is wide: a long side's ends
        // may lie far from what its middle lies near to.)
        std::vector<std::pair<QPointF, double>> places;
        for (std::size_t i = 0; i < pieces.size(); ++i)
        {
            const Piece &piece = pieces[i];
            const int steps = std::max(1, int(std::ceil(piece.len / std::max(1.0, hw))));
            for (int k = 0; k < steps; ++k) places.push_back({piece.a + piece.dir * (piece.len * k / steps), piece.s0 + piece.len * k / steps});
            if (i == 0 && !closed) continue;
            Piece &one = pieces[(i + pieces.size() - 1) % pieces.size()], &next = pieces[i];
            const double ahead = QPointF::dotProduct(one.dir, next.dir);
            if (ahead < -0.98) continue;
            one.toEdge = next.fromEdge = QPointF(-one.dir.y() - next.dir.y(), one.dir.x() + next.dir.x()) / (1 + ahead);
        }
        for (std::size_t i = 0; i < places.size() && !near; ++i)
            for (std::size_t j = i + 1; j < places.size() && !near; ++j)
            {
                const double along = places[j].second - places[i].second, apart = QLineF(places[i].first, places[j].first).length();
                near = apart < 7.5 * hw && (closed ? std::min(along, length - along) : along) > 1.5 * apart;
            }
        for (std::size_t i = 0; i < pieces.size(); ++i)
            for (std::size_t j = i + 1; j < pieces.size() && pieces[i].len > hw; ++j)
            {
                const Piece &one = pieces[i], &other = pieces[j];
                if (other.len <= hw || QPointF::dotProduct(one.dir, other.dir) > -0.98) continue;
                const QPointF to = other.a - one.a;
                const double from = QPointF::dotProduct(to, one.dir);
                if (from > 0 && from - other.len < one.len) facing = std::min(facing, std::abs(one.dir.x() * to.y() - one.dir.y() * to.x()));
            }
    }

    float along(float x, float y) const
    {
        // Where a pixel lies along the band, 0 to 1: round its centre for a
        // closed band, across its main direction for an open one.
        if (closed)
            return float((std::atan2(y - centre.y(), x - centre.x()) + M_PI) / (2 * M_PI));
        if (horizontal) return box.width() > 0 ? float((x - box.left()) / box.width()) : 0;
        return box.height() > 0 ? float((y - box.top()) / box.height()) : 0;
    }
    // The hue of a rainbow along it, a little more than once through; round a
    // closed band just once, or its end would not meet its start.
    float rainbow(float x, float y) const { return along(x, y) * (closed ? 1.0f : 1.1f); }
};

// One element of the scene, read from its JSON with every length in the
// pictures' pixels.
struct Element
{
    QString type, role, kind, profile, group, cap, finish, lightFinish;
    QPainterPath shape;          // a fill's rings, a stroke's line, a dot's circle
    QPainterPath beyond;         // where it goes on, hidden, as round as it is
    std::vector<QPointF> points; // a stroke's points
    bool closed = false, evenOdd = false, taper = false, clip = false, stack = false;
    bool ink = false, overlay = false, sheen = false, flame = false, hasLens = false;
    // Whether the lights under it give no halo either (a hilt a blade of
    // light runs through).
    bool covers = false;
    // It leaves nothing of what lies under it.
    bool opens = false;
    // Light that runs over what lies under it and leaves that as it is.
    bool streams = false;
    // Its outline is the icon's, as large as fits in its shape, and so are
    // its colours unless it is made of a material (`iconShapeOnly`).
    bool icon = false, iconShapeOnly = false;
    // Which icon it is, and whether that fills its shape, cut off by it (a
    // face in a round frame).
    int iconIndex = 0;
    bool iconFills = false;
    float width = 1, radius = 0, height = 0.3f, bevel = 0.15f, period = 2.6f, feather = 0;
    float metal = 0, rough = 0.5f, coat = 0, opacity = 1, emissive = 0, glowGain = 1, strength = 0.8f;
    // How much of its light it gives at this moment (lights chasing along).
    float lit = 1;
    // How brightly it is lit round about, as jewellery is photographed in a
    // light tent: above 1 its reflections show the bright surround in its
    // own colour (gold that shines as gold), 1 the studio as it is.
    float gleam = 1;
    // How much of its colour is its own light (a nebula's picture), which a
    // 3D scene's lights only shade a little.
    float own = 0;
    std::optional<float> lift;
    // It grew out of what lies under it (a tree's shoot out of its trunk) from
    // `rootAt`, risen to its own height `rootReach` from there (0: it did not).
    QPointF rootAt;
    float rootReach = 0;
    // A trunk with the limbs its end divides into, as one shape: each part of
    // it as round as it is thick there.
    bool limbs = false;
    // The middle line of a part turned on a lathe, end to end.
    QLineF axis;
    std::vector<qreal> dash;
    // How far from its start and its end a line draws out to a point.
    double fadeStart = 0, fadeEnd = 0;
    QPointF centre;
    // albedo
    QString texture;
    // `cut`: a picture fitted to the shape and cut out by its own outline
    // (a leaf).
    bool strip = false, fit = false, grain = false, cut = false;
    // A picture drawn like a frieze, its middle on the band's middle.
    bool frieze = false;
    // How far a picture laid along the band has drifted along it (pixels).
    float shift = 0;
    std::optional<Rgb> tint;
    float relief = 0.4f, textureScale = 1, alpha = 1;
    Rgb colour{0.5f, 0.5f, 0.5f};
    bool gradient = false;
    Rgb gradientInner{1, 1, 1}, gradientOuter{0, 0, 0};
    QPointF gradientCentre;
    float gradientRadius = 1;
    std::optional<Rgb> glow;
    // the lens
    Rgb lensColour{1, 0, 0};
    QPointF lensCentre;
    float lensRadius = 1;
    // the viewer's colours
    bool recolour = false, adjust = false;
    float recolourHue = 0, recolourSaturation = 0, recolourValue = 0;
    float adjustHue = 0, adjustSaturation = 1, adjustBrightness = 1;
    std::optional<float> flameHue;
};

float number(const QJsonObject &object, const char *key, float fallback)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isDouble() ? float(value.toDouble()) : fallback;
}

QPointF pointOf(const QJsonValue &value, const QTransform &toPicture)
{
    const QJsonArray pair = value.toArray();
    return toPicture.map(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
}

Element readElement(const QJsonObject &object, const QTransform &toPicture, double scale)
{
    Element e;
    e.type = object.value(QLatin1String("type")).toString();
    e.role = object.value(QLatin1String("role")).toString();
    e.kind = object.value(QLatin1String("kind")).toString();
    e.profile = object.value(QLatin1String("profile")).toString(QStringLiteral("flat"));
    e.group = object.value(QLatin1String("group")).toString();
    e.cap = object.value(QLatin1String("cap")).toString(QStringLiteral("round"));
    e.finish = object.value(QLatin1String("finish")).toString();
    e.lightFinish = object.value(QLatin1String("lightFinish")).toString();
    e.closed = object.value(QLatin1String("closed")).toBool();
    e.evenOdd = object.value(QLatin1String("evenodd")).toBool();
    e.taper = object.value(QLatin1String("taper")).toBool();
    e.clip = object.value(QLatin1String("clip")).toBool();
    e.stack = object.value(QLatin1String("stack")).toBool();
    e.ink = object.value(QLatin1String("ink")).toBool();
    e.overlay = object.value(QLatin1String("overlay")).toBool();
    e.sheen = object.value(QLatin1String("sheen")).toBool();
    e.covers = object.value(QLatin1String("covers")).toBool();
    e.opens = object.value(QLatin1String("opens")).toBool();
    e.streams = object.value(QLatin1String("streams")).toBool();
    e.icon = !object.value(QLatin1String("icon")).toString().isEmpty();
    e.iconShapeOnly = object.value(QLatin1String("icon")).toString() == QLatin1String("shape");
    e.iconIndex = object.value(QLatin1String("piece")).toInt();
    e.iconFills = object.value(QLatin1String("fills")).toBool();
    e.flame = object.value(QLatin1String("flame")).toBool();
    e.limbs = object.value(QLatin1String("limbs")).toBool();
    e.width = number(object, "width", 1) * float(scale);
    e.radius = number(object, "radius", 0) * float(scale);
    e.height = number(object, "height", 0.3f);
    e.bevel = number(object, "bevel", 0.15f);
    e.period = number(object, "period", 2.6f);
    e.feather = number(object, "feather", 0) * float(scale);
    e.metal = number(object, "metal", 0);
    e.rough = number(object, "rough", 0.5f);
    e.coat = number(object, "coat", 0);
    e.opacity = number(object, "opacity", 1);
    e.emissive = number(object, "emissive", 0);
    e.glowGain = number(object, "glowGain", 1);
    e.strength = number(object, "strength", 0.8f);
    e.lit = std::clamp(number(object, "lit", 1), 0.0f, 1.0f);
    e.gleam = std::clamp(number(object, "gleam", 1), 0.5f, 3.0f);
    e.own = std::clamp(number(object, "ownLight", 0), 0.0f, 1.0f);
    if (object.value(QLatin1String("lift")).isDouble()) e.lift = float(object.value(QLatin1String("lift")).toDouble());
    if (const QJsonObject root = object.value(QLatin1String("grown")).toObject(); !root.isEmpty())
    {
        e.rootAt = pointOf(root.value(QLatin1String("at")), toPicture);
        e.rootReach = std::max(0.0f, number(root, "reach", 0)) * float(scale);
    }
    if (const QJsonArray ends = object.value(QLatin1String("axis")).toArray(); ends.size() == 2)
        e.axis = QLineF(pointOf(ends.at(0), toPicture), pointOf(ends.at(1), toPicture));
    for (const QJsonValue &v : object.value(QLatin1String("dash")).toArray()) e.dash.push_back(v.toDouble() * scale);
    const QJsonArray fade = object.value(QLatin1String("fade")).toArray();
    e.fadeStart = std::max(0.0, fade.at(0).toDouble()) * scale;
    e.fadeEnd = std::max(0.0, fade.at(1).toDouble()) * scale;
    if (object.value(QLatin1String("glow")).isString()) e.glow = colourOf(object.value(QLatin1String("glow")).toString());

    const QJsonObject albedo = object.value(QLatin1String("albedo")).toObject();
    if (albedo.contains(QLatin1String("texture")))
    {
        e.texture = albedo.value(QLatin1String("texture")).toString();
        e.strip = albedo.value(QLatin1String("strip")).toBool();
        e.fit = albedo.value(QLatin1String("fit")).toBool();
        e.cut = e.fit && albedo.value(QLatin1String("cut")).toBool();
        e.grain = albedo.value(QLatin1String("grain")).toBool();
        e.frieze = albedo.value(QLatin1String("frieze")).toBool();
        if (albedo.value(QLatin1String("tint")).isString()) e.tint = colourOf(albedo.value(QLatin1String("tint")).toString());
        e.relief = number(albedo, "relief", 0.4f);
        e.textureScale = number(albedo, "scale", 1);
        e.shift = number(albedo, "shift", 0) * float(scale);
    }
    else if (albedo.contains(QLatin1String("gradient")))
    {
        const QJsonArray stops = albedo.value(QLatin1String("gradient")).toArray();
        e.gradient = true;
        e.gradientInner = colourOf(stops.at(0).toString());
        e.gradientOuter = colourOf(stops.at(1).toString());
        e.gradientCentre = pointOf(albedo.value(QLatin1String("centre")), toPicture);
        e.gradientRadius = number(albedo, "radius", 1) * float(scale);
    }
    else
    {
        e.colour = colourOf(albedo.value(QLatin1String("colour")).toString(QStringLiteral("#808080")));
        e.alpha = number(albedo, "alpha", 1);
    }
    const QJsonObject lens = object.value(QLatin1String("lens")).toObject();
    if (!lens.isEmpty())
    {
        e.hasLens = true;
        e.lensColour = colourOf(lens.value(QLatin1String("colour")).toString());
        e.lensCentre = pointOf(lens.value(QLatin1String("centre")), toPicture);
        e.lensRadius = number(lens, "radius", 1) * float(scale);
    }
    if (object.value(QLatin1String("flameHue")).isDouble()) e.flameHue = float(object.value(QLatin1String("flameHue")).toDouble());
    const QJsonObject recolour = object.value(QLatin1String("recolour")).toObject();
    if (!recolour.isEmpty())
    {
        e.recolour = true;
        e.recolourHue = number(recolour, "hue", 0);
        e.recolourSaturation = number(recolour, "saturation", 0);
        e.recolourValue = number(recolour, "value", 0.5f);
    }
    const QJsonObject adjust = object.value(QLatin1String("adjust")).toObject();
    if (!adjust.isEmpty())
    {
        e.adjust = true;
        e.adjustHue = number(adjust, "hue", 0);
        e.adjustSaturation = number(adjust, "saturation", 1);
        e.adjustBrightness = number(adjust, "brightness", 1);
    }

    e.shape.setFillRule(e.evenOdd ? Qt::OddEvenFill : Qt::WindingFill);
    const auto addRings = [&](QPainterPath &path, QLatin1String name) {
        for (const QJsonValue &ringValue : object.value(name).toArray())
        {
            const QJsonArray ring = ringValue.toArray();
            if (ring.size() < 3) continue;
            path.moveTo(pointOf(ring.at(0), toPicture));
            for (qsizetype i = 1; i < ring.size(); ++i) path.lineTo(pointOf(ring.at(i), toPicture));
            path.closeSubpath();
        }
    };
    if (e.type == QLatin1String("fill"))
    {
        addRings(e.shape, QLatin1String("rings"));
        addRings(e.beyond, QLatin1String("beyond"));
    }
    else if (e.type == QLatin1String("stroke"))
    {
        const QJsonArray points = object.value(QLatin1String("points")).toArray();
        for (const QJsonValue &p : points) e.points.push_back(pointOf(p, toPicture));
        if (!e.points.empty())
        {
            e.shape.moveTo(e.points.front());
            for (std::size_t i = 1; i < e.points.size(); ++i) e.shape.lineTo(e.points[i]);
            if (e.closed) e.shape.closeSubpath();
        }
    }
    else
    {
        e.centre = pointOf(object.value(QLatin1String("centre")), toPicture);
        e.shape.addEllipse(e.centre, e.radius, e.radius);
    }
    return e;
}

// The shape of a line that draws out to a point at its ends, thinner and
// thinner over the last of its way, or that thins all along (`taper`, to a
// third) between two round ends.
QPainterPath drawnOut(const Element &e)
{
    double total = 0;
    for (std::size_t k = 1; k < e.points.size(); ++k) total += QLineF(e.points[k - 1], e.points[k]).length();
    const double both = e.fadeStart + e.fadeEnd, share = both > total ? total / both : 1;
    const double start = e.fadeStart * share, end = e.fadeEnd * share;
    // Its middle line, a point at least every pixel where it thins, and how
    // far it goes to either side there.
    std::vector<QPointF> middle;
    std::vector<double> half;
    double at = 0;
    const auto add = [&](const QPointF &point, double along) {
        const double u = std::min(start > 0 ? along / start : 1.0, end > 0 ? (total - along) / end : 1.0);
        middle.push_back(point);
        half.push_back(e.taper ? e.width / 2 * (1 - 0.7 * along / total) : e.width / 2 * std::pow(std::clamp(u, 0.0, 1.0), 0.7));
    };
    for (std::size_t k = 1; k < e.points.size(); ++k)
    {
        const QLineF piece(e.points[k - 1], e.points[k]);
        const double length = piece.length();
        if (length < 1e-6) continue;
        const int steps = at < start || at + length > total - end ? std::max(1, int(std::ceil(length))) : 1;
        for (int i = 0; i < steps; ++i) add(piece.pointAt(double(i) / steps), at + length * i / steps);
        at += length;
    }
    if (middle.empty()) return {};
    add(e.points.back(), total);
    // Up the one side of it and back down the other.
    QPolygonF outline, other;
    for (std::size_t k = 0; k < middle.size(); ++k)
    {
        QPointF way = middle[std::min(k + 1, middle.size() - 1)] - middle[k > 0 ? k - 1 : 0];
        const double length = std::hypot(way.x(), way.y());
        way = length > 1e-6 ? way / length : QPointF(1, 0);
        const QPointF side = QPointF(-way.y(), way.x()) * half[k];
        outline.append(middle[k] + side);
        other.prepend(middle[k] - side);
        // Round the end it goes on to, from its one side to its other.
        if (!e.taper || (k > 0 && k + 1 < middle.size())) continue;
        const double turn = k > 0 ? 0 : M_PI, from = std::atan2(side.y(), side.x()) + turn;
        QPolygonF cap;
        for (int i = 1; i < 12; ++i)
            cap.append(middle[k] + QPointF(std::cos(from - M_PI * i / 12), std::sin(from - M_PI * i / 12)) * half[k]);
        if (k > 0) outline += cap;
        else outline = cap + outline;
    }
    QPainterPath shape;
    shape.setFillRule(Qt::WindingFill);
    shape.addPolygon(outline + other);
    shape.closeSubpath();
    return shape;
}

// The icon as large as fits in the middle of the element's shape, or as fills
// it (`iconFills`), upright, drawn into that box.
QImage drawIcon(int w, int h, const Element &e, QPointF origin, const QImage &icon)
{
    QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const QRectF place = e.shape.boundingRect().translated(-origin);
    const QSizeF size = QSizeF(icon.size()).scaled(place.size(), e.iconFills ? Qt::KeepAspectRatioByExpanding
                                                                              : Qt::KeepAspectRatio);
    if (icon.isNull() || size.isEmpty()) return image;
    // Made small first, each pixel the mean of those it stands for.
    const QImage small = icon.scaled(size.toSize().expandedTo(QSize(1, 1)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&image);
    // On whole pixels, or it would be blurred a second time.
    painter.drawImage(QPoint(qRound(place.center().x() - small.width() / 2.0), qRound(place.center().y() - small.height() / 2.0)), small);
    return image;
}

// A drawn picture's colours, as if nothing of it were see-through.
std::vector<Rgb> coloursOf(const QImage &image)
{
    std::vector<Rgb> colours(std::size_t(image.width()) * image.height());
    for (int y = 0; y < image.height(); ++y)
    {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
        {
            const float al = std::max(1e-4f, float(qAlpha(line[x])) / 255.0f);
            colours[std::size_t(y) * image.width() + x] = {float(qRed(line[x])) / 255.0f / al, float(qGreen(line[x])) / 255.0f / al,
                                                           float(qBlue(line[x])) / 255.0f / al};
        }
    }
    return colours;
}

// A ring as the curve its points were taken from: its sides in shorter ones,
// bent between corners, and as they are at a corner or beside a longer side. A
// side the curve would leave by more than a pixel is one drawn straight.
QPolygonF roundedRing(const QPolygonF &ring)
{
    QPolygonF points;
    for (const QPointF &point : ring)
        if (points.isEmpty() || QLineF(points.constLast(), point).length() > 1e-6) points.append(point);
    while (points.size() > 1 && QLineF(points.constFirst(), points.constLast()).length() <= 1e-6) points.removeLast();
    const qsizetype count = points.size();
    if (count < 3) return ring;
    const auto side = [&](qsizetype k) { return QLineF(points[k % count], points[(k + 1) % count]); };
    // Which way the curve runs through each point, nothing at a corner.
    std::vector<QPointF> ways(static_cast<std::size_t>(count));
    for (qsizetype k = 0; k < count; ++k)
    {
        const QLineF before = side(k + count - 1), after = side(k);
        const double one = before.length(), two = after.length();
        const QPointF from = QPointF(before.dx(), before.dy()) / one, to = QPointF(after.dx(), after.dy()) / two;
        if (QPointF::dotProduct(from, to) < 0.9) continue;
        const QPointF way = one > 2.5 * two ? from : two > 2.5 * one ? to : from * two + to * one;
        ways[std::size_t(k)] = way / std::hypot(way.x(), way.y());
    }
    QPolygonF round;
    for (qsizetype k = 0; k < count; ++k)
    {
        const QLineF own = side(k);
        const double length = own.length();
        const QPointF along(own.dx() / length, own.dy() / length);
        const QPointF start = ways[std::size_t(k)].isNull() ? along : ways[std::size_t(k)];
        const QPointF end = ways[std::size_t((k + 1) % count)].isNull() ? along : ways[std::size_t((k + 1) % count)];
        const double bend = std::max(std::abs(along.x() * start.y() - along.y() * start.x()), std::abs(along.x() * end.y() - along.y() * end.x()));
        const int pieces = length * bend > 4 ? 1 : std::clamp(int(std::ceil(bend / 0.015)), 1, 24);
        for (int i = 0; i < pieces; ++i)
        {
            const double u = double(i) / pieces, v = 1 - u;
            round.append(own.p1() * (v * v * (1 + 2 * u)) + start * (length * u * v * v) + own.p2() * (u * u * (3 - 2 * u)) - end * (length * u * u * v));
        }
    }
    round.append(round.constFirst());
    return round;
}

// How far in from its edge each pixel is (`d`, as distanceInside has it, to
// whole pixels), measured to the outline itself: a sloping edge's bevel is as
// smooth as a level one's, a dome has no rays, and they shine so. `reach`: how
// far in; `round`: the outline is the curve its points were taken from.
// Beside the outline a pixel's nearest side is looked for among those near it,
// and from there on in it is one of its neighbours', or one next to that.
void measureToEdge(std::vector<float> &d, const QPainterPath &shape, QPointF origin, int w, int h, float reach, bool round)
{
    struct Side { double x, y, dx, dy, length2; int before, after; };
    std::vector<Side> sides;
    for (const QPolygonF &made : shape.toSubpathPolygons())
    {
        const QPolygonF ring = round ? roundedRing(made) : made;
        const int first = int(sides.size());
        for (qsizetype k = 1; k < ring.size(); ++k)
        {
            const QPointF by = ring[k] - ring[k - 1];
            const double length2 = QPointF::dotProduct(by, by);
            const int own = int(sides.size());
            if (length2 > 0)
                sides.push_back({ring[k - 1].x() - origin.x() - 0.5, ring[k - 1].y() - origin.y() - 0.5, by.x(), by.y(), length2, own - 1, own + 1});
        }
        if (int(sides.size()) == first) continue;
        sides[std::size_t(first)].before = int(sides.size()) - 1;
        sides.back().after = first;
    }
    if (sides.empty()) return;
    const auto away2 = [&sides](int k, int x, int y) {
        const Side &side = sides[std::size_t(k)];
        const double px = x - side.x, py = y - side.y;
        const double u = side.length2 > 0 ? std::clamp((px * side.dx + py * side.dy) / side.length2, 0.0, 1.0) : 0.0;
        const double dx = px - side.dx * u, dy = py - side.dy * u;
        return float(dx * dx + dy * dy);
    };
    constexpr float none = 1e12f;
    std::vector<float> nearest(d.size(), none);
    std::vector<int> own(d.size(), -1);
    constexpr double beside = 2.5;
    for (int k = 0; k < int(sides.size()); ++k)
    {
        // (A long slanting side in short pieces, whose boxes are small.)
        const Side &side = sides[std::size_t(k)];
        const int pieces = std::abs(side.dx) > 1 && std::abs(side.dy) > 1 ? std::max(1, int(std::ceil(std::sqrt(side.length2) / 24))) : 1;
        for (int i = 0; i < pieces; ++i)
        {
            const double ax = side.x + side.dx * i / pieces, ay = side.y + side.dy * i / pieces, bx = side.dx / pieces, by = side.dy / pieces;
            const int x0 = std::max(0, int(std::floor(ax + std::min(0.0, bx) - beside))), x1 = std::min(w - 1, int(std::ceil(ax + std::max(0.0, bx) + beside)));
            const int y0 = std::max(0, int(std::floor(ay + std::min(0.0, by) - beside))), y1 = std::min(h - 1, int(std::ceil(ay + std::max(0.0, by) + beside)));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    const std::size_t at = std::size_t(y) * w + x;
                    if (d[at] <= 0) continue;
                    if (const float far = away2(k, x, y); far < nearest[at])
                    {
                        nearest[at] = far;
                        own[at] = k;
                    }
                }
        }
    }
    const float most = reach + 1.5f;
    const auto ask = [&](std::size_t at, int x, int y, int nx, int ny) {
        if (nx < 0 || ny < 0 || nx >= w || ny >= h) return;
        int k = own[std::size_t(ny) * w + nx];
        if (k < 0 || k == own[at]) return;
        float far = away2(k, x, y);
        for (const bool on : {false, true})
            for (;;)
            {
                const int next = on ? sides[std::size_t(k)].after : sides[std::size_t(k)].before;
                const float there = away2(next, x, y);
                if (!(there < far)) break;
                far = there;
                k = next;
            }
        if (far < nearest[at])
        {
            nearest[at] = far;
            own[at] = k;
        }
    };
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
            if (const std::size_t at = std::size_t(y) * w + x; d[at] > 0 && d[at] <= most)
                for (const auto &[nx, ny] : {std::pair(x - 1, y), std::pair(x - 1, y - 1), std::pair(x, y - 1), std::pair(x + 1, y - 1)}) ask(at, x, y, nx, ny);
        for (int x = w - 1; x >= 0; --x)
            if (const std::size_t at = std::size_t(y) * w + x; d[at] > 0 && d[at] <= most) ask(at, x, y, x + 1, y);
    }
    for (int y = h - 1; y >= 0; --y)
    {
        for (int x = w - 1; x >= 0; --x)
            if (const std::size_t at = std::size_t(y) * w + x; d[at] > 0 && d[at] <= most)
                for (const auto &[nx, ny] : {std::pair(x + 1, y), std::pair(x + 1, y + 1), std::pair(x, y + 1), std::pair(x - 1, y + 1)}) ask(at, x, y, nx, ny);
        for (int x = 0; x < w; ++x)
            if (const std::size_t at = std::size_t(y) * w + x; d[at] > 0 && d[at] <= most) ask(at, x, y, x - 1, y);
    }
    for (std::size_t i = 0; i < d.size(); ++i)
    {
        if (d[i] <= 0 || d[i] > most || nearest[i] >= none) continue;
        // (A line that lies within the shape, where two of its rings overlap,
        // is no edge of it.)
        const float far = std::sqrt(nearest[i]) + 1;
        if (std::abs(far - d[i]) < 1.5f) d[i] = far;
    }
}

// The outline a stroke covers, as a shape to fill.
QPainterPath strokeOutline(const Element &e)
{
    QPainterPath outline;
    if (e.points.size() > 1 && (e.taper || (!e.closed && (e.fadeStart > 0 || e.fadeEnd > 0)))) outline = drawnOut(e);
    else
    {
        QPainterPathStroker stroker;
        stroker.setWidth(std::max(0.4f, e.width));
        stroker.setCapStyle(e.cap == QLatin1String("butt") ? Qt::FlatCap : Qt::RoundCap);
        stroker.setJoinStyle(Qt::RoundJoin);
        if (!e.dash.empty())
        {
            QList<qreal> pattern;
            for (qreal v : e.dash) pattern.append(std::max<qreal>(0.1, v / std::max<qreal>(0.4, e.width)));
            stroker.setDashPattern(pattern);
        }
        outline = stroker.createStroke(e.shape);
    }
    // Where a line bends, the pieces of its outline lie over each other, and
    // every pixel at its edge that two of them cover in part would count
    // twice: a thin line got a bump at each bend. So only the outline round
    // all of it is kept.
    const QPainterPath once = outline.simplified();
    const QRectF whole = outline.boundingRect(), kept = once.boundingRect();
    const bool same = std::abs(whole.left() - kept.left()) < 1 && std::abs(whole.right() - kept.right()) < 1
        && std::abs(whole.top() - kept.top()) < 1 && std::abs(whole.bottom() - kept.bottom()) < 1;
    return same ? once : outline;
}

// The element painted with `brush` into a box `w` x `h` whose origin lies
// at `origin` in the pictures.
QImage drawInto(int w, int h, const Element &e, QPointF origin, const QBrush &brush)
{
    QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(-origin);
    painter.fillPath(e.type == QLatin1String("stroke") ? strokeOutline(e) : e.shape, brush);
    return image;
}

// A material laid along the band, the way a label wraps round a tin: each
// piece of the band's path paints its stretch of the element with the
// picture turned to the path's direction there and moved on by the length
// travelled. A long picture (a nebula) runs along the band at 2.7
// half-widths high; an upright one (bark, wood, straw) is turned so its
// grain runs along; one drawn like a frieze (rows of ornament) keeps its
// middle row on the band's. A closed band carries it round its first half and back,
// mirrored, round its second, so the ends meet. Where the path turns, each of
// the two pieces paints as far as the turn's middle. Screen tiling under them
// covers whatever they leave.
QImage drawAlongBand(int w, int h, const Element &e, QPointF origin, const QImage &picture,
                     const BandPath &band, float hw, const QBrush &underneath)
{
    QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.translate(-origin);
    const QPainterPath shape = e.type == QLatin1String("stroke") ? strokeOutline(e) : e.shape;
    painter.setPen(Qt::NoPen);
    painter.fillPath(shape, underneath);
    if (band.pieces.empty() || picture.isNull()) return image;
    const double total = band.length;
    const float k = e.strip ? 2.7f * hw / float(picture.height())
                            : 128.0f * (hw / 24.0f) * e.textureScale / float(picture.width());
    painter.setClipPath(shape);
    // Where the band is thicker than a long picture reaches, that turns back:
    // its other side would begin there along a line.
    QImage laid = picture;
    if (e.strip)
    {
        laid = QImage(picture.width(), 2 * picture.height(), picture.format());
        for (int y = 0; y < picture.height(); ++y)
        {
            std::copy_n(picture.constScanLine(y), picture.bytesPerLine(), laid.scanLine(y));
            std::copy_n(picture.constScanLine(y), picture.bytesPerLine(), laid.scanLine(laid.height() - 1 - y));
        }
    }
    // What lies nearest comes last: a piece of a small ring reaches over to the
    // ring's other side, one of a spiral to its next turn. Two sides that lie
    // nearer to each other than the band is wide meet halfway between them.
    std::vector<double> reaches{6.0 * hw};
    if (band.near || band.facing < 2.0 * hw) reaches.insert(reaches.end(), {2.0 * hw, 1.0 * hw});
    if (band.facing < 2.0 * hw) reaches.push_back(band.facing / 2);
    const std::vector<BandPath::Piece> &pieces = band.pieces;
    // From the last one back to the one that covers the whole shape: nothing
    // is seen of what comes before that. (They are convex.)
    const QRectF box = shape.boundingRect().adjusted(-1, -1, 1, 1);
    const QPointF corners[] = {box.topLeft(), box.topRight(), box.bottomRight(), box.bottomLeft()};
    std::vector<std::pair<const BandPath::Piece *, QPolygonF>> seen;
    bool covered = false;
    for (std::size_t n = reaches.size() * pieces.size(); n > 0 && !covered; --n)
    {
        const std::size_t i = (n - 1) % pieces.size();
        const double across = reaches[(n - 1) / pieces.size()];
        const BandPath::Piece &piece = pieces[i];
        const double before = (!band.closed && i == 0) ? 8.0 * hw : 1.0;
        const double after = (!band.closed && i + 1 == pieces.size()) ? 8.0 * hw : 1.0;
        const QPointF from = piece.a - piece.dir * before, to = piece.a + piece.dir * (piece.len + after);
        // Between the middles of two corners it narrows, to where they meet.
        QPolygonF quad;
        for (const double side : {across, -across})
        {
            const double narrower = QPointF::dotProduct(piece.fromEdge - piece.toEdge, piece.dir) * side;
            const double share = narrower > piece.len + before + after ? (piece.len + before + after) / narrower : 1;
            const QPointF first = from + piece.fromEdge * side * share, second = to + piece.toEdge * side * share;
            if (side > 0) quad << first << second;
            else quad << second << first;
        }
        bool misses = false;
        covered = true;
        for (int k = 0; k < 4 && !misses; ++k)
        {
            const QPointF a = quad[k], edge = quad[(k + 1) % 4] - a;
            // (Narrowed to a point, that end is no side: what is left of it by
            // rounding points anywhere.)
            if (std::abs(edge.x()) + std::abs(edge.y()) < 1e-6) continue;
            int out = 0;
            for (const QPointF &corner : corners) out += edge.x() * (corner.y() - a.y()) - edge.y() * (corner.x() - a.x()) > 0;
            misses = out == 4;
            covered = covered && out == 0;
        }
        covered = covered && !misses;
        if (!misses) seen.push_back({&piece, quad});
    }
    for (auto one = seen.rbegin(); one != seen.rend(); ++one)
    {
        const BandPath::Piece &piece = *one->first;
        const QPolygonF &quad = one->second;
        const QPointF a = piece.a, dir = piece.dir, nd(-dir.y(), dir.x());
        const double s0 = piece.s0, len = piece.len;
        const bool mirrored = band.closed && (s0 + len / 2) > total / 2;
        QTransform t;
        if (e.strip || e.frieze)
        {
            const double lift = e.strip ? 1.35 * hw : 0.5 * k * picture.height();
            const double gone = s0 + e.shift, back = total - s0 + e.shift;
            if (!mirrored)
                t = QTransform(k * dir.x(), k * dir.y(), k * nd.x(), k * nd.y(),
                               a.x() - gone * dir.x() - lift * nd.x(), a.y() - gone * dir.y() - lift * nd.y());
            else
                t = QTransform(-k * dir.x(), -k * dir.y(), k * nd.x(), k * nd.y(),
                               a.x() + back * dir.x() - lift * nd.x(), a.y() + back * dir.y() - lift * nd.y());
        }
        else if (!mirrored)
            t = QTransform(k * nd.x(), k * nd.y(), k * dir.x(), k * dir.y(), a.x() - s0 * dir.x(), a.y() - s0 * dir.y());
        else
            t = QTransform(k * nd.x(), k * nd.y(), -k * dir.x(), -k * dir.y(),
                           a.x() + (total - s0) * dir.x(), a.y() + (total - s0) * dir.y());
        QBrush brush(laid);
        brush.setTransform(t);
        // The shape's own edge was drawn smooth underneath; inside it each
        // piece of the band lays its stretch of the picture.
        painter.setBrush(brush);
        painter.drawPolygon(quad);
    }
    return image;
}

// A halo: the sum of Gaussian blurs of `source` at several radii. The
// narrow ones are blurred at full size; the wide ones together from one
// copy a quarter (or half) the size, scaled back up once (the usual way
// bloom is made), which looks the same at a fraction of the work.
Plane halo(const Plane &source, const std::vector<std::pair<float, float>> &radii)
{
    Plane result(source.width, source.height, source.channels, 0);
    const int w = source.width, h = source.height, c = source.channels;
    float narrowest = 1e9f;
    for (const auto &[sigma, weight] : radii)
    {
        if (sigma < 3.0f)
        {
            const Plane blurred = gaussian(source, sigma);
            for (std::size_t i = 0; i < result.data.size(); ++i) result.data[i] += blurred.data[i] * weight;
        }
        else narrowest = std::min(narrowest, sigma);
    }
    if (narrowest > 1e8f) return result;
    const int f = narrowest >= 6.0f ? 4 : 2;
    const int sw = (w + f - 1) / f, sh = (h + f - 1) / f;
    Plane small(sw, sh, c, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int k = 0; k < c; ++k) small.at(x / f, y / f, k) += source.at(x, y, k);
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x)
        {
            const int cw = std::min(f, w - x * f), ch = std::min(f, h - y * f);
            const float share = 1.0f / float(std::max(1, cw * ch));
            for (int k = 0; k < c; ++k) small.at(x, y, k) *= share;
        }
    Plane wide(sw, sh, c, 0);
    for (const auto &[sigma, weight] : radii)
    {
        if (sigma < 3.0f) continue;
        const Plane blurred = gaussian(small, sigma / float(f));
        for (std::size_t i = 0; i < wide.data.size(); ++i) wide.data[i] += blurred.data[i] * weight;
    }
    for (int y = 0; y < h; ++y)
    {
        const float fy = std::clamp((y + 0.5f) / f - 0.5f, 0.0f, float(sh - 1));
        const int y0 = int(fy), y1 = std::min(sh - 1, y0 + 1);
        const float ty = fy - y0;
        for (int x = 0; x < w; ++x)
        {
            const float fx = std::clamp((x + 0.5f) / f - 0.5f, 0.0f, float(sw - 1));
            const int x0 = int(fx), x1 = std::min(sw - 1, x0 + 1);
            const float tx = fx - x0;
            for (int k = 0; k < c; ++k)
            {
                const float top = wide.at(x0, y0, k) * (1 - tx) + wide.at(x1, y0, k) * tx;
                const float bottom = wide.at(x0, y1, k) * (1 - tx) + wide.at(x1, y1, k) * tx;
                result.at(x, y, k) += top * (1 - ty) + bottom * ty;
            }
        }
    }
    return result;
}

// A smooth drifting field for the thin-film sheens (chameleon, iridescent):
// three octaves of blurred noise, the same every time.
Plane filmNoise(int w, int h, float scale)
{
    Plane field(w, h, 1, 0);
    std::mt19937 random(29);
    std::normal_distribution<float> normal(0.0f, 1.0f);
    const std::array<std::pair<float, float>, 3> octaves{{{0.6f, scale}, {0.28f, scale / 2}, {0.12f, scale / 4}}};
    for (const auto &[weight, sigma] : octaves)
    {
        Plane noise(w, h, 1, 0);
        for (float &v : noise.data) v = normal(random);
        noise = gaussian(noise, std::max(1.0f, sigma));
        double mean = 0, square = 0;
        for (float v : noise.data) { mean += v; square += double(v) * v; }
        mean /= std::max<std::size_t>(1, noise.data.size());
        const double deviation = std::sqrt(std::max(1e-12, square / std::max<std::size_t>(1, noise.data.size()) - mean * mean));
        for (std::size_t i = 0; i < field.data.size(); ++i)
            field.data[i] += weight * float((noise.data[i] - mean) / deviation * 0.18 + 0.5);
    }
    return field;
}

// What a field has at a place `times` as fine as it is.
float filmAt(const Plane &film, int x, int y, int times)
{
    if (times <= 1) return film.at(x, y);
    const float px = std::clamp((x + 0.5f) / times - 0.5f, 0.0f, float(film.width - 1)), py = std::clamp((y + 0.5f) / times - 0.5f, 0.0f, float(film.height - 1));
    const int x0 = int(px), y0 = int(py), x1 = std::min(film.width - 1, x0 + 1), y1 = std::min(film.height - 1, y0 + 1);
    const float u = px - x0, v = py - y0;
    return (film.at(x0, y0) * (1 - u) + film.at(x1, y0) * u) * (1 - v) + (film.at(x0, y1) * (1 - u) + film.at(x1, y1) * u) * v;
}

// How bright a light is laid on the picture.
constexpr float Emitted = 1.4f;

// The light of one group of lights, gathered while the elements are laid:
// what a picture can show of it in its colour, the rest of it, and the glow
// its lights give round them. Each is as much of a light as it covers of the
// pixel.
struct LightGroup
{
    Plane held, spill, glow, halo;
    bool used = false;
    // The pixels this group's light reaches, before its halo spreads.
    int left = 1 << 30, top = 1 << 30, right = -1, bottom = -1;
    void touch(int x, int y)
    {
        left = std::min(left, x); top = std::min(top, y);
        right = std::max(right, x); bottom = std::max(bottom, y);
    }
};

// A part of a plane, and the same part written back.
Plane cropped(const Plane &source, QRect area)
{
    Plane result(area.width(), area.height(), source.channels, 0);
    for (int y = 0; y < area.height(); ++y)
        std::copy_n(&source.data[(std::size_t(area.y() + y) * source.width + area.x()) * source.channels],
                    std::size_t(area.width()) * source.channels,
                    &result.data[std::size_t(y) * area.width() * source.channels]);
    return result;
}

// How far inside the window a pixel lies.
float insideOf(const QRectF &window, int x, int y)
{
    const float px = float(x) + 0.5f, py = float(y) + 0.5f;
    return std::min(std::min(py - float(window.top()), float(window.bottom()) - py),
                    std::min(px - float(window.left()), float(window.right()) - px));
}

// A picture seen through a window (an edge panel's own): what lies outside
// it is cleared, and within `fade` pixels of its edge it fades out, so a
// halo or a shadow ends softly where the panel ends. `at` is where the
// picture lies in the whole, `window` the window in the same pixels.
void fadeToWindow(QImage &image, QPoint at, const QRectF &window, float fade)
{
    const float soft = std::max(1.0f, fade);
    for (int y = 0; y < image.height(); ++y)
    {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
        {
            const float inside = insideOf(window, at.x() + x, at.y() + y);
            if (inside >= soft) continue;
            const float u = clamp01(inside / soft);
            const float keep = u * u * (3 - 2 * u);
            const QRgb p = line[x];
            line[x] = qRgba(int(qRed(p) * keep + 0.5f), int(qGreen(p) * keep + 0.5f), int(qBlue(p) * keep + 0.5f),
                            int(qAlpha(p) * keep + 0.5f));
        }
    }
}

// A decoration's elements stacked into one field, before any light: what
// covers each pixel, its colour, its height and finish, and each group's
// light; in the pictures' pixels.
struct Field
{
    QRect bounds;
    double scale = 1;
    int W = 0, H = 0;
    float hw = 0;
    // From where it is lit: the left (1) or the right (-1), above (1) or
    // below (-1).
    float lightX = 1, lightY = 1;
    QTransform toPicture;
    BandPath band;
    Plane A, RGB, HEIGHT, METAL, ROUGH, COAT, GLEAM, INK, BODY, LIGHT, LINE, OWN;
    QHash<QString, LightGroup> groups;
};

// Draws the scene's elements, each into its own box (its coverage, its
// albedo - a colour, a gradient or a real material laid along the band -
// its relief and the height its shape gives it from its distance to its own
// edge), and stacks them into `field`. Says why when there is nothing to
// light: "empty-scene", or "cancelled" when `cancelled` says the pictures
// are no longer wanted.
QString buildField(Field &field, const QJsonObject &scene, const QString &materialDirectory, qreal requestedScale,
                   qsizetype maximumPixels, const std::function<bool()> &cancelled, const QList<QImage> &icons = {}, int times = 1)
{
    const QJsonObject boundsObject = scene.value(QLatin1String("bounds")).toObject();
    const QRect bounds(int(std::floor(boundsObject.value(QLatin1String("x")).toDouble())),
                       int(std::floor(boundsObject.value(QLatin1String("y")).toDouble())),
                       int(std::ceil(boundsObject.value(QLatin1String("width")).toDouble())),
                       int(std::ceil(boundsObject.value(QLatin1String("height")).toDouble())));
    field.bounds = bounds;
    if (bounds.width() <= 0 || bounds.height() <= 0) return QStringLiteral("empty-scene");
    double scale = std::max(0.25, double(requestedScale));
    const double pixels = double(bounds.width()) * bounds.height() * scale * scale;
    if (pixels > double(maximumPixels)) scale *= std::sqrt(double(maximumPixels) / pixels);
    field.scale = scale;
    // How much taller than designed it all stands, and how much deeper its
    // materials' relief and what is carved into it are.
    const float thick = float(scene.value(QLatin1String("thickness")).toDouble(1));
    const float deep = float(scene.value(QLatin1String("relief")).toDouble(1));
    const int W = std::max(1, int(std::ceil(bounds.width() * scale)));
    const int H = std::max(1, int(std::ceil(bounds.height() * scale)));
    const QTransform toPicture = QTransform::fromScale(scale, scale) * QTransform::fromTranslate(-bounds.x() * scale, -bounds.y() * scale);
    const float hw = float(scene.value(QLatin1String("hw")).toDouble(24) * scale);

    BandPath band;
    {
        const QJsonObject pathObject = scene.value(QLatin1String("path")).toObject();
        band.closed = pathObject.value(QLatin1String("closed")).toBool();
        for (const QJsonValue &p : pathObject.value(QLatin1String("points")).toArray()) band.points.push_back(pointOf(p, toPicture));
        band.at.push_back(0);
        const std::size_t count = band.points.size();
        const std::size_t last = band.closed ? count : (count ? count - 1 : 0);
        for (std::size_t i = 1; i <= last && count > 1; ++i)
        {
            const QPointF d = band.points[i % count] - band.points[i - 1];
            band.at.push_back(band.at.back() + std::hypot(d.x(), d.y()));
        }
        band.length = band.at.back();
        if (count)
        {
            QPolygonF polygon;
            for (const QPointF &p : band.points) polygon << p;
            band.box = polygon.boundingRect();
            QPointF sum;
            for (const QPointF &p : band.points) sum += p;
            band.centre = sum / double(count);
            band.horizontal = band.box.width() >= band.box.height();
        }
        band.cut(hw);
    }

    Plane A(W, H), RGB(W, H, 3), HEIGHT(W, H), METAL(W, H), ROUGH(W, H, 1, 0.5f), COAT(W, H), GLEAM(W, H, 1, 1.0f), OWN(W, H);
    Plane INK(W, H, 3), BODY(W, H), LIGHT(W, H), LINE(W, H);
    QHash<QString, LightGroup> groups;
    auto groupFor = [&](const QString &name) -> LightGroup & {
        LightGroup &g = groups[name];
        if (!g.used)
        {
            g.used = true;
            g.held = Plane(W, H, 3);
            g.spill = Plane(W, H, 3);
            g.glow = Plane(W, H, 3);
        }
        return g;
    };
    groupFor(QString());
    std::optional<Plane> film;
    const int pad = int(hw * 0.25f) + 2;
    // The materials' pictures as small as the elements draw them (drawnAt),
    // each made once.
    QHash<QString, QImage> wornPictures;

    for (const QJsonValue &value : scene.value(QLatin1String("elements")).toArray())
    {
        if (cancelled && cancelled()) return QStringLiteral("cancelled");
        Element e = readElement(value.toObject(), toPicture, scale);
        // A thicker plate's edge is as much wider as it is taller.
        if (e.profile == QLatin1String("bevel")) e.bevel *= thick;
        QRectF area = e.shape.boundingRect();
        if (e.type == QLatin1String("stroke")) area.adjust(-e.width, -e.width, e.width, e.width);
        area.adjust(-pad, -pad, pad, pad);
        const int x0 = std::max(0, int(std::floor(area.left()))), y0 = std::max(0, int(std::floor(area.top())));
        const int x1 = std::min(W, int(std::ceil(area.right()))), y1 = std::min(H, int(std::ceil(area.bottom())));
        if (x1 - x0 < 1 || y1 - y0 < 1) continue;
        const int w = x1 - x0, h = y1 - y0;
        const QPointF origin(x0, y0);
        const std::size_t n = std::size_t(w) * h;

        // Coverage.
        const QImage coverImage = drawInto(w, h, e, origin, QBrush(Qt::white));
        std::vector<float> cover(n);
        for (int y = 0; y < h; ++y)
        {
            const QRgb *line = reinterpret_cast<const QRgb *>(coverImage.constScanLine(y));
            for (int x = 0; x < w; ++x) cover[std::size_t(y) * w + x] = float(qAlpha(line[x])) / 255.0f;
        }
        // An icon's outline inside that, and its colours.
        const QImage iconImage = e.icon ? drawIcon(w, h, e, origin, icons.value(e.iconIndex)) : QImage();
        if (e.icon)
            for (int y = 0; y < h; ++y)
            {
                const QRgb *line = reinterpret_cast<const QRgb *>(iconImage.constScanLine(y));
                for (int x = 0; x < w; ++x) cover[std::size_t(y) * w + x] *= float(qAlpha(line[x])) / 255.0f;
            }
        // A fitted picture lies over the element's whole box, one cut out by
        // its own outline just over its shape: over a rectangle's own sides
        // (ContourFrames.partRings, its lower edge first), turned as that is.
        QPointF corner(x0, y0), across(w, 0), down(0, h);
        if (e.cut)
        {
            const QRectF box = e.shape.boundingRect();
            corner = box.topLeft();
            across = {box.width(), 0};
            down = {0, box.height()};
            if (e.shape.elementCount() == 5)
            {
                corner = e.shape.elementAt(3);
                across = QPointF(e.shape.elementAt(2)) - corner;
                down = QPointF(e.shape.elementAt(0)) - corner;
            }
        }
        const QSizeF fitted(std::hypot(across.x(), across.y()), std::hypot(down.x(), down.y()));
        const auto fittedBrush = [&e, &corner, &across, &down](const QImage &picture) {
            const double wide = std::max(1, picture.width()), high = std::max(1, picture.height());
            // A brush's picture runs on into the next one of it: one cut out
            // has a clear frame, or what touches its one side shows at the other.
            const int frame = e.cut && !picture.isNull() ? 1 : 0;
            QImage worn = picture;
            if (frame)
            {
                worn = QImage(picture.size() + QSize(2, 2), QImage::Format_ARGB32_Premultiplied);
                worn.fill(Qt::transparent);
                QPainter painter(&worn);
                painter.drawImage(QRect(QPoint(1, 1), picture.size()), picture);
            }
            QBrush brush(worn);
            const QPointF along = across / wide, up = down / high, from = corner - frame * (along + up);
            brush.setTransform(QTransform(along.x(), along.y(), up.x(), up.y(), from.x(), from.y()));
            return brush;
        };
        if (e.cut)
        {
            const QImage whole = materialPicture(materialDirectory, e.texture, false);
            const QImage outline = drawInto(w, h, e, origin, fittedBrush(drawnAt(whole,
                std::max(fitted.width() / std::max(1, whole.width()), fitted.height() / std::max(1, whole.height())))));
            for (int y = 0; y < h; ++y)
            {
                const QRgb *line = reinterpret_cast<const QRgb *>(outline.constScanLine(y));
                for (int x = 0; x < w; ++x) cover[std::size_t(y) * w + x] = float(qAlpha(line[x])) / 255.0f;
            }
        }
        std::vector<uint8_t> inside(n);
        for (std::size_t i = 0; i < n; ++i) inside[i] = cover[i] > 0.5f;
        if (e.opens)
        {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float left = 1 - cover[std::size_t(y) * w + x];
                    if (left >= 1) continue;
                    const std::size_t at = std::size_t(y0 + y) * W + x0 + x;
                    for (Plane *plane : {&A, &HEIGHT, &METAL, &COAT, &OWN, &BODY, &LIGHT, &LINE}) plane->data[at] *= left;
                    for (Plane *plane : {&RGB, &INK})
                        for (int k = 0; k < 3; ++k) plane->data[at * 3 + k] *= left;
                    for (LightGroup &each : groups)
                        for (Plane *under : {&each.held, &each.spill, &each.glow, &each.halo})
                            if (!under->data.empty())
                                for (int k = 0; k < 3; ++k) under->data[at * 3 + k] *= left;
                }
            continue;
        }
        if (e.feather > 0)
        {
            // A soft outline: the coverage fades over `feather` inside the
            // edge, and the element's inside is what stays more than half.
            const std::vector<float> d = distanceInside(inside, w, h);
            for (std::size_t i = 0; i < n; ++i)
            {
                cover[i] *= smoothstep01(d[i] / e.feather);
                inside[i] = cover[i] > 0.5f;
            }
        }
        std::vector<float> a(n);
        for (std::size_t i = 0; i < n; ++i) a[i] = cover[i] * e.opacity * e.alpha;
        if (e.clip)
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) a[std::size_t(y) * w + x] *= BODY.at(x0 + x, y0 + y);
        if (e.role == QLatin1String("body"))
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    BODY.at(x0 + x, y0 + y) = std::max(BODY.at(x0 + x, y0 + y), cover[std::size_t(y) * w + x]);
        if (*std::max_element(a.begin(), a.end()) <= 0.002f) continue;

        // Albedo, and the relief a material brings.
        std::vector<Rgb> colour(n, e.colour);
        std::vector<float> relief;
        float reliefScale = 0;
        if (e.icon && !e.iconShapeOnly) colour = coloursOf(iconImage);
        else if (!e.texture.isEmpty())
        {
            const bool alongBand = e.strip || ((e.grain || e.frieze) && e.role != QLatin1String("part"));
            // Each as large as it is drawn (drawAlongBand's and tiled's scale).
            const auto wornPicture = [&](bool relief) {
                const QImage whole = materialPicture(materialDirectory, e.texture, relief);
                if (whole.isNull()) return whole;
                const double worn = alongBand && e.strip ? 2.7 * hw / whole.height()
                    : e.fit && !alongBand ? std::max(fitted.width() / whole.width(), fitted.height() / whole.height())
                    : 128.0 * (hw / 24.0) * e.textureScale / whole.width();
                QImage &kept = wornPictures[QStringLiteral("%1|%2|%3").arg(e.texture).arg(relief).arg(worn)];
                if (kept.isNull()) kept = drawnAt(whole, worn);
                return kept;
            };
            const QImage picture = wornPicture(false);
            const QImage heights = wornPicture(true);
            auto tiled = [&](const QImage &source) {
                if (e.fit) return fittedBrush(source);
                QBrush brush(source);
                QTransform t;
                const double size = 128.0 * (hw / 24.0) * e.textureScale;
                if (e.grain && band.horizontal) t.rotate(90);
                t.scale(size / std::max(1, source.width()), size / std::max(1, source.width()));
                brush.setTransform(t);
                return brush;
            };
            const QImage colourImage = alongBand ? drawAlongBand(w, h, e, origin, picture, band, hw, tiled(picture))
                                                 : drawInto(w, h, e, origin, tiled(picture));
            colour = coloursOf(colourImage);
            if (e.tint) for (Rgb &c : colour) for (int k = 0; k < 3; ++k) c[k] *= (*e.tint)[k];
            if (!heights.isNull())
            {
                const QImage reliefImage = alongBand ? drawAlongBand(w, h, e, origin, heights, band, hw, tiled(heights))
                                                     : drawInto(w, h, e, origin, tiled(heights));
                relief.resize(n);
                for (int y = 0; y < h; ++y)
                {
                    const QRgb *line = reinterpret_cast<const QRgb *>(reliefImage.constScanLine(y));
                    for (int x = 0; x < w; ++x)
                    {
                        const float al = std::max(1e-4f, float(qAlpha(line[x])) / 255.0f);
                        relief[std::size_t(y) * w + x] = float(qRed(line[x])) / 255.0f / al;
                    }
                }
                reliefScale = e.relief * hw * 0.09f * deep;
            }
        }
        else if (e.gradient)
        {
            QRadialGradient gradient(e.gradientCentre, e.gradientRadius);
            gradient.setColorAt(0, QColor::fromRgbF(e.gradientInner[0], e.gradientInner[1], e.gradientInner[2]));
            gradient.setColorAt(1, QColor::fromRgbF(e.gradientOuter[0], e.gradientOuter[1], e.gradientOuter[2]));
            colour = coloursOf(drawInto(w, h, e, origin, QBrush(gradient)));
        }

        // The viewer's colours: a material moved to the chosen colour (its
        // hue, and its strength and brightness on average, each pixel keeping
        // how far it lies from the average, the material's own grain); a
        // picture's hue, strength and brightness.
        if (e.recolour)
        {
            double meanS = 0, meanV = 0;
            int inner = 0;
            std::vector<Rgb> hsv(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                hsv[i] = rgbToHsv(colour[i]);
                if (inside[i]) { meanS += hsv[i][1]; meanV += hsv[i][2]; ++inner; }
            }
            if (inner > 0)
            {
                const float ms = float(meanS / inner), mv = float(meanV / inner);
                for (std::size_t i = 0; i < n; ++i)
                    colour[i] = hsvToRgb({e.recolourHue / 360.0f, movedTo(hsv[i][1], ms, e.recolourSaturation, 0.02f),
                                          movedTo(hsv[i][2], mv, e.recolourValue, 0.04f)});
            }
        }
        if (e.adjust)
            for (std::size_t i = 0; i < n; ++i)
            {
                Rgb hsv = rgbToHsv(colour[i]);
                colour[i] = hsvToRgb({hsv[0] + e.adjustHue / 360.0f, clamp01(hsv[1] * e.adjustSaturation),
                                      clamp01(hsv[2] * e.adjustBrightness)});
            }
        // The finishes: the app's chameleon (a faint thin-film sheen
        // drifting through purple, blue, gold and green), iridescent (the
        // stronger film), rainbow along the band, and metallic rainbow
        // (rainbow-coloured polished metal).
        if (!e.finish.isEmpty())
        {
            if ((e.finish == QLatin1String("chameleon") || e.finish == QLatin1String("iridescent")) && !film)
                film = filmNoise(std::max(1, int(std::ceil(bounds.width() * scale / times))),
                                 std::max(1, int(std::ceil(bounds.height() * scale / times))), hw * 3 / times);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const std::size_t i = std::size_t(y) * w + x;
                    const float X = float(x0 + x), Y = float(y0 + y);
                    const float light = clamp01(colour[i][0] * 0.3f + colour[i][1] * 0.59f + colour[i][2] * 0.11f);
                    if (e.finish == QLatin1String("chameleon") || e.finish == QLatin1String("iridescent"))
                    {
                        const float hue = 0.7f + 0.75f * filmAt(*film, x0 + x, y0 + y, times)
                                          + 0.05f * std::sin(float(2 * M_PI) * (X / W + Y / H));
                        const Rgb f = spectrum(hue);
                        const float share = e.finish == QLatin1String("chameleon") ? 0.08f + 0.12f * light : 0.3f + 0.25f * light;
                        for (int k = 0; k < 3; ++k) colour[i][k] = colour[i][k] * (1 - share) + f[k] * light * share * 1.6f;
                    }
                    else
                    {
                        const float along = band.along(X, Y);
                        const Rgb rainbow = spectrum(band.rainbow(X, Y) + 0.06f * std::sin(float(2 * M_PI) * along));
                        const float level = clamp01(light * 1.25f);
                        if (e.finish == QLatin1String("metallic-rainbow"))
                            for (int k = 0; k < 3; ++k) colour[i][k] = rainbow[k] * (0.55f + 0.45f * level);
                        else
                        {
                            const float pale = clamp01((light - 0.8f) / 0.2f) * 0.5f;
                            for (int k = 0; k < 3; ++k) colour[i][k] = (rainbow[k] + (1 - rainbow[k]) * pale) * level;
                        }
                    }
                }
            if (e.finish == QLatin1String("metallic-rainbow"))
            {
                e.metal = 1;
                e.rough = std::min(0.2f, e.rough);
            }
        }
        std::vector<Rgb> rainbowLight;
        if (e.lightFinish == QLatin1String("rainbow"))
        {
            rainbowLight.resize(n);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const std::size_t i = std::size_t(y) * w + x;
                    rainbowLight[i] = spectrum(band.rainbow(float(x0 + x), float(y0 + y)));
                    const float lum = clamp01(colour[i][0] * 0.3f + colour[i][1] * 0.59f + colour[i][2] * 0.11f);
                    const float pale = clamp01((lum - 0.85f) / 0.15f) * 0.7f;
                    for (int k = 0; k < 3; ++k) colour[i][k] = rainbowLight[i][k] * (1 - pale) + pale;
                }
        }
        // The lens: deep glass round a hot core; one resting dim (its `lit`
        // below 1) is darker glass with a fainter core, lighting up when the
        // pointer is over it.
        if (e.hasLens)
        {
            const Rgb base = e.lightFinish == QLatin1String("rainbow")
                                 ? spectrum(band.rainbow(float(e.lensCentre.x()), float(e.lensCentre.y())))
                                 : e.lensColour;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float r = float(std::hypot(x0 + x - e.lensCentre.x() + e.lensRadius * 0.12,
                                                     y0 + y - e.lensCentre.y() + e.lensRadius * 0.14))
                                    / std::max(1.0f, e.lensRadius);
                    const float core = std::pow(clamp01(1 - r / 0.5f), 1.5f) * e.lit;
                    const float body = (0.18f + 0.75f * clamp01(1.1f - r)) * (0.5f + 0.5f * e.lit);
                    for (int k = 0; k < 3; ++k) colour[std::size_t(y) * w + x][k] = base[k] * body + core * (1 - base[k]) * 0.55f;
                }
            e.rough = 0.05f;
            e.metal = 0;
            e.coat = 1;
            e.emissive = 0.75f;
        }
        // A candle's flame: white at its foot, gold, orange, fading at its tip.
        if (e.flame)
        {
            int top = -1, bottom = -1;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if (cover[std::size_t(y) * w + x] > 0.05f) { if (top < 0) top = y; bottom = y; break; }
            if (top >= 0)
                for (int y = 0; y < h; ++y)
                {
                    const float u = clamp01(float(y - top) / float(std::max(1, bottom - top)));
                    Rgb hot{1.0f, 0.55f + 0.45f * u, 0.15f + 0.85f * u * u * u};
                    if (e.flameHue)
                    {
                        Rgb hsv = rgbToHsv(hot);
                        hsv[0] = *e.flameHue / 360.0f;
                        hot = hsvToRgb(hsv);
                    }
                    for (int x = 0; x < w; ++x)
                    {
                        const std::size_t i = std::size_t(y) * w + x;
                        colour[i] = hot;
                        a[i] *= clamp01(0.35f + 0.65f * u * 1.3f);
                    }
                }
        }

        // The height its shape gives it.
        std::vector<float> profile(n, 0.0f);
        if (e.profile != QLatin1String("flat"))
        {
            // What it goes on in past an end is part of it here.
            std::vector<float> part = cover;
            std::vector<uint8_t> whole = inside;
            if (!e.beyond.isEmpty())
            {
                Element rest;
                rest.shape = e.beyond;
                const QImage hidden = drawInto(w, h, rest, origin, QBrush(Qt::white));
                for (std::size_t i = 0; i < n; ++i)
                {
                    const QRgb *line = reinterpret_cast<const QRgb *>(hidden.constScanLine(int(i / std::size_t(w))));
                    part[i] = std::max(part[i], float(qAlpha(line[i % std::size_t(w)])) / 255.0f);
                    whole[i] = part[i] > 0.5f;
                }
            }
            std::vector<float> d = distanceInside(whole, w, h);
            float dmax = 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                d[i] = std::max(0.0f, d[i] + part[i] - 0.5f);
                if (!inside[i]) d[i] = 0;
                dmax = std::max(dmax, d[i]);
            }
            const bool round = e.profile == QLatin1String("cylinder") || e.profile == QLatin1String("dome") || e.profile == QLatin1String("tube");
            if (e.type == QLatin1String("fill") && !e.cut && !e.icon && e.feather <= 0 && !e.limbs
                && (round ? e.beyond.isEmpty() : e.profile == QLatin1String("bevel")))
                measureToEdge(d, e.shape, origin, w, h, round ? dmax : std::max(0.8f, e.bevel * hw), round);
            else if (e.profile == QLatin1String("tube") && e.type == QLatin1String("stroke"))
                measureToEdge(d, strokeOutline(e), origin, w, h, dmax, false);
            if (round)
                dmax = *std::max_element(d.cbegin(), d.cend());
            const float H0 = e.height * hw;
            if (e.limbs) profile = roundHeights(d, w, h, int(std::lround(0.07f * hw)));
            else if (round)
            {
                const int reach = std::max(3, int(std::min(4.0f * hw, 2.0f * dmax + 3.0f)));
                // (A shoot is thin close to its thick root.)
                const std::vector<float> R = e.rootReach > 0 ? partHalfWidth(d, w, h) : maximumFilter(d, w, h, reach);
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (!inside[i]) continue;
                    const float r = std::max(R[i], 0.5f), u = clamp01(d[i] / r), top = std::min(H0, r * 1.15f);
                    profile[i] = top * std::sqrt(clamp01(1 - (1 - u) * (1 - u)));
                }
            }
            else if (e.profile == QLatin1String("lathe") && e.axis.length() > 0)
            {
                // Round about its middle line, its two ends' edges rounded.
                const QPointF from = e.axis.p1(), way = (e.axis.p2() - from) / e.axis.length();
                const float length = float(e.axis.length()), edge = std::max(0.8f, e.bevel * hw);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        const std::size_t i = std::size_t(y) * w + x;
                        if (!inside[i]) continue;
                        const QPointF at = QPointF(x0 + x + 0.5, y0 + y + 0.5) - from;
                        const float along = float(at.x() * way.x() + at.y() * way.y());
                        const float across = float(at.x() * way.y() - at.y() * way.x());
                        const float in = 1 - clamp01(std::min(along, length - along) / edge);
                        const float r = H0 - edge * (1 - std::sqrt(clamp01(1 - in * in)));
                        profile[i] = std::sqrt(std::max(0.0f, r * r - across * across));
                    }
            }
            else if (e.profile == QLatin1String("bevel"))
            {
                const float b = std::max(0.8f, e.bevel * hw);
                for (std::size_t i = 0; i < n; ++i) if (inside[i]) profile[i] = H0 * smoothstep01(d[i] / b);
            }
            else if (e.profile == QLatin1String("folds"))
            {
                const float period = std::max(4.0f, e.period * hw), b = std::max(0.8f, e.bevel * hw);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        const std::size_t i = std::size_t(y) * w + x;
                        if (!inside[i]) continue;
                        const float along = float(band.horizontal ? x0 + x : y0 + y);
                        const float tri = std::abs(std::fmod(along / period, 1.0f) * 2 - 1);
                        profile[i] = ((tri - 0.5f) * H0 + 0.5f * H0) * smoothstep01(d[i] / b);
                    }
            }
            else if (e.profile == QLatin1String("groove"))
            {
                const float R = std::max(0.8f, dmax);
                for (std::size_t i = 0; i < n; ++i)
                    if (inside[i])
                    {
                        const float u = clamp01(d[i] / R);
                        profile[i] = -H0 * std::sqrt(clamp01(1 - (1 - u) * (1 - u)));
                    }
            }
        }
        // (Metal drawn out into a rim is round already: taller, it would only
        // look thinner.)
        const float taller = e.profile == QLatin1String("groove") ? deep
            : e.type == QLatin1String("stroke") ? std::min(thick, 1.0f) : thick;
        if (taller != 1) for (float &height : profile) height *= taller;
        if (e.profile == QLatin1String("groove")) for (Rgb &c : colour) for (float &v : c) v *= 0.85f;

        // Stack it into the field.
        if (e.ink)
        {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float aa = a[std::size_t(y) * w + x];
                    for (int k = 0; k < 3; ++k)
                        INK.at(x0 + x, y0 + y, k) = INK.at(x0 + x, y0 + y, k) * (1 - aa) + (1 - e.colour[k]) * aa * e.strength;
                }
            continue;
        }
        if (e.overlay)
        {
            const bool black = e.colour[0] == 0 && e.colour[1] == 0 && e.colour[2] == 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const std::size_t i = std::size_t(y) * w + x;
                    const float aa = a[i];
                    for (int k = 0; k < 3; ++k)
                    {
                        float &v = RGB.at(x0 + x, y0 + y, k);
                        v = black ? v * (1 - aa * 0.6f) : v * (1 - aa) + (v * 0.5f + e.colour[k] * 0.5f) * aa;
                    }
                    HEIGHT.at(x0 + x, y0 + y) += profile[i] * aa;
                }
            continue;
        }
        LightGroup &own = groupFor(e.group);
        std::vector<Plane *> emissions;
        for (auto g = groups.begin(); g != groups.end(); ++g) { emissions.push_back(&g->held); emissions.push_back(&g->spill); }
        if (e.sheen)
        {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const std::size_t i = std::size_t(y) * w + x;
                    for (int k = 0; k < 3; ++k) groupFor(QString()).held.at(x0 + x, y0 + y, k) += colour[i][k] * a[i] * 0.6f * Emitted;
                    groupFor(QString()).touch(x0 + x, y0 + y);
                }
            continue;
        }
        const bool lightElement = e.emissive > 0.5f && !e.hasLens && e.coat <= 0;
        const bool lineElement = e.emissive > 0.5f && e.type == QLatin1String("stroke");
        const float liftHeight = e.lift ? *e.lift * hw * thick : 0;
        // How softly a shoot's side runs into what it grew out of.
        const float joint = 0.2f * hw;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const std::size_t i = std::size_t(y) * w + x;
                float aa = a[i];
                if (aa <= 0) continue;
                const int X = x0 + x, Y = y0 + y;
                const float rough = relief.empty() ? 0.0f : relief[i] * reliefScale;
                // (Light running over the rest leaves it as it is.)
                if (!e.streams)
                {
                    float he = (e.lift ? liftHeight : e.stack ? HEIGHT.at(X, Y) : 0.0f) + profile[i] + rough;
                    if (e.rootReach > 0)
                    {
                        // The two are one piece: the higher of them shows, and
                        // where they meet the one runs into the other (Quilez's
                        // polynomial smooth maximum).
                        const float out = float(std::hypot(X - e.rootAt.x(), Y - e.rootAt.y())) / e.rootReach;
                        const float own = profile[i] + rough, under = HEIGHT.at(X, Y), wood = A.at(X, Y);
                        const float risen = own - hw * (1 - smoothstep01(out));
                        const float share = clamp01(0.5f + 0.5f * (risen - under) / joint);
                        he = own * (1 - wood) + (under * (1 - share) + risen * share + joint * share * (1 - share)) * wood;
                        HEIGHT.at(X, Y) = HEIGHT.at(X, Y) * (1 - aa) + he * aa;
                        aa *= 1 - wood * (1 - share);
                    }
                    else
                        HEIGHT.at(X, Y) = HEIGHT.at(X, Y) * (1 - aa) + he * aa;
                    for (int k = 0; k < 3; ++k) RGB.at(X, Y, k) = RGB.at(X, Y, k) * (1 - aa) + colour[i][k] * aa;
                    METAL.at(X, Y) = METAL.at(X, Y) * (1 - aa) + e.metal * aa;
                    ROUGH.at(X, Y) = ROUGH.at(X, Y) * (1 - aa) + e.rough * aa;
                    COAT.at(X, Y) = COAT.at(X, Y) * (1 - aa) + e.coat * aa;
                    GLEAM.at(X, Y) = GLEAM.at(X, Y) * (1 - aa) + e.gleam * aa;
                    OWN.at(X, Y) = OWN.at(X, Y) * (1 - aa) + e.own * aa;
                    LIGHT.at(X, Y) = lightElement ? std::max(LIGHT.at(X, Y) * (1 - aa), aa) : LIGHT.at(X, Y) * (1 - aa);
                    A.at(X, Y) = A.at(X, Y) + aa * (1 - A.at(X, Y));
                }
                // The element covers every group's light under it, and gives
                // its own.
                const std::size_t at = (std::size_t(Y) * W + X) * 3;
                for (Plane *emission : emissions)
                {
                    float *v = emission->data.data() + at;
                    v[0] *= 1 - aa;
                    v[1] *= 1 - aa;
                    v[2] *= 1 - aa;
                }
                // Light keeps its colour: what its colour cannot show becomes
                // halo.
                if (e.emissive > 0)
                {
                    const float strength = e.emissive * e.lit * Emitted;
                    const float hold = 1 / std::max(1.0f, std::max({colour[i][0], colour[i][1], colour[i][2]}) * strength);
                    for (int k = 0; k < 3; ++k)
                    {
                        const float light = colour[i][k] * strength * aa;
                        own.held.at(X, Y, k) += light * hold;
                        own.spill.at(X, Y, k) += light * (1 - hold);
                    }
                }
                if (e.covers)
                    for (LightGroup &each : groups)
                        for (Plane *under : {&each.glow, &each.halo})
                            if (!under->data.empty())
                                for (int k = 0; k < 3; ++k) under->data[at + k] *= 1 - aa;
                if (e.emissive > 0 || e.glow) own.touch(X, Y);
                LINE.at(X, Y) = lineElement ? std::max(LINE.at(X, Y) * (1 - aa), aa) : LINE.at(X, Y) * (1 - aa);
                if (e.glow)
                {
                    const Rgb g = rainbowLight.empty() ? *e.glow : rainbowLight[i];
                    const float strength = (e.emissive > 0 ? 1.0f : 0.7f) * std::min(e.glowGain, 1.6f) * e.lit;
                    for (int k = 0; k < 3; ++k) own.glow.at(X, Y, k) += g[k] * aa * strength;
                    if (e.glowGain > 1.6f)
                    {
                        if (own.halo.data.empty()) own.halo = Plane(W, H, 3);
                        for (int k = 0; k < 3; ++k) own.halo.at(X, Y, k) += g[k] * aa * e.glowGain * e.lit;
                    }
                }
            }
    }

    field.W = W;
    field.H = H;
    field.hw = hw;
    const QJsonObject light = scene.value(QLatin1String("light")).toObject();
    field.lightX = light.value(QLatin1String("x")).toDouble(1) < 0 ? -1 : 1;
    field.lightY = light.value(QLatin1String("y")).toDouble(1) < 0 ? -1 : 1;
    field.toPicture = toPicture;
    field.band = std::move(band);
    field.A = std::move(A);
    field.RGB = std::move(RGB);
    field.HEIGHT = std::move(HEIGHT);
    field.METAL = std::move(METAL);
    field.ROUGH = std::move(ROUGH);
    field.COAT = std::move(COAT);
    field.GLEAM = std::move(GLEAM);
    field.INK = std::move(INK);
    field.BODY = std::move(BODY);
    field.LIGHT = std::move(LIGHT);
    field.LINE = std::move(LINE);
    field.OWN = std::move(OWN);
    field.groups = std::move(groups);
    return QString();
}

// A solid's outline made smooth where it is finely notched (a row of studs
// or ribs along an edge, which would stand as fins down a 3D wall): the
// notches narrower than 2 * radius are closed (the coverage grown by
// `radius` and taken back, by exact distances), and round about them every
// map is evened out from the covered pixels near it - a blur weighted by the
// coverage, normalized convolution (Knutsson and Westin, "Normalized and
// Differential Convolution", 1993) - so the edge there is one smooth
// surface. Wider openings and the rest of the decoration stay as drawn.
void smoothNotches(Field &f, float radius)
{
    const int W = f.W, H = f.H;
    const std::size_t n = std::size_t(W) * H;
    std::vector<uint8_t> outside(n), grown(n), filled(n), elsewhere(n);
    for (std::size_t i = 0; i < n; ++i) outside[i] = f.A.data[i] < 0.5f;
    const std::vector<float> reach = distanceInside(outside, W, H);
    for (std::size_t i = 0; i < n; ++i) grown[i] = !outside[i] || reach[i] <= radius;
    const std::vector<float> depth = distanceInside(grown, W, H);
    bool any = false;
    for (std::size_t i = 0; i < n; ++i)
    {
        filled[i] = outside[i] && depth[i] > radius;
        any = any || filled[i];
    }
    if (!any) return;
    for (std::size_t i = 0; i < n; ++i) elsewhere[i] = !filled[i];
    // How far each pixel lies from the nearest notch.
    const std::vector<float> nearest = distanceInside(elsewhere, W, H);
    const float zone = 2 * radius;
    // The maps weighted by the coverage, the weights, and the closed outline.
    constexpr int maps = 13;
    Plane weighted(W, H, maps), weight(W, H), closed(W, H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const std::size_t i = std::size_t(y) * W + x;
            const float c = f.A.data[i];
            weight.at(x, y) = c;
            closed.at(x, y) = !outside[i] || filled[i] ? 1.0f : 0.0f;
            const float values[maps] = {f.RGB.at(x, y, 0), f.RGB.at(x, y, 1), f.RGB.at(x, y, 2),
                                        f.INK.at(x, y, 0), f.INK.at(x, y, 1), f.INK.at(x, y, 2),
                                        f.METAL.at(x, y), f.ROUGH.at(x, y), f.COAT.at(x, y), f.GLEAM.at(x, y),
                                        f.HEIGHT.at(x, y), f.LIGHT.at(x, y), f.OWN.at(x, y)};
            for (int k = 0; k < maps; ++k) weighted.at(x, y, k) = values[k] * c;
        }
    const float sigma = std::max(1.0f, radius * 0.6f);
    const Plane spread = gaussian(std::move(weighted), sigma), spreadWeight = gaussian(std::move(weight), sigma);
    const Plane outline = gaussian(std::move(closed), sigma);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const std::size_t i = std::size_t(y) * W + x;
            if (nearest[i] > zone) continue;
            const float w = spreadWeight.at(x, y);
            if (w > 1e-4f)
            {
                float v[maps];
                for (int k = 0; k < maps; ++k) v[k] = spread.at(x, y, k) / w;
                for (int k = 0; k < 3; ++k)
                {
                    f.RGB.at(x, y, k) = v[k];
                    f.INK.at(x, y, k) = v[3 + k];
                }
                f.METAL.at(x, y) = v[6];
                f.ROUGH.at(x, y) = v[7];
                f.COAT.at(x, y) = v[8];
                f.GLEAM.at(x, y) = v[9];
                f.HEIGHT.at(x, y) = v[10];
                f.LIGHT.at(x, y) = v[11];
                f.OWN.at(x, y) = v[12];
            }
            f.A.at(x, y) = outline.at(x, y);
        }
}

} // namespace

namespace
{

float toneMap(float v) { return clamp01(v / (1 + 0.12f * v)); }

// A picture's value as linear light, as the 3D scene's shaders turn a colour.
float linearLight(float v) { return v * (v * (v * 0.305306011f + 0.682171111f) + 0.012522878f); }
// A light of a colour, as bright as it was, in a 3D scene's linear light. The
// scene's bloom lays the light it spreads over it, which on a screen is about
// 0.6 times as strong again: what the colour has less of than its strongest
// part is that much lower, so that with its glow it is seen as it was chosen.
void holdColour(float *rgb)
{
    const float most = std::max({rgb[0], rgb[1], rgb[2]});
    if (!(most > 0)) return;
    for (int k = 0; k < 3; ++k)
    {
        const float share = rgb[k] / most, held = linearLight(share / 1.6f) * std::min(1.0f, most);
        const float t = clamp01((share - 0.85f) / 0.15f), strong = t * t * (3 - 2 * t);
        rgb[k] = held + (most - held) * strong;
    }
}

// The base: a field's surfaces lit, over the shadow they cast, with the light
// that is in no group (`held`), and the veil over them where `shine` is one.
// The shadow is gone before the edge of the `window` they are seen through,
// which would cut it off in a straight line.
QImage litSurfaces(const Field &field, const Plane &held, const std::optional<QRectF> &window, QImage &shine)
{
    const int W = field.W, H = field.H;
    const float hw = field.hw;
    const Plane &A = field.A, &RGB = field.RGB, &HEIGHT = field.HEIGHT, &METAL = field.METAL, &ROUGH = field.ROUGH,
                &COAT = field.COAT, &GLEAM = field.GLEAM, &INK = field.INK, &LIGHT = field.LIGHT;
    const Plane smooth = gaussian(HEIGHT, 0.7f * 1.0f);
    std::vector<float> nx(std::size_t(W) * H), ny(nx.size()), nz(nx.size());
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float gx = W > 1 ? (x == 0 ? smooth.at(1, y) - smooth.at(0, y)
                                     : x == W - 1 ? smooth.at(W - 1, y) - smooth.at(W - 2, y)
                                                  : (smooth.at(x + 1, y) - smooth.at(x - 1, y)) * 0.5f) : 0;
            const float gy = H > 1 ? (y == 0 ? smooth.at(x, 1) - smooth.at(x, 0)
                                     : y == H - 1 ? smooth.at(x, H - 1) - smooth.at(x, H - 2)
                                                  : (smooth.at(x, y + 1) - smooth.at(x, y - 1)) * 0.5f) : 0;
            const float len = std::sqrt(gx * gx + gy * gy + 1);
            const std::size_t i = std::size_t(y) * W + x;
            nx[i] = -gx / len;
            ny[i] = -gy / len;
            nz[i] = 1 / len;
        }
    float L[3] = {-0.5f * field.lightX, -0.62f * field.lightY, 0.6f};
    {
        const float l = std::sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
        for (float &v : L) v /= l;
    }
    float Hv[3] = {L[0], L[1], L[2] + 1};
    {
        const float l = std::sqrt(Hv[0] * Hv[0] + Hv[1] * Hv[1] + Hv[2] * Hv[2]);
        for (float &v : Hv) v /= l;
    }
    // The shadows the relief casts away from the light.
    std::vector<float> shadow(nx.size(), 1.0f);
    {
        const float step = std::max(1.0f, hw / 16.0f);
        const float planar = std::hypot(L[0], L[1]);
        const float rise = L[2] / planar, dirx = L[0] / planar, diry = L[1] / planar;
        const float soft = std::max(1.0f, hw * 0.06f);
        for (int k = 1; k < 25; ++k)
        {
            const int sx = int(std::lround(dirx * k * step)), sy = int(std::lround(diry * k * step));
            const float drop = k * step * rise;
            for (int y = 0; y < H; ++y)
            {
                const int yy = std::clamp(y + sy, 0, H - 1);
                for (int x = 0; x < W; ++x)
                {
                    const int xx = std::clamp(x + sx, 0, W - 1);
                    const float block = (HEIGHT.at(xx, yy) - HEIGHT.at(x, y) - drop) / soft;
                    float &s = shadow[std::size_t(y) * W + x];
                    s = std::min(s, 1 - clamp01(block) * 0.75f);
                }
            }
        }
    }
    const Plane hollow = gaussian(HEIGHT, hw * 0.12f);
    // The cast shadow on the desktop below.
    Plane shifted(W, H);
    {
        const int dy = int(hw * 0.12f), dx = int(hw * 0.06f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const int sx = x - dx, sy = y - dy;
                if (sx >= 0 && sy >= 0 && sx < W && sy < H) shifted.at(x, y) = A.at(sx, sy);
            }
    }
    Plane cast = gaussian(shifted, hw * 0.14f);
    if (window)
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                cast.at(x, y) *= smoothstep01(insideOf(*window, x, y) / (0.28f * hw));
    QImage base(W, H, QImage::Format_ARGB32_Premultiplied);
    // The studio mirrored, as product photographs light glossy things: a large
    // softbox overhead (arched, so that a bright rim runs on where its edge
    // slopes, and fades out where that turns down to the side), a strip light at
    // the left, a dark room, a little bounce from the floor; sharp on polished
    // surfaces, spread out on rough ones.
    const auto studio = [&field](const Rgb &n) {
        const float ndv = std::max(0.0f, n[2]), rx = 2 * ndv * n[0] * field.lightX, ry = 2 * ndv * n[1] * field.lightY;
        const auto soft = [](float v, float lo, float hi, float width) {
            return clamp01((v - lo) / width) * clamp01((hi - v) / width);
        };
        const float lean = std::hypot(rx, ry), up = lean > 1e-4f ? -ry / lean : 0.0f;
        const float arch = clamp01((up - 0.15f) / 0.5f);
        const float softbox = soft(lean, 0.58f, 1.05f, 0.08f) * arch * arch;
        const float stripLight = soft(-rx, 0.72f, 1.1f, 0.05f) * soft(-ry, -0.3f, 0.55f, 0.1f);
        return 0.02f + 3.2f * softbox + 1.4f * stripLight + 0.16f * clamp01(ry - 0.2f);
    };
    for (int y = 0; y < H; ++y)
    {
        QRgb *out = reinterpret_cast<QRgb *>(base.scanLine(y));
        for (int x = 0; x < W; ++x)
        {
            const std::size_t i = std::size_t(y) * W + x;
            // (The maps hold as much of a surface as it covers of the pixel.)
            const float coverage = A.at(x, y), whole = coverage > 1e-3f ? 1 / coverage : 0.0f;
            const float ao = std::clamp(1 - (hollow.at(x, y) - HEIGHT.at(x, y)) * (2.2f / hw), 0.45f, 1.0f);
            const float rough = ROUGH.at(x, y), metal = METAL.at(x, y) * whole;
            const float r2 = std::max(rough, 0.04f) * std::max(rough, 0.04f);
            const float power = std::clamp(2 / r2, 4.0f, 600.0f);
            const float blur = clamp01(rough * 1.7f);
            // A light tent round shining things fills the dark of the room.
            const float tent = std::max(0.0f, GLEAM.at(x, y) - 1);
            const float lightCover = LIGHT.at(x, y) * whole;
            float rgb[3] = {0, 0, 0};
            const auto shade = [&](const Rgb &n, float sharp, float share) {
                const float ndl = std::max(0.0f, n[0] * L[0] + n[1] * L[1] + n[2] * L[2]);
                const float ndh = std::max(0.0f, n[0] * Hv[0] + n[1] * Hv[1] + n[2] * Hv[2]);
                const float spec = ndh > 1e-3f ? std::exp(power * std::log(ndh)) * (power + 8) / (8 * float(M_PI)) * 0.12f : 0.0f;
                const float env = sharp * (1 - blur) + 0.7f * blur + tent * 0.85f;
                const float ambient = 0.3f + 0.12f * clamp01(-n[1]);
                const float grazing = 1 - std::max(0.0f, n[2]), grazing2 = grazing * grazing;
                const float fresnel = grazing2 * grazing2 * grazing;
                const float coatShare = (0.05f + 0.95f * fresnel) * COAT.at(x, y) * whole;
                for (int k = 0; k < 3; ++k)
                {
                    const float albedo = RGB.at(x, y, k) * whole;
                    const float F0 = 0.04f * (1 - metal) + albedo * metal;
                    const float fres = F0 + (1 - F0) * fresnel;
                    const float diffuse = albedo * (1 - metal) * (ambient + 0.95f * ndl * shadow[i]) * ao;
                    const float reflect = env * fres * (0.35f + 0.65f * metal) * ao;
                    const float specular = spec * shadow[i] * fres * 3.0f * (1 + tent * 0.5f);
                    float surface = diffuse + reflect + specular;
                    surface = surface * (1 - coatShare) + sharp * coatShare * 1.6f * ao;
                    float lit = surface * (1 - lightCover * 0.85f) + held.at(x, y, k) * whole;
                    lit *= 1 - INK.at(x, y, k);
                    rgb[k] += toneMap(lit) * coverage * share;
                }
            };
            const Rgb own{nx[i], ny[i], nz[i]};
            const float mirrored = studio(own);
            // Where the edge of a light in it runs through the pixel, four
            // places within that are lit, each turned as far toward its
            // neighbours as it lies near them: the edge has no steps.
            std::array<Rgb, 4> turned;
            std::array<float, 4> seen;
            float least = mirrored, most = mirrored;
            if (coverage > 1e-3f && metal * (1 - blur) + COAT.at(x, y) * whole > 0.1f && x > 0 && y > 0 && x + 1 < W && y + 1 < H)
                for (std::size_t k = 0; k < 4; ++k)
                {
                    const std::size_t beside = k % 2 ? i + 1 : i - 1, over = k / 2 ? i + std::size_t(W) : i - std::size_t(W);
                    const auto toward = [&](std::size_t to, int at) {
                        return A.data[to] < 0.5f ? 0.0f : ((at == 0 ? nx : at == 1 ? ny : nz)[to] - own[std::size_t(at)]) * 0.25f; };
                    Rgb &n = turned[k];
                    for (int at = 0; at < 3; ++at) n[std::size_t(at)] = own[std::size_t(at)] + toward(beside, at) + toward(over, at);
                    const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    for (float &part : n) part /= std::max(1e-6f, length);
                    seen[k] = studio(n);
                    least = std::min(least, seen[k]);
                    most = std::max(most, seen[k]);
                }
            if (most - least > 0.1f)
                for (std::size_t k = 0; k < 4; ++k) shade(turned[k], seen[k], 0.25f);
            else
                shade(own, mirrored, 1);
            const float alpha = clamp01(coverage + cast.at(x, y) * 0.6f * (1 - coverage));
            out[x] = qRgba(int(std::lround(std::min(rgb[0], alpha) * 255)), int(std::lround(std::min(rgb[1], alpha) * 255)),
                           int(std::lround(std::min(rgb[2], alpha) * 255)), int(std::lround(alpha * 255)));
            if (shine.isNull()) continue;
            const auto veil = [&](int k) { return int(std::lround((0.55f * coverage + 0.45f * rgb[k]) * 0.4f * 255)); };
            reinterpret_cast<QRgb *>(shine.scanLine(y))[x] =
                qRgba(veil(0), veil(1), veil(2), int(std::lround(coverage * 0.4f * 255)));
        }
    }
    return base;
}

// What a field's surfaces are lit from, told apart by two hashes of it.
std::array<std::size_t, 2> keyOf(const Field &field, const Plane &held)
{
    std::array<std::size_t, 2> key{std::size_t(field.W) * (field.lightX < 0 ? 3 : 1), std::size_t(field.H) * (field.lightY < 0 ? 3 : 1)};
    for (const Plane *plane : {&field.A, &field.RGB, &field.HEIGHT, &field.METAL, &field.ROUGH, &field.COAT,
                               &field.GLEAM, &field.INK, &field.LIGHT, &held})
        for (std::size_t &each : key)
            each = qHashBits(plane->data.data(), plane->data.size() * sizeof(float), each * 31 + (&each == key.data() ? 1 : 7919));
    return key;
}

} // namespace

DecorationBake bakeDecoration(const QJsonObject &scene, const QString &materialDirectory, qreal requestedScale,
                              qsizetype maximumPixels, const std::function<bool()> &cancelled, const QList<QImage> &icons,
                              DecorationStill *still, int times)
{
    DecorationBake bake;
    Field field;
    const QString failed = buildField(field, scene, materialDirectory, requestedScale, maximumPixels, cancelled, icons, times);
    bake.bounds = field.bounds;
    bake.scale = field.scale;
    if (!failed.isEmpty())
    {
        bake.error = failed;
        return bake;
    }
    const auto stop = [&]() {
        if (!cancelled || !cancelled()) return false;
        bake.layers.clear();
        bake.rects.clear();
        bake.error = QStringLiteral("cancelled");
        return true;
    };
    const int W = field.W, H = field.H;
    const double scale = field.scale;
    const float hw = field.hw;
    const QTransform &toPicture = field.toPicture;
    const Plane &A = field.A, &INK = field.INK, &LINE = field.LINE;
    QHash<QString, LightGroup> &groups = field.groups;

    // Lighting.
    if (stop()) return bake;
    // What a group's light has over what a picture shows goes to its glow.
    for (auto g = groups.begin(); g != groups.end(); ++g)
        for (int y = std::max(0, g->top); y <= g->bottom; ++y)
        {
            const std::size_t from = (std::size_t(y) * W + g->left) * 3, to = (std::size_t(y) * W + g->right + 1) * 3;
            for (std::size_t i = from; i < to; ++i) g->glow.data[i] += g->spill.data[i];
        }
    // The window the panel is seen through, in the pictures' pixels.
    std::optional<QRectF> window;
    float windowFade = 0;
    if (scene.value(QLatin1String("clip")).isObject())
    {
        const QJsonObject clip = scene.value(QLatin1String("clip")).toObject();
        window = toPicture.mapRect(QRectF(clip.value(QLatin1String("x")).toDouble(), clip.value(QLatin1String("y")).toDouble(),
                                          clip.value(QLatin1String("width")).toDouble(), clip.value(QLatin1String("height")).toDouble()));
        windowFade = float(clip.value(QLatin1String("fade")).toDouble(0.35 * hw / scale) * scale);
    }
    QImage shine = scene.value(QLatin1String("shine")).toBool() ? QImage(W, H, QImage::Format_ARGB32_Premultiplied) : QImage();
    const Plane &ungroupedHeld = groups[QString()].held;
    // A frame of a loop whose surfaces are the last one's has its base.
    const std::array<std::size_t, 2> key = still ? keyOf(field, ungroupedHeld) : std::array<std::size_t, 2>();
    QImage base;
    if (still && shine.isNull() && still->key == key)
        base = still->base;
    if (base.isNull())
        base = litSurfaces(field, ungroupedHeld, window, shine);
    if (still) *still = {key, base};
    if (window)
    {
        fadeToWindow(base, QPoint(0, 0), *window, windowFade);
        if (!shine.isNull()) fadeToWindow(shine, QPoint(0, 0), *window, windowFade);
    }
    bake.layers.insert(QStringLiteral("base"), base);
    bake.rects.insert(QStringLiteral("base"), QRect(0, 0, W, H));
    if (!shine.isNull())
    {
        bake.layers.insert(QStringLiteral("shine"), shine);
        bake.rects.insert(QStringLiteral("shine"), QRect(0, 0, W, H));
    }
    if (stop()) return bake;

    // Each group's lights: its light where it lies and its halo round it.
    // Halo from lights in no group goes with the lights.
    QHash<QString, Plane> blooms;
    QHash<QString, QRect> reaches;
    for (auto g = groups.begin(); g != groups.end(); ++g)
    {
        const QString name = g.key().isEmpty() ? QStringLiteral("lights") : g.key();
        Plane bloom(W, H, 3);
        bool any = false;
        if (g->right >= 0)
        {
            // The halo spreads three of its widest radii round the lights.
            const int spread = int(std::ceil(3 * std::max(32.0f * hw / 48.0f, g->halo.data.empty() ? 0.0f : 0.9f * hw))) + 2;
            const QRect area = QRect(QPoint(g->left, g->top), QPoint(g->right, g->bottom))
                                   .adjusted(-spread, -spread, spread, spread).intersected(QRect(0, 0, W, H));
            for (int y = area.top(); y <= area.bottom() && !any; ++y)
                for (int x = area.left(); x <= area.right() && !any; ++x)
                    if (g->glow.at(x, y, 0) + g->glow.at(x, y, 1) + g->glow.at(x, y, 2) > 1e-5f) any = true;
            Plane local(area.width(), area.height(), 3, 0);
            if (any)
                local = halo(cropped(g->glow, area), {{1.5f * hw / 48.0f, 0.8f}, {5.0f * hw / 48.0f, 0.65f},
                                                      {14.0f * hw / 48.0f, 0.45f}, {32.0f * hw / 48.0f, 0.28f}});
            if (!g->halo.data.empty())
            {
                any = true;
                // A bright light's (a flame's, a star's). Seen through a window
                // it spreads no farther than there is room for round it: it
                // stays round, where one cut at the window's edge would show
                // that edge.
                for (const auto &[sigma, weight] : {std::pair(0.35f * hw, 4.0f), std::pair(0.9f * hw, 2.2f)})
                {
                    Plane from = cropped(g->halo, area);
                    if (window)
                        for (int y = 0; y < area.height(); ++y)
                            for (int x = 0; x < area.width(); ++x)
                            {
                                const float room = smoothstep01(insideOf(*window, area.x() + x, area.y() + y) / (1.6f * sigma));
                                for (int k = 0; k < 3; ++k) from.at(x, y, k) *= room;
                            }
                    Plane wide = halo(from, {{sigma, weight}});
                    for (int y = 0; y < area.height(); ++y)
                        for (int x = 0; x < area.width(); ++x)
                        {
                            const float there = window ? smoothstep01(insideOf(*window, area.x() + x, area.y() + y) / (0.9f * hw)) : 1.0f;
                            for (int k = 0; k < 3; ++k) local.at(x, y, k) += wide.at(x, y, k) * there;
                        }
                }
            }
            for (int y = 0; y < area.height(); ++y)
                std::copy_n(&local.data[std::size_t(y) * area.width() * 3], std::size_t(area.width()) * 3,
                            &bloom.data[(std::size_t(area.y() + y) * W + area.x()) * 3]);
            reaches[name] = reaches.value(name).united(area);
            if (!g.key().isEmpty()) reaches[g.key()] = reaches.value(g.key()).united(area);
        }
        if (!any && g.key().isEmpty()) continue;
        auto existing = blooms.find(name);
        if (existing == blooms.end()) blooms.insert(name, bloom);
        else for (std::size_t i = 0; i < bloom.data.size(); ++i) existing->data[i] += bloom.data[i];
    }
    QStringList names = blooms.keys();
    for (auto g = groups.begin(); g != groups.end(); ++g)
        if (!g.key().isEmpty() && !names.contains(g.key())) names.append(g.key());
    for (const QString &name : names)
    {
        const Plane *bloom = blooms.contains(name) ? &blooms[name] : nullptr;
        const Plane *held = groups.contains(name) ? &groups[name].held : nullptr;
        const QRect area = reaches.value(name);
        if ((!bloom && !held) || area.isEmpty()) continue;
        if (stop()) return bake;
        // The picture covers only as far as the group's light is seen.
        QImage layer(area.width(), area.height(), QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        bool lit = false;
        int left = area.right(), top = area.bottom(), right = area.left(), bottom = area.top();
        for (int y = area.top(); y <= area.bottom(); ++y)
        {
            QRgb *out = reinterpret_cast<QRgb *>(layer.scanLine(y - area.top())) - area.left();
            for (int x = area.left(); x <= area.right(); ++x)
            {
                float rgb[3];
                // (The halo has died out where the window ends: a light close
                // to that is not seen cut off along a line.)
                const float there = (1 - LINE.at(x, y) * 0.85f) * (window ? smoothstep01(insideOf(*window, x, y) / (0.55f * hw)) : 1.0f);
                for (int k = 0; k < 3; ++k)
                {
                    const float own = held ? held->at(x, y, k) * (1 - INK.at(x, y, k)) : 0.0f;
                    const float halo = bloom ? bloom->at(x, y, k) * there : 0.0f;
                    rgb[k] = toneMap(own + halo);
                }
                // Over whatever lies below, a light adds itself: its colour,
                // and as much cover as its brightest channel.
                const float alpha = std::max({rgb[0], rgb[1], rgb[2]});
                if (alpha > 0.002f) lit = true;
                out[x] = qRgba(int(std::lround(rgb[0] * 255)), int(std::lround(rgb[1] * 255)),
                               int(std::lround(rgb[2] * 255)), int(std::lround(alpha * 255)));
                if (!out[x]) continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = y;
            }
        }
        if (lit)
        {
            if (window) fadeToWindow(layer, area.topLeft(), *window, windowFade);
            // (The faint end of a halo is no light any more.)
            const QRect shown = QRect(QPoint(left - 1, top - 1), QPoint(right + 1, bottom + 1)).intersected(area);
            bake.layers.insert(name, shown == area ? layer : layer.copy(shown.translated(-area.topLeft())));
            bake.rects.insert(name, shown);
        }
    }
    return bake;
}

DecorationBake averaged(DecorationBake bake, int times)
{
    if (times < 2) return bake;
    bake.scale /= times;
    // Each pixel takes in a little of those round it, or slanting edges look
    // stepped: one fine one more on every side, for a fifth.
    constexpr int inside = 5, beside = 1;
    const int shares = times * inside + 2 * beside, all = shares * shares;
    const QRect whole = bake.rects.value(QStringLiteral("base")).toRect();
    const QRect room(0, 0, (whole.width() + times - 1) / times, (whole.height() + times - 1) / times);
    for (auto layer = bake.layers.begin(); layer != bake.layers.end(); ++layer)
    {
        const QImage fine = layer->convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const QRect from = bake.rects.value(layer.key()).toRect();
        const QRect to = QRect(QPoint(std::max(0, from.left() - 1) / times, std::max(0, from.top() - 1) / times),
                               QPoint((from.right() + 1) / times, (from.bottom() + 1) / times)).intersected(room);
        QImage picture(to.size(), QImage::Format_ARGB32_Premultiplied);
        std::vector<std::array<int, 4>> row(std::size_t(from.width()));
        for (int y = to.top(); y <= to.bottom(); ++y)
        {
            // (What the picture's own edge cuts off is as it is there.)
            std::fill(row.begin(), row.end(), std::array<int, 4>{});
            for (int k = -1; k <= times; ++k)
            {
                const int fy = std::clamp(y * times + k, whole.top(), whole.bottom());
                if (fy < from.top() || fy > from.bottom()) continue;
                const int share = k < 0 || k == times ? beside : inside;
                const QRgb *line = reinterpret_cast<const QRgb *>(fine.constScanLine(fy - from.top()));
                for (std::size_t x = 0; x < row.size(); ++x)
                {
                    const QRgb p = line[x];
                    std::array<int, 4> &sum = row[x];
                    sum[0] += share * qRed(p);
                    sum[1] += share * qGreen(p);
                    sum[2] += share * qBlue(p);
                    sum[3] += share * qAlpha(p);
                }
            }
            QRgb *out = reinterpret_cast<QRgb *>(picture.scanLine(y - to.top()));
            for (int x = to.left(); x <= to.right(); ++x)
            {
                int sum[4] = {0, 0, 0, 0};
                for (int k = -1; k <= times; ++k)
                {
                    const int fx = std::clamp(x * times + k, whole.left(), whole.right());
                    if (fx < from.left() || fx > from.right()) continue;
                    const int share = k < 0 || k == times ? beside : inside;
                    const std::array<int, 4> &p = row[std::size_t(fx - from.left())];
                    for (int c = 0; c < 4; ++c) sum[c] += share * p[std::size_t(c)];
                }
                out[x - to.left()] = qRgba((sum[0] + all / 2) / all, (sum[1] + all / 2) / all, (sum[2] + all / 2) / all, (sum[3] + all / 2) / all);
            }
        }
        *layer = picture;
        bake.rects.insert(layer.key(), to);
    }
    return bake;
}

QImage materialAlbedo(const QString &materialDirectory, const QJsonObject &albedo, const QJsonObject &recolour,
                      const QJsonObject &adjust, bool cutOut)
{
    const QString texture = albedo.value(QLatin1String("texture")).toString();
    QImage picture = texture.isEmpty() ? QImage() : materialPicture(materialDirectory, texture, false);
    if (picture.isNull())
    {
        picture = QImage(4, 4, QImage::Format_ARGB32_Premultiplied);
        picture.fill(QColor(albedo.value(QLatin1String("colour")).toString(QStringLiteral("#808080")).left(7)));
    }
    QImage out = picture.convertToFormat(QImage::Format_RGBA8888);
    const int w = out.width(), h = out.height();
    std::vector<Rgb> colour(std::size_t(w) * h);
    std::vector<uchar> shown(colour.size());
    for (int y = 0; y < h; ++y)
    {
        const uchar *line = out.constScanLine(y);
        for (int x = 0; x < w; ++x)
        {
            colour[std::size_t(y) * w + x] = {line[x * 4] / 255.0f, line[x * 4 + 1] / 255.0f, line[x * 4 + 2] / 255.0f};
            shown[std::size_t(y) * w + x] = line[x * 4 + 3];
        }
    }
    if (albedo.value(QLatin1String("tint")).isString())
    {
        const Rgb tint = colourOf(albedo.value(QLatin1String("tint")).toString());
        for (Rgb &c : colour) for (int k = 0; k < 3; ++k) c[k] *= tint[k];
    }
    if (!recolour.isEmpty())
    {
        // (What the picture leaves clear has no part in them.)
        double meanS = 0, meanV = 0, all = 0;
        std::vector<Rgb> hsv(colour.size());
        for (std::size_t i = 0; i < colour.size(); ++i)
        {
            const double share = shown[i] / 255.0;
            hsv[i] = rgbToHsv(colour[i]);
            meanS += hsv[i][1] * share;
            meanV += hsv[i][2] * share;
            all += share;
        }
        const float ms = float(meanS / std::max(1.0, all)), mv = float(meanV / std::max(1.0, all));
        const float hue = number(recolour, "hue", 0), saturation = number(recolour, "saturation", 0);
        const float value = number(recolour, "value", 0.5f);
        for (std::size_t i = 0; i < colour.size(); ++i)
            colour[i] = hsvToRgb({hue / 360.0f, movedTo(hsv[i][1], ms, saturation, 0.02f), movedTo(hsv[i][2], mv, value, 0.04f)});
    }
    if (!adjust.isEmpty())
    {
        const float hue = number(adjust, "hue", 0), saturation = number(adjust, "saturation", 1);
        const float brightness = number(adjust, "brightness", 1);
        for (Rgb &c : colour)
        {
            const Rgb hsv = rgbToHsv(c);
            c = hsvToRgb({hsv[0] + hue / 360.0f, clamp01(hsv[1] * saturation), clamp01(hsv[2] * brightness)});
        }
    }
    for (int y = 0; y < h; ++y)
    {
        uchar *line = out.scanLine(y);
        for (int x = 0; x < w; ++x)
        {
            const Rgb &c = colour[std::size_t(y) * w + x];
            for (int k = 0; k < 3; ++k) line[x * 4 + k] = uchar(std::lround(clamp01(c[k]) * 255));
            line[x * 4 + 3] = cutOut ? shown[std::size_t(y) * w + x] : 255;
        }
    }
    return out;
}

QImage materialHeights(const QString &materialDirectory, const QString &texture)
{
    if (texture.isEmpty()) return {};
    const QImage heights = materialPicture(materialDirectory, texture, true);
    return heights.isNull() ? QImage() : heights.convertToFormat(QImage::Format_Grayscale8);
}

DecorationSurface decorationSurface(const QJsonObject &scene, const QString &materialDirectory, qreal requestedScale,
                                    qsizetype maximumPixels, const std::function<bool()> &cancelled)
{
    DecorationSurface surface;
    Field field;
    const QString failed = buildField(field, scene, materialDirectory, requestedScale, maximumPixels, cancelled);
    surface.bounds = field.bounds;
    surface.scale = field.scale;
    if (!failed.isEmpty())
    {
        surface.error = failed;
        return surface;
    }
    // A solid stands on a smooth outline where the flat pictures have a fine
    // row of notches. (Between lines of light there are none to close.)
    const bool asDrawn = scene.value(QLatin1String("lightsAsDrawn")).toBool();
    if (!asDrawn) smoothNotches(field, std::max(1.5f, 0.07f * field.hw));
    const int W = field.W, H = field.H;
    const float hw = field.hw;
    const std::size_t n = std::size_t(W) * H;
    surface.halfWidth = hw;
    surface.size = QSize(W, H);
    surface.cover.assign(field.A.data.begin(), field.A.data.end());
    surface.rise.assign(field.HEIGHT.data.begin(), field.HEIGHT.data.end());
    // The light reaching hollows and the light picking out the relief, as
    // the flat lighting has them.
    const Plane hollow = gaussian(field.HEIGHT, hw * 0.12f);
    const Plane smooth = gaussian(field.HEIGHT, 0.7f);
    // How much of the round about the decoration covers, evened out over a
    // few pixels: a wall's share of what it is made of (a thin part's
    // walls, seen edge on, show less of it than a broad one's).
    const Plane around = gaussian(field.A, 3.0f);
    surface.albedo.resize(qsizetype(n) * 4);
    surface.finish.resize(qsizetype(n) * 4);
    surface.shape.resize(qsizetype(n) * 4 * qsizetype(sizeof(qfloat16)));
    auto *albedo = reinterpret_cast<uchar *>(surface.albedo.data());
    auto *finish = reinterpret_cast<uchar *>(surface.finish.data());
    auto *shape = reinterpret_cast<qfloat16 *>(surface.shape.data());
    const auto byte = [](float v) { return uchar(std::lround(clamp01(v) * 255)); };
    // A row at a time: the processor turns many into half floats at once.
    std::vector<float> shapes(std::size_t(W) * 4);
    for (int y = 0; y < H; ++y)
    {
        if (cancelled && cancelled())
        {
            surface = DecorationSurface{};
            surface.error = QStringLiteral("cancelled");
            return surface;
        }
        for (int x = 0; x < W; ++x)
        {
            const std::size_t i = std::size_t(y) * W + x;
            const float ao = std::clamp(1 - (hollow.at(x, y) - field.HEIGHT.at(x, y)) * (2.2f / hw), 0.45f, 1.0f);
            for (int k = 0; k < 3; ++k) albedo[i * 4 + k] = byte(field.RGB.at(x, y, k) * (1 - field.INK.at(x, y, k)));
            albedo[i * 4 + 3] = byte(ao);
            finish[i * 4 + 0] = byte(field.METAL.at(x, y));
            finish[i * 4 + 1] = byte(field.ROUGH.at(x, y));
            finish[i * 4 + 2] = byte(field.COAT.at(x, y));
            finish[i * 4 + 3] = byte(field.GLEAM.at(x, y) / 3);
            shapes[std::size_t(x) * 4 + 0] = smooth.at(x, y);
            shapes[std::size_t(x) * 4 + 1] = field.LIGHT.at(x, y);
            shapes[std::size_t(x) * 4 + 2] = around.at(x, y);
            shapes[std::size_t(x) * 4 + 3] = field.OWN.at(x, y);
        }
        qFloatToFloat16(shape + std::size_t(y) * W * 4, shapes.data(), qsizetype(shapes.size()));
    }
    // Each group's own light, as bright as the flat lighting has it before
    // it is held to what a picture can show (a 3D scene's bloom spreads what
    // is brighter), and a share of the glow its lights give round them; or
    // just as the flat picture shows it, in the scene's linear light. A look
    // whose beams keep a chosen colour (`lightsKeepColour`) has it in linear
    // light too, as bright: taken as it is, nearly every one came out white.
    const bool keepColour = scene.value(QLatin1String("lightsKeepColour")).toBool();
    for (auto g = field.groups.cbegin(); g != field.groups.cend(); ++g)
    {
        if (g->right < 0) continue;
        const QString name = g.key().isEmpty() ? QStringLiteral("lights") : g.key();
        const QRect rect = QRect(QPoint(g->left, g->top), QPoint(g->right, g->bottom)).intersected(QRect(0, 0, W, H));
        if (rect.isEmpty()) continue;
        DecorationSurface::Light light;
        light.rect = rect;
        light.data.resize(qsizetype(rect.width()) * rect.height() * 4 * qsizetype(sizeof(qfloat16)));
        auto *out = reinterpret_cast<qfloat16 *>(light.data.data());
        bool lit = false;
        std::vector<float> row(std::size_t(rect.width()) * 4, 1.0f);
        for (int y = rect.top(); y <= rect.bottom(); ++y)
        {
            for (int x = rect.left(); x <= rect.right(); ++x)
                for (int k = 0; k < 3; ++k)
                {
                    float v = (g->held.at(x, y, k) + g->spill.at(x, y, k) + g->glow.at(x, y, k) * 0.35f) * (1 - field.INK.at(x, y, k));
                    if (asDrawn)
                    {
                        // (A half-covered pixel keeps its share.)
                        const float cover = std::max(field.A.at(x, y), 1e-3f);
                        v = linearLight(toneMap(g->held.at(x, y, k) * (1 - field.INK.at(x, y, k)) / cover)) * cover;
                    }
                    row[std::size_t(x - rect.left()) * 4 + std::size_t(k)] = v;
                    if (v > 0.002f) lit = true;
                }
            if (keepColour)
                for (std::size_t at = 0; at < row.size(); at += 4) holdColour(&row[at]);
            qFloatToFloat16(out + std::size_t(y - rect.top()) * row.size(), row.data(), qsizetype(row.size()));
        }
        if (!lit) continue;
        auto existing = surface.lights.find(name);
        if (existing == surface.lights.end())
        {
            surface.lights.insert(name, light);
            continue;
        }
        // Lights in no group join the "lights" group: one picture over
        // both rects.
        const QRect both = existing->rect.united(rect);
        QByteArray merged(qsizetype(both.width()) * both.height() * 4 * qsizetype(sizeof(qfloat16)), 0);
        auto *m = reinterpret_cast<qfloat16 *>(merged.data());
        for (const DecorationSurface::Light *part : {&existing.value(), &light})
        {
            const auto *in = reinterpret_cast<const qfloat16 *>(part->data.constData());
            for (int y = 0; y < part->rect.height(); ++y)
                for (int x = 0; x < part->rect.width(); ++x)
                {
                    const std::size_t from = (std::size_t(y) * part->rect.width() + x) * 4;
                    const std::size_t to = (std::size_t(part->rect.top() - both.top() + y) * both.width()
                                            + (part->rect.left() - both.left() + x)) * 4;
                    for (int k = 0; k < 3; ++k) m[to + k] = qfloat16(float(m[to + k]) + float(in[from + k]));
                    m[to + 3] = qfloat16(1.0f);
                }
        }
        existing->rect = both;
        existing->data = merged;
    }
    return surface;
}

namespace
{

// Which of a surface's pixels it covers (at least half), none if it is empty.
std::vector<uint8_t> coveredPixels(const DecorationSurface &surface)
{
    const std::size_t n = std::size_t(surface.size.width()) * surface.size.height();
    std::vector<uint8_t> inside(n);
    bool any = false;
    for (std::size_t i = 0; i < n && i < surface.cover.size(); ++i)
    {
        inside[i] = surface.cover[i] >= 0.5f;
        any = any || inside[i];
    }
    return any ? inside : std::vector<uint8_t>();
}

// The colour, finish and own-light maps: on the outline's half-covered
// pixels the decoration is taken back out of its mix with the empty dark
// round it (the finish from the defaults under it), and past the outline
// each carries the nearest covered pixel's - the margin texture bakers leave
// round what they bake - so filtering and the maps' blurrier levels do not
// pull the dark in at the edge.
void fillColourMargins(DecorationSurface &surface, const std::vector<uint8_t> &inside, const std::vector<int> &nearest)
{
    const std::size_t n = inside.size();
    auto *albedo = reinterpret_cast<uchar *>(surface.albedo.data());
    auto *finish = reinterpret_cast<uchar *>(surface.finish.data());
    auto *shape = reinterpret_cast<qfloat16 *>(surface.shape.data());
    const auto byte = [](float v) { return uchar(std::lround(clamp01(v) * 255)); };
    const float defaults[4] = {0.0f, 0.5f, 0.0f, 1.0f / 3};
    for (std::size_t i = 0; i < n; ++i)
    {
        const float c = surface.cover[i];
        if (!inside[i] || c >= 0.999f) continue;
        for (int k = 0; k < 3; ++k) albedo[i * 4 + k] = byte(float(albedo[i * 4 + k]) / 255.0f / c);
        for (int k = 0; k < 4; ++k)
            finish[i * 4 + k] = byte((float(finish[i * 4 + k]) / 255.0f - defaults[k] * (1 - c)) / c);
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        if (inside[i] || nearest[i] < 0) continue;
        const std::size_t j = std::size_t(nearest[i]);
        std::copy_n(albedo + j * 4, 4, albedo + i * 4);
        std::copy_n(finish + j * 4, 4, finish + i * 4);
        shape[i * 4 + 1] = shape[j * 4 + 1];
        shape[i * 4 + 3] = shape[j * 4 + 3];
    }
}

// Each light's map the same way, carried only a pixel or two past the
// outline: wider, a star by the edge would spread into a blot.
void fillLightMargins(DecorationSurface &surface, const std::vector<uint8_t> &inside, const std::vector<int> &nearest)
{
    const int W = surface.size.width();
    for (auto light = surface.lights.begin(); light != surface.lights.end(); ++light)
    {
        const QRect rect = light->rect;
        auto *data = reinterpret_cast<qfloat16 *>(light->data.data());
        const auto at = [&](int x, int y) {
            return data + (std::size_t(y - rect.top()) * rect.width() + (x - rect.left())) * 4;
        };
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
            {
                const std::size_t i = std::size_t(y) * W + x;
                const float c = surface.cover[i];
                if (!inside[i] || c >= 0.999f) continue;
                qfloat16 *v = at(x, y);
                for (int k = 0; k < 3; ++k) v[k] = qfloat16(float(v[k]) / c);
            }
        for (int y = rect.top(); y <= rect.bottom(); ++y)
            for (int x = rect.left(); x <= rect.right(); ++x)
            {
                const std::size_t i = std::size_t(y) * W + x;
                if (inside[i] || nearest[i] < 0) continue;
                const int fx = nearest[i] % W, fy = nearest[i] / W;
                const bool near = (fx - x) * (fx - x) + (fy - y) * (fy - y) <= 4 && rect.contains(fx, fy);
                qfloat16 *v = at(x, y);
                for (int k = 0; k < 3; ++k) v[k] = near ? at(fx, fy)[k] : qfloat16(0.0f);
            }
    }
}

bool mapsFit(const DecorationSurface &surface)
{
    const qsizetype n = qsizetype(surface.size.width()) * surface.size.height();
    return n > 0 && qsizetype(surface.cover.size()) == n && surface.albedo.size() == n * 4 && surface.finish.size() == n * 4
           && surface.shape.size() == n * 4 * qsizetype(sizeof(qfloat16));
}

} // namespace

EdgePoint edgePoint(float along, QVector2D alongSlope, float height, QVector2D heightSlope, float level, float deep)
{
    EdgePoint p;
    const float u = clamp01(along);
    // Half the solid's thickness, and its middle, where top and underside meet.
    const float half = std::max(0.5f, (level + deep) * 0.5f);
    const float middle = level - half;
    // A quarter circle: upright at the outline, level where it ends.
    const float q = std::sqrt(std::max(0.0f, 1 - (1 - u) * (1 - u)));
    p.top = middle + (height - middle) * q;
    // The underside's curve is the top's mirrored (without the top's raised
    // parts), flat by the time the curve ends.
    const float mirrored = std::min(height, level) - middle;
    const float lower = mirrored + (half - mirrored) * smoothstep01(u);
    const float lowerSlope = (half - mirrored) * 6 * u * (1 - u);
    p.bottom = std::min(p.top, middle - lower * q);
    // Each surface's slope times the curve's height there, which stays
    // finite on the outline, where the curve stands upright; the maps' y
    // turns over into the solid's.
    const QVector2D topSlope = alongSlope * ((height - middle) * (1 - u)) + heightSlope * (q * q);
    const QVector2D lowSlope = alongSlope * -(lower * (1 - u) + lowerSlope * q * q);
    const QVector3D out(-alongSlope.x(), alongSlope.y(), 0);
    p.upward = QVector3D(-topSlope.x(), topSlope.y(), q);
    p.downward = QVector3D(lowSlope.x(), -lowSlope.y(), -q);
    for (QVector3D *n : {&p.upward, &p.downward})
    {
        if (n->lengthSquared() > 1e-12f) *n = n->normalized();
        else *n = out.lengthSquared() > 1e-12f ? out.normalized() : QVector3D(0, 0, n == &p.upward ? 1 : -1);
    }
    // The picture laid round the curve evenly: a point a share of the
    // quarter circle's length round from the outline reads the maps that
    // share of its radius in.
    const float rate = alongSlope.length();
    if (rate > 1e-6f && u > 0 && u < 1)
        p.inward = (std::acos(1 - u) * 2 / float(M_PI) - u) / rate;
    return p;
}

void roundSurfaceEdges(DecorationSurface &surface, float underside)
{
    const int W = surface.size.width(), H = surface.size.height();
    const std::size_t n = std::size_t(W) * H;
    if (W < 2 || H < 2 || surface.cover.size() != n || surface.rise.size() != n) return;
    std::vector<uint8_t> inside(n), outside(n);
    bool any = false;
    for (std::size_t i = 0; i < n; ++i)
    {
        inside[i] = surface.cover[i] >= 0.5f;
        outside[i] = !inside[i];
        any = any || inside[i];
    }
    if (!any) return;
    const float deep = std::max(0.0f, underside) * float(surface.scale);
    // The distance from the outline (which runs half way between a covered
    // pixel's middle and an uncovered one's), inside above 0: each side's
    // exact distance to the other's pixels, a pixel on the outline placed
    // within itself by how much of it is covered, lightly smoothed.
    const std::vector<float> in = distanceInside(inside, W, H), out = distanceInside(outside, W, H);
    Plane signedDistance(W, H);
    for (std::size_t i = 0; i < n; ++i)
    {
        float s = inside[i] ? in[i] - 0.5f : 0.5f - out[i];
        const float c = surface.cover[i];
        if ((inside[i] ? in[i] : out[i]) <= 1.0f && c > 0.0f && c < 1.0f) s = c - 0.5f;
        signedDistance.data[i] = s;
    }
    const Plane distance = gaussian(signedDistance, 0.8f);
    // How wide each part is, and the top's height in general (evened out
    // over half the solid's depth), each from the covered pixels only and
    // carried a little past the outline.
    std::vector<float> depth(n);
    for (std::size_t i = 0; i < n; ++i) depth[i] = inside[i] ? std::max(0.0f, distance.data[i]) : 0.0f;
    const std::vector<float> widest = partHalfWidth(depth, W, H);
    Plane weight(W, H), raised(W, H), wide(W, H);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float m = inside[i] ? 1.0f : 0.0f;
        weight.data[i] = m;
        raised.data[i] = surface.rise[i] * m;
        wide.data[i] = widest[i] * m;
    }
    const float sigma = std::max(2.0f, deep * 0.5f);
    const Plane spreadWeight = gaussian(weight, sigma), spreadRaised = gaussian(raised, sigma);
    const Plane nearWeight = gaussian(weight, 1.5f), nearWide = gaussian(wide, 1.5f);
    surface.edgeAlong.resize(n);
    surface.edgeLevel.resize(n);
    surface.edgeDeep = deep;
    for (std::size_t i = 0; i < n; ++i)
    {
        const float level = spreadWeight.data[i] > 1e-4f ? spreadRaised.data[i] / spreadWeight.data[i] : 0.0f;
        const float half = std::max(0.5f, (level + deep) * 0.5f);
        const float across = nearWeight.data[i] > 1e-3f ? nearWide.data[i] / nearWeight.data[i] : half;
        // The curve reaches right across, to the part's middle: a soft body
        // rounds like a cushion, lit and shaded all the way over.
        const float radius = std::max(0.5f, across);
        surface.edgeAlong[i] = distance.data[i] / radius;
        surface.edgeLevel[i] = level;
    }
}


void fillSurfaceMargins(DecorationSurface &surface)
{
    if (!mapsFit(surface)) return;
    const std::vector<uint8_t> inside = coveredPixels(surface);
    if (inside.empty()) return;
    const std::vector<int> nearest = nearestOf(inside, surface.size.width(), surface.size.height());
    fillColourMargins(surface, inside, nearest);
    fillLightMargins(surface, inside, nearest);
}

qsizetype forgetMaterialPictures()
{
    auto &[mutex, cache] = materialPictures();
    QMutexLocker lock(&mutex);
    const qsizetype count = cache.size();
    cache = {};
    return count;
}

} // namespace ArchDock
