#pragma once

#include <QtGlobal>

#include <vector>

namespace ArchDock
{

// The same shape and the same picture with far fewer triangles. A
// decoration's solid is worked out on a fine grid, a triangle or more for
// every pixel it covers; but a graphics card colours every triangle in blocks
// of two by two pixels, so with triangles that small it works out each pixel's
// colour several times over. Where the solid is flat, or bends evenly, one
// large triangle shows the same as a hundred small ones.
//
// Every vertex is ten floats, its place the first three. `values` holds
// weights.size() more for each vertex, which the triangles carry evenly from
// corner to corner (a normal, texture coordinates ...). No place moves by more
// than about `most`, and no value strays by more than that either, times its
// weight: a weight says how far off, in the places' own unit, a whole 1 of
// that value would look. An error is weighed against the whole of the surface
// round it, though, so an outline beside a large flat top could go astray by
// more: along the edges in `outline` (two vertices each) no place strays by
// more than an eighth of `most`. Vertices no triangle uses any more are
// dropped.
// (meshoptimizer's simplifier: Garland and Heckbert's error quadrics, "Surface
// Simplification Using Quadric Error Metrics", 1997, with the vertices' other
// values weighed in as in Hoppe's "New Quadric Metric for Simplifying Meshes
// with Appearance Attributes", 1999.)
void lighten(std::vector<float> &vertices, std::vector<quint32> &indices, const std::vector<float> &values,
             const std::vector<float> &weights, float most, const std::vector<quint32> &outline = {});

} // namespace ArchDock
