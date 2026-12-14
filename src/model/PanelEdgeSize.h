// SPDX-License-Identifier: GPL-3.0-or-later
// How a panel's width and height turn when it moves between a top or
// bottom edge and a side edge. Along a top or bottom edge a panel's width
// is its length and its height its thickness; along a side edge the other
// way round, as PanelWindow::normalizedNativePanelPlacement reads them. And
// which of Plasma's three length choices a panel has (panelLengthChoice).
// Header only: Panel Studio's settings transaction, the native placement
// draft, preset trials and the old settings' bottom panel share it; Panel
// Studio's own draft follows the same rule (SettingsEditorModel.js).
#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

namespace ArchDock
{
// Whether an edge name is a side edge, or a top or bottom one ("free" is
// neither).
inline bool isSideEdge(const QString &edge)
{
    const QString name = edge.trimmed().toLower();
    return name == QLatin1String("left") || name == QLatin1String("right");
}
inline bool isTopOrBottomEdge(const QString &edge)
{
    const QString name = edge.trimmed().toLower();
    return name == QLatin1String("top") || name == QLatin1String("bottom");
}

// Whether a move from one edge to another turns a panel across: from a top
// or bottom edge to a side edge, or back. A free panel has no edge to turn.
inline bool edgeTurnsAcross(const QString &from, const QString &to)
{
    return (isSideEdge(from) && isTopOrBottomEdge(to)) || (isTopOrBottomEdge(from) && isSideEdge(to));
}

// A record whose sizes were never turned: moved across before this rule, it
// is thicker than it is long and over 256 px thick (a left panel 720 thick
// and 76 long). Its width and height already fit the other kind of edge.
// Plasma's own settings can make a panel that thick on purpose (up to half
// the screen's width on a side edge), so sizes read from Plasma are never
// taken for such a record (keepThicknessAcrossEdges).
inline bool sizesNeverTurned(const QVariantMap &record)
{
    const bool side = isSideEdge(record.value(QStringLiteral("edge")).toString());
    const int thickness = record.value(side ? QStringLiteral("width") : QStringLiteral("height")).toInt();
    const int length = record.value(side ? QStringLiteral("height") : QStringLiteral("width")).toInt();
    return thickness > 256 && thickness > length;
}

// A panel turned across keeps its thickness and length, as Plasma's own
// panel does: its width and height trade places. `before` holds the edge,
// width and height the sizes were set for (the saved panel, or a preset);
// `change` the values to apply, all of them (Panel Studio sends its whole
// draft) or only those that change. A size left out, or sent as it was, is
// carried over. A change that sets a size to another value than before
// keeps it; one that gives both sizes and sets either anew keeps both, as
// a sender that turned its own draft (Panel Studio) means them. (A size set
// to exactly its own old value while the other is left out reads as sent
// as it was.) With `sizesForNewEdge` the sizes the change gives are already
// for the edge it goes to, as Arch Dock reads them from Plasma's own
// settings: each size given stays as given, even one that happens to equal
// a size as it was (a thickness as large as the old length), and only one
// left out is carried over, also for a panel that looks as if its sizes
// were never turned. Otherwise sizes never turned, from before this rule,
// are left as they are, so moving such a panel back puts it right. Returns
// the keys carried over: none when the change does not turn the panel
// across.
inline QStringList keepThicknessAcrossEdges(const QVariantMap &before, QVariantMap *change,
                                            bool sizesForNewEdge = false)
{
    const QString width = QStringLiteral("width");
    const QString height = QStringLiteral("height");
    if (!change || !change->contains(QStringLiteral("edge")) || !before.contains(width)
        || !before.contains(height)
        || !edgeTurnsAcross(before.value(QStringLiteral("edge")).toString(),
                            change->value(QStringLiteral("edge")).toString())
        || (!sizesForNewEdge && sizesNeverTurned(before)))
        return {};
    const auto setAnew = [&before, change, sizesForNewEdge](const QString &key) {
        return change->contains(key)
            && (sizesForNewEdge || change->value(key).toInt() != before.value(key).toInt());
    };
    bool widthSet = setAnew(width);
    bool heightSet = setAnew(height);
    if (change->contains(width) && change->contains(height) && (widthSet || heightSet))
        widthSet = heightSet = true;
    QStringList carried;
    if (!widthSet)
    {
        change->insert(width, before.value(height));
        carried.append(width);
    }
    if (!heightSet)
    {
        change->insert(height, before.value(width));
        carried.append(height);
    }
    return carried;
}

// How long an edge panel is along its edge, as Panel Studio's Length offers
// it under Plasma's own names: "fit" (Fit content, as long as what it holds),
// "fill" (Fill, the whole edge) or "fixed" (Custom, a length of its own). A
// record keeps the choice in lengthMode, with its Fit content switch
// (dynamic) in step; the switch decides fitting, so a record saved before
// the choice was kept has the one its switch gives it.
inline QString panelLengthChoice(bool fitsContent, const QString &lengthMode)
{
    if (fitsContent)
        return QStringLiteral("fit");
    return lengthMode.trimmed().toLower() == QLatin1String("fill") ? QStringLiteral("fill")
                                                                    : QStringLiteral("fixed");
}
inline QString panelLengthChoice(const QVariantMap &record)
{
    return panelLengthChoice(record.value(QStringLiteral("dynamic")).toBool(),
                             record.value(QStringLiteral("lengthMode")).toString());
}
}
