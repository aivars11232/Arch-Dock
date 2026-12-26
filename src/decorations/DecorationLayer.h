#pragma once

#include "DecorationBaker.h"

#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

// Shows one of a DecorationBaker's pictures in one frame of its loop,
// stretched over the item, which covers the baker's bounds. Each picture
// is uploaded once and kept while the baker has it, so stepping through a
// loop or pulsing the item's opacity costs nothing; it works on the
// software renderer too.
class DecorationLayer : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(DecorationBaker *baker READ baker WRITE setBaker NOTIFY bakerChanged)
    // Which of the baker's pictures: "base", or a group of lights.
    Q_PROPERTY(QString picture READ picture WRITE setPicture NOTIFY pictureChanged)
    Q_PROPERTY(int frame READ frame WRITE setFrame NOTIFY frameChanged)
    // How much of the decoration's blades of light (DecorationBaker.blades)
    // is out of the hilt, 0 to 1: each is drawn slid back into it, so its
    // tip comes out first, and what of it is still inside is not drawn.
    Q_PROPERTY(qreal bladesOut READ bladesOut WRITE setBladesOut NOTIFY bladesOutChanged)
    // How far a hilt in the middle of two blades is drawn from where it was
    // made, along the panel in the picture's pixels: the hilt moved, one blade
    // drawn longer and the other shorter, their tips where they are.
    Q_PROPERTY(qreal hiltSlide READ hiltSlide WRITE setHiltSlide NOTIFY hiltSlideChanged)
    // The picture drawn bent, as a band something slides along: columns along
    // the panel, each { along, to, then for each of `bendRows` rows from, to },
    // where a place of the picture lies and where it is drawn, along the panel
    // and across it, in the bounds' pixels from their corner. What lies between
    // them goes along; past the first and the last it moves as they do. Two
    // that are drawn in one place leave out what is between them. Empty for a
    // picture drawn as it is; so is one drawn without a graphics card.
    Q_PROPERTY(QList<qreal> bend READ bend WRITE setBend NOTIFY bendChanged)
    Q_PROPERTY(int bendRows READ bendRows WRITE setBendRows NOTIFY bendChanged)
    // Whether that panel runs down the screen.
    Q_PROPERTY(bool bendDown READ bendDown WRITE setBendDown NOTIFY bendChanged)
    // Whether the baker has that picture in this frame.
    Q_PROPERTY(bool present READ present NOTIFY presentChanged)

public:
    explicit DecorationLayer(QQuickItem *parent = nullptr);

    DecorationBaker *baker() const { return m_baker; }
    void setBaker(DecorationBaker *baker);
    QString picture() const { return m_picture; }
    void setPicture(const QString &picture);
    int frame() const { return m_frame; }
    void setFrame(int frame);
    qreal bladesOut() const { return m_bladesOut; }
    void setBladesOut(qreal share);
    qreal hiltSlide() const { return m_hiltSlide; }
    void setHiltSlide(qreal slide);
    QList<qreal> bend() const { return m_bend; }
    void setBend(const QList<qreal> &bend);
    int bendRows() const { return m_bendRows; }
    void setBendRows(int rows);
    bool bendDown() const { return m_bendDown; }
    void setBendDown(bool down);
    bool present() const { return m_present; }
    // What of a picture lying at `place` is drawn where: x, y in the bounds'
    // pixels and u, v in the picture (0 to 1) of every knot, two columns of
    // bendRows + 2 of them for each strip between two columns of the list.
    Q_INVOKABLE QList<qreal> net(const QRectF &place) const;

signals:
    void bakerChanged();
    void pictureChanged();
    void frameChanged();
    void bladesOutChanged();
    void hiltSlideChanged();
    void bendChanged();
    void presentChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    // The picture is another one, or this one was drawn anew.
    void pictureMade();
    void refresh();
    void updateShadowEnds(QSGNode *parent, const QVariantList &blades, QPointF corner, qreal sx, qreal sy);

    QPointer<DecorationBaker> m_baker;
    QString m_picture = QStringLiteral("base");
    int m_frame = 0;
    qreal m_bladesOut = 1;
    qreal m_hiltSlide = 0;
    QList<qreal> m_bend;
    int m_bendRows = 1;
    bool m_bendDown = false;
    QImage m_image;
    QRectF m_rect;
    QList<qint64> m_keys;
    bool m_present = false;
    bool m_hiltChanged = false;
};
