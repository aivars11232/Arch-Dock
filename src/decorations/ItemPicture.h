#pragma once

#include <QImage>
#include <QJSValue>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QtQml/qqmlregistration.h>

class QQuickItem;

// Takes the picture of an item as it is drawn, as QQuickItem.grabToImage does
// for QML. That one frees its answer as soon as it is given: when the item
// goes in the moment between the asking and the next frame, the answer comes
// while the drawing thread is still on its way to look at it, and the program
// crashes. Here the answer outlives that frame.
class ItemPicture : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    using QObject::QObject;

    // Asks for `item`'s picture, `size` large. `done` gets the answer
    // (`image`, `saveToFile`), for a moment, unless this object is gone by
    // then. False when no picture can be taken.
    Q_INVOKABLE bool take(QQuickItem *item, const QSize &size, const QJSValue &done);

    // How light the part `area` of a picture is, from 0 to 1, as the eye
    // sees it; -1 where it shows next to nothing.
    Q_INVOKABLE qreal lightness(const QImage &picture, const QRectF &area) const;
};
