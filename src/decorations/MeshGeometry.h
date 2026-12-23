#pragma once

#include <QByteArray>
#include <QtQml/qqmlregistration.h>
#include <QtQuick3D/qquick3dgeometry.h>

// A mesh worked out in QML (a theme's own, a platform, a stand, a bubble) as
// Qt Quick 3D geometry, taken as two packed lists of numbers (MeshShape.qml):
// handed over as lists of vectors, Qt's own ProceduralMesh, every point cost
// the panel's thread several objects.
class MeshGeometry : public QQuick3DGeometry
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit MeshGeometry(QQuick3DObject *parent = nullptr);

    // The mesh to draw: `points` as 32-bit floats, each point its place (3),
    // its normal (3) and its texture's place (2), and as told, one after
    // the other, how far it rises (2), its tangent and binormal (3 and 3)
    // and its colour (4); `corners` as 32-bit indexes, three for each
    // triangle. With `parting` the mesh is two parts, each drawn in a
    // material of its own: the triangles before that index and those from
    // it on. Empty lists draw nothing.
    Q_INVOKABLE void draw(const QByteArray &points, const QByteArray &corners, bool rises, bool tangents, bool colours,
                          int parting);
};
