#pragma once

#include "DecorationLighting.h"

#include <QVector3D>
#include <QtGlobal>

#include <vector>

namespace ArchDock
{

// A decoration made solid, for a 3D scene: its upper surface rises as high
// as the decoration stands at each point and an underside closes it: flat
// `underside` below the ground, with walls dropping from the outline to it,
// or, a soft decoration's (roundSurfaceEdges), curving round with the top to
// meet it halfway all round the outline. In the scene's own pixels with y up (x right, y from the bounds' bottom up, z
// out of the decoration toward the viewer); z 0 is the decoration's ground.
// What is round all the way round (a trunk, its branches) is a tube of its
// own (DecorationTubes).
struct ReliefMesh
{
    // Per vertex: position (3), normal (3), the surface maps' texture
    // coordinate (2), 1 on the upper surface and 0 on the walls and the
    // underside, and how far round a rounded edge's curve it lies (0 on the
    // outline, 1 where the curve has ended or there is none; on a wall 1 to
    // 2, how much of it wears the maps folded round the edge, 2 all).
    static constexpr int stride = 10;
    std::vector<float> vertices;
    std::vector<quint32> indices;
    QVector3D minimum;
    QVector3D maximum;
    // The edges its outline is made of, two vertices each: the top's and the
    // underside's rim along the walls, or where a rounded solid's two halves
    // meet. (Of the mesh as it was worked out; none once it is made lighter.)
    std::vector<quint32> outline;
    // Points of the whole decoration's skin, its tubes' and its plasma's too
    // (DecorationBaker::solidPoints), picked evenly from the solid as it was
    // worked out: once it is made lighter its own points no longer lie evenly.
    std::vector<QVector3D> places;
    // The maps' pixels between two points of its grid.
    float step = 0;
};

// The solid of a decoration's surface, with at most about `maximumTriangles`
// triangles: the grid as fine as that allows, never finer than a pixel. Its
// outline is where the decoration covers half a pixel (marching squares, the
// four-corner case table of Lorensen and Cline's marching cubes in two
// dimensions, a saddle decided by its cell's middle), or, its edge rounded,
// where the curve round it begins. The maps run on over the outline and down
// the walls, further in the further down, or, `wallsTurnBack`, in to the
// walls' middle and out again to their foot.
ReliefMesh reliefMesh(const DecorationSurface &surface, float underside, int maximumTriangles = 48000,
                      bool wallsTurnBack = false);

} // namespace ArchDock
