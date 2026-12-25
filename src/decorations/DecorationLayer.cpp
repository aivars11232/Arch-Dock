#include "DecorationLayer.h"

#include <QHash>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace
{

// The node keeps a texture for each picture of the layer's loop; it is
// deleted on the render thread with them. While blades come out of a hilt
// each is a piece of the picture of its own, drawn by a node under this one.
class LayerNode : public QSGSimpleTextureNode
{
public:
    ~LayerNode() override { qDeleteAll(textures); }
    QHash<qint64, QSGTexture *> textures;
    QList<QSGSimpleTextureNode *> blades;
    // The end of the hilt's shadow past each mouth (ShadowEnd), under the
    // blades; made once, as the hilt stands still through the whole loop.
    QSGOpacityNode *shadowEnds = nullptr;
    bool shadowEndsMade = false;
};

// A piece of the layer's picture and where it is drawn, in the bounds' pixels.
struct Piece
{
    QRectF from;
    QRectF to;
};

// The hilt's soft shadow is cut with the picture at the blade's mouth. While
// the blade is in, this is its end past the mouth: it fades out along the
// blade's way as it does to the hilt's two sides. `place` is in the bounds'
// pixels; no picture where the hilt casts no shadow.
struct ShadowEnd
{
    QImage picture;
    QRectF place;
};

ShadowEnd shadowEndOf(const QImage &source, const QRectF &whole, const QVariantMap &blade, QPointF corner)
{
    const auto number = [&blade](const char *name) { return blade.value(QLatin1String(name)).toDouble(); };
    const QPointF way(number("dx"), number("dy"));
    const bool down = std::abs(way.y()) > std::abs(way.x());
    const bool forward = (down ? way.y() : way.x()) > 0;
    const int along = down ? source.height() : source.width();
    const int across = down ? source.width() : source.height();
    const qreal scale = along / std::max(qreal(1), down ? whole.height() : whole.width());
    const qreal mouth = ((down ? number("y") - corner.y() - whole.y() : number("x") - corner.x() - whole.x())) * scale;
    // Just inside the mouth, past the smoothed edge of the hilt's end.
    const int inside = qRound(mouth) + (forward ? -3 : 2);
    if (inside < 0 || inside >= along || across < 8) return {};
    const auto alphaAt = [&](int at) {
        return at < 0 || at >= across ? 0
            : qAlpha(down ? source.pixel(at, inside) : source.pixel(inside, at));
    };
    int first = 0, last = across - 1;
    while (first < across && alphaAt(first) < 216) ++first;
    while (last > first && alphaAt(last) < 216) --last;
    // The shadow's strength at the hilt's two sides, past their own edges.
    first -= 2;
    last += 2;
    const int above = alphaAt(first), below = alphaAt(last);
    if (first >= last || above + below < 6) return {};
    const auto side = [&](int away) { return (alphaAt(first - away) + alphaAt(last + away)) / qreal(above + below); };
    int reach = 1;
    while (reach < across && side(reach) > 0.01) ++reach;

    QImage end(down ? across : reach, down ? reach : across, QImage::Format_ARGB32_Premultiplied);
    end.fill(Qt::transparent);
    for (int at = 0; at < across; ++at)
    {
        const qreal strength = at <= first || at >= last ? alphaAt(at)
            : above + (below - above) * (at - first) / qreal(last - first);
        for (int away = 0; away < reach; ++away)
        {
            const int step = forward ? away : reach - 1 - away;
            end.setPixel(down ? at : step, down ? step : at, qRgba(0, 0, 0, qRound(strength * side(away))));
        }
    }
    const qreal start = mouth / scale - (forward ? 0 : reach / scale);
    return {end, down ? QRectF(whole.x(), whole.y() + start, whole.width(), reach / scale)
                      : QRectF(whole.x() + start, whole.y(), reach / scale, whole.height())};
}

// The picture (`whole`, its place in the bounds) in pieces: the hilt with all
// that is not a blade, then each blade slid back into it by what is not out.
QList<Piece> piecesOf(const QRectF &whole, const QVariantList &blades, QPointF corner, qreal out)
{
    QRectF hilt = whole;
    QList<Piece> pieces;
    for (const QVariant &each : blades)
    {
        const QVariantMap blade = each.toMap();
        const auto number = [&blade](const char *name) { return blade.value(QLatin1String(name)).toDouble(); };
        const QPointF mouth = QPointF(number("x"), number("y")) - corner;
        const QPointF way(number("dx"), number("dy"));
        const qreal back = number("length") * (1 - out);
        const bool down = std::abs(way.y()) > std::abs(way.x());
        // Past the mouth lies the blade; past what is still inside, its part
        // that shows.
        QRectF shown = whole;
        if (down && way.y() > 0)
        {
            hilt.setBottom(std::clamp(mouth.y(), hilt.top(), hilt.bottom()));
            shown.setTop(std::max(shown.top(), mouth.y() + back));
        }
        else if (down)
        {
            hilt.setTop(std::clamp(mouth.y(), hilt.top(), hilt.bottom()));
            shown.setBottom(std::min(shown.bottom(), mouth.y() - back));
        }
        else if (way.x() > 0)
        {
            hilt.setRight(std::clamp(mouth.x(), hilt.left(), hilt.right()));
            shown.setLeft(std::max(shown.left(), mouth.x() + back));
        }
        else
        {
            hilt.setLeft(std::clamp(mouth.x(), hilt.left(), hilt.right()));
            shown.setRight(std::min(shown.right(), mouth.x() - back));
        }
        if (shown.width() > 0 && shown.height() > 0) pieces.append({shown, shown.translated(-way * back)});
    }
    pieces.prepend({hilt, hilt});
    return pieces;
}

// The same picture with its hilt moved by `slide` along the panel: each blade
// from the hilt's mouth to where it always ends. Its last part, with the
// round tip, keeps its shape; the even part before it is drawn as long as the
// blade now is.
QList<Piece> slidPieces(const QRectF &whole, const QVariantList &blades, QPointF corner, qreal slide)
{
    const QList<Piece> made = piecesOf(whole, blades, corner, 1);
    const QVariantMap first = blades.first().toMap();
    const bool down = std::abs(first.value(QLatin1String("dy")).toDouble())
        > std::abs(first.value(QLatin1String("dx")).toDouble());
    // The part of `piece` from `start` to `end` along the panel.
    const auto part = [down](QRectF piece, qreal start, qreal end) {
        if (down)
        {
            piece.setTop(start);
            piece.setBottom(end);
        }
        else
        {
            piece.setLeft(start);
            piece.setRight(end);
        }
        return piece;
    };
    const QRectF &hilt = made.first().from;
    QList<Piece> pieces{{hilt, hilt.translated(down ? 0 : slide, down ? slide : 0)}};
    const qreal middle = down ? hilt.center().y() : hilt.center().x();
    for (qsizetype index = 1; index < made.size(); ++index)
    {
        const QRectF &blade = made.at(index).from;
        const qreal start = down ? blade.top() : blade.left(), end = down ? blade.bottom() : blade.right();
        const bool forward = (start + end) / 2 > middle;
        const qreal length = end - start, now = length + (forward ? -slide : slide);
        if (now <= 0) continue;
        const qreal tip = std::min({now, length / 2, (down ? blade.width() : blade.height()) * 2});
        if (forward)
        {
            pieces.append({part(blade, end - tip, end), part(blade, end - tip, end)});
            if (now > tip) pieces.append({part(blade, start, end - tip), part(blade, end - now, end - tip)});
        }
        else
        {
            pieces.append({part(blade, start, start + tip), part(blade, start, start + tip)});
            if (now > tip) pieces.append({part(blade, start + tip, end), part(blade, start + tip, start + now)});
        }
    }
    return pieces;
}

} // namespace

