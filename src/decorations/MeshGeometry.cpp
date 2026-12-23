#include "MeshGeometry.h"

#include "DecorationWorker.h"

#include <QVector3D>

#include <algorithm>

namespace
{

// The box round the points a range of corners uses and the mesh's own middle,
// as Qt's ProceduralMesh reckons it: see-through parts are drawn in the order
// of their boxes.
struct Box
{
    QVector3D minimum;
    QVector3D maximum;

    void take(const float *place)
    {
        for (int k = 0; k < 3; ++k)
        {
            minimum[k] = std::min(minimum[k], place[k]);
            maximum[k] = std::max(maximum[k], place[k]);
        }
    }
};

} // namespace

MeshGeometry::MeshGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent)
{
}

void MeshGeometry::draw(const QByteArray &points, const QByteArray &corners, bool rises, bool tangents, bool colours,
                        int parting)
{
    using Attribute = QQuick3DGeometry::Attribute;
    clear();
    const int stride = 8 + (rises ? 2 : 0) + (tangents ? 6 : 0) + (colours ? 4 : 0);
    const qsizetype pointSize = stride * qsizetype(sizeof(float));
    const qsizetype count = points.size() / pointSize, indexes = corners.size() / qsizetype(sizeof(quint32));
    const auto *numbers = reinterpret_cast<const float *>(points.constData());
    const auto *order = reinterpret_cast<const quint32 *>(corners.constData());
    // A mesh that points past its own points is not drawn.
    const bool whole = count > 0 && indexes >= 3
        && std::all_of(order, order + indexes, [count](quint32 index) { return qsizetype(index) < count; });
    if (whole)
    {
        setVertexData(points);
        setIndexData(corners);
        setStride(int(pointSize));
        setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
        int at = 0;
        const auto add = [this, &at](Attribute::Semantic semantic, int numbers) {
            addAttribute(semantic, at * int(sizeof(float)), Attribute::F32Type);
            at += numbers;
        };
        add(Attribute::PositionSemantic, 3);
        add(Attribute::NormalSemantic, 3);
        add(Attribute::TexCoord0Semantic, 2);
        if (rises) add(Attribute::TexCoord1Semantic, 2);
        if (tangents)
        {
            add(Attribute::TangentSemantic, 3);
            add(Attribute::BinormalSemantic, 3);
        }
        if (colours) add(Attribute::ColorSemantic, 4);
        addAttribute(Attribute::IndexSemantic, 0, Attribute::U32Type);
        Box box;
        for (qsizetype point = 0; point < count; ++point) box.take(numbers + point * stride);
        setBounds(box.minimum, box.maximum);
        if (parting > 0 && parting < indexes)
        {
            const auto part = [&](qsizetype from, qsizetype to) {
                Box around;
                for (qsizetype index = from; index < to; ++index) around.take(numbers + qsizetype(order[index]) * stride);
                addSubset(int(from), int(to - from), around.minimum, around.maximum);
            };
            part(0, parting);
            part(parting, indexes);
        }
    }
    update();
    ArchDock::DecorationWorker::tidyLater();
}
