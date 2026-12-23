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
};

// A piece of the layer's picture and how far it is drawn from its place, in
// the bounds' pixels.
struct Piece
{
    QRectF from;
    QPointF moved;
};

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
        if (shown.width() > 0 && shown.height() > 0) pieces.append({shown, -way * back});
    }
    pieces.prepend({hilt, {}});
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
    if (m_baker) connect(m_baker, &DecorationBaker::baked, this, &DecorationLayer::refresh);
    emit bakerChanged();
    refresh();
}

void DecorationLayer::setPicture(const QString &picture)
{
    if (m_picture == picture) return;
    m_picture = picture;
    emit pictureChanged();
    refresh();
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
    const QList<Piece> pieces = blades.isEmpty() ? QList<Piece>{{m_rect, {}}}
                                                 : piecesOf(m_rect, blades, bounds.topLeft(), m_bladesOut);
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
        each->setRect(shown(piece.from.translated(piece.moved)));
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