DecorationLayer::DecorationLayer(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
}

void DecorationLayer::setBaker(DecorationBaker *baker)
{
    if (m_baker == baker) return;
    if (m_baker) disconnect(m_baker, nullptr, this, nullptr);
    m_baker = baker;
    if (m_baker) connect(m_baker, &DecorationBaker::baked, this, &DecorationLayer::pictureMade);
    emit bakerChanged();
    pictureMade();
}

void DecorationLayer::setPicture(const QString &picture)
{
    if (m_picture == picture) return;
    m_picture = picture;
    emit pictureChanged();
    pictureMade();
}

void DecorationLayer::setFrame(int frame)
{
    if (m_frame == frame) return;
    m_frame = frame;
    emit frameChanged();
    refresh();
}

void DecorationLayer::setBladesOut(qreal share)
{
    share = std::clamp(share, qreal(0), qreal(1));
    if (qFuzzyCompare(m_bladesOut + 1, share + 1)) return;
    m_bladesOut = share;
    emit bladesOutChanged();
    update();
}

void DecorationLayer::setHiltSlide(qreal slide)
{
    if (qFuzzyCompare(m_hiltSlide + 1, slide + 1)) return;
    m_hiltSlide = slide;
    emit hiltSlideChanged();
    update();
}

void DecorationLayer::pictureMade()
{
    m_hiltChanged = true;
    refresh();
}

void DecorationLayer::refresh()
{
    m_image = m_baker ? m_baker->layerImage(m_picture, m_frame) : QImage();
    m_rect = m_baker ? m_baker->layerRect(m_picture, m_frame) : QRectF();
    m_keys = m_baker ? m_baker->layerKeys(m_picture) : QList<qint64>();
    const bool present = !m_image.isNull();
    if (present != m_present)
    {
        m_present = present;
        emit presentChanged();
    }
    update();
}

