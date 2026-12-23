#pragma once

#include "IconObject.h"

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include <memory>

// What the 3D scenes draw an icon's solid from (IconModelGeometry): the
// icon made into an object (IconModel), or the solid cut from its picture
// (IconCutSolid).
class IconSolidSource : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    using QObject::QObject;

    // The solid as the scene draws it, or none yet.
    virtual std::shared_ptr<const ArchDock::IconObjectMesh> mesh() const = 0;
    // Whether each point has a colour of its own; otherwise the solid wears
    // the icon's picture.
    virtual bool coloured() const = 0;

signals:
    // There is another solid, or none any more.
    void modelled();
};