// The light a blade gives out as it comes takes the place of these ends.
void DecorationLayer::updateShadowEnds(QSGNode *parent, const QVariantList &blades, QPointF corner, qreal sx, qreal sy)
{
    auto *node = static_cast<LayerNode *>(parent);
    const qreal strength = m_picture == QLatin1String("base") && !blades.isEmpty()
        ? std::max(qreal(0), 1 - 4 * m_bladesOut) : 0;
    if (strength <= 0 || m_hiltChanged)
    {
        delete node->shadowEnds;
        node->shadowEnds = nullptr;
        node->shadowEndsMade = false;
        m_hiltChanged = false;
    }
    if (strength <= 0) return;
    if (!node->shadowEndsMade)
    {
        node->shadowEndsMade = true;
        for (const QVariant &blade : blades)
        {
            const ShadowEnd end = shadowEndOf(m_image, m_rect, blade.toMap(), corner);
            if (end.picture.isNull()) continue;
            if (!node->shadowEnds)
            {
                node->shadowEnds = new QSGOpacityNode();
                node->prependChildNode(node->shadowEnds);
            }
            auto *each = new QSGSimpleTextureNode();
            each->setTexture(window()->createTextureFromImage(end.picture, QQuickWindow::TextureHasAlphaChannel));
            each->setOwnsTexture(true);
            each->setFiltering(QSGTexture::Linear);
            each->setRect(QRectF(end.place.x() * sx, end.place.y() * sy, end.place.width() * sx, end.place.height() * sy));
            node->shadowEnds->appendChildNode(each);
        }
    }
    if (node->shadowEnds) node->shadowEnds->setOpacity(strength);
}

QSGNode *DecorationLayer::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<LayerNode *>(oldNode);
    if (m_image.isNull() || width() <= 0 || height() <= 0 || !window() || !m_baker)
    {
        delete node;
        return nullptr;
    }
    if (!node)
    {
        node = new LayerNode();
        node->setFiltering(QSGTexture::Linear);
    }
    QSGTexture *texture = node->textures.value(m_image.cacheKey());
    if (!texture)
    {
        texture = window()->createTextureFromImage(m_image, QQuickWindow::TextureHasAlphaChannel);
        node->textures.insert(m_image.cacheKey(), texture);
    }
    node->setTexture(texture);
    // The item covers the baker's bounds; the picture its own part of them.
    const QRectF bounds = m_baker->bounds();
    const qreal sx = bounds.width() > 0 ? width() / bounds.width() : 1;
    const qreal sy = bounds.height() > 0 ? height() / bounds.height() : 1;
    const auto shown = [sx, sy](const QRectF &part) {
        return QRectF(part.x() * sx, part.y() * sy, part.width() * sx, part.height() * sy);
    };
    const QVariantList blades = m_bladesOut < 1 ? m_baker->blades() : QVariantList();
    const QVariantList slid = blades.isEmpty() && m_hiltSlide != 0 ? m_baker->blades() : QVariantList();
    const QList<Piece> pieces = !blades.isEmpty() ? piecesOf(m_rect, blades, bounds.topLeft(), m_bladesOut)
        : slid.size() == 2 ? slidPieces(m_rect, slid, bounds.topLeft(), m_hiltSlide) : QList<Piece>{{m_rect, m_rect}};
    updateShadowEnds(node, blades, bounds.topLeft(), sx, sy);
    while (node->blades.size() >= pieces.size()) delete node->blades.takeLast();
    while (node->blades.size() < pieces.size() - 1)
    {
        // Its picture first: drawing without a graphics card looks at a node's
        // picture as the node is added.
        auto *blade = new QSGSimpleTextureNode();
        blade->setTexture(texture);
        blade->setFiltering(QSGTexture::Linear);
        node->blades.append(blade);
        node->appendChildNode(blade);
    }
    const QSizeF size = texture->textureSize();
    for (qsizetype index = 0; index < pieces.size(); ++index)
    {
        const Piece &piece = pieces.at(index);
        QSGSimpleTextureNode *each = index == 0 ? node : node->blades.at(index - 1);
        each->setTexture(texture);
        each->setRect(shown(piece.to));
        each->setSourceRect(pieces.size() == 1 || m_rect.isEmpty() ? QRectF()
            : QRectF((piece.from.x() - m_rect.x()) / m_rect.width() * size.width(),
                     (piece.from.y() - m_rect.y()) / m_rect.height() * size.height(),
                     piece.from.width() / m_rect.width() * size.width(),
                     piece.from.height() / m_rect.height() * size.height()));
    }
    // Pictures the baker no longer has (an earlier decoration's) go.
    for (auto it = node->textures.begin(); it != node->textures.end();)
    {
        if (it.value() != texture && !m_keys.contains(it.key()))
        {
            delete it.value();
            it = node->textures.erase(it);
        }
        else
        {
            ++it;
        }
    }
    return node;
}
