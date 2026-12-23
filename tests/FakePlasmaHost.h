// Plasma's scripting as Arch Dock's panel scripts meet it, for tests: the
// panel values a script reads or sets (edge, lengths, hiding, switched off),
// and the failures a test asks for. Shared by PlasmaPanelAdapterTest and
// PanelWindowCapabilityTest's stand-in Plasma shell.
#pragma once

#include "integration/PlasmaPanelScreenGuard.h"

#include <QList>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <optional>

namespace ArchDockTest
{
class FakePlasmaHost final
{
public:
    QMap<QString, int> values{
        {QStringLiteral("edge"), 1},
        {QStringLiteral("screen"), 0},
        {QStringLiteral("alignment"), 1},
        {QStringLiteral("offset"), 0},
        {QStringLiteral("height"), 76},
        {QStringLiteral("maximumLength"), 720},
        {QStringLiteral("minimumLength"), 720},
        {QStringLiteral("length"), 720},
        {QStringLiteral("lengthMode"), 1},
        {QStringLiteral("hiding"), 0},
        {QStringLiteral("temporaryHidden"), 0},
    };
    QSet<QString> unsupported;
    QList<std::optional<int>> forcedReplies;
    QString coerceFirstMutationProperty;
    int coercedValue = 0;
    QString failFirstMutationProperty;
    QString failRollbackProperty;
    QMap<QString, int> mutationCounts;
    QStringList scripts;
    // How many screens Plasma has: a panel on a screen beyond them (its own
    // switched off) is answered, by a script that asks first
    // (PlasmaPanelScreenGuard.h), as Plasma answers it.
    int screenCount = 8;

    // Plasma's own panel, for tests that ask (playsPlasma): what Plasma's
    // panel does to its other values when one is set, by Arch Dock's scripts
    // or by a person in Plasma's settings (the setters below, as read in
    // Plasma 6.8.4's own code), and how long it then shows the panel
    // (shown()). Off, a script's value is kept as it is.
    bool playsPlasma = false;
    // How long the panel's widgets ask it to be (the panel containment's
    // preferred length: the dock's row, its decoration room and margins),
    // whether Plasma floats the panel, and the screen's size in logical
    // pixels.
    int content = 400;
    bool floating = true;
    int screenWidth = 800;
    int screenHeight = 600;
    // The offset and lengths Plasma keeps for the panel by group
    // ("Horizontal800", "Vertical600", and "Defaults" for any), as it writes
    // them and reads them back when the panel moves to another edge.
    QMap<QString, QMap<QString, int>> stored;
    // Whether the ruler's position handle was dragged since Plasma's
    // settings were opened: the ruler then moves the panel again when the
    // alignment changes (chooseAlignment).
    bool positionDragged = false;
    // Whether Plasma's ruler is out of step with the panel, after it undid
    // the Alignment menu's Centre (chooseAlignment). Its length limits still
    // move as they do; the steps of its position handle and menu that would
    // move the panel are then not played (stepsNotFollowed).
    bool rulerOutOfStep = false;
    // The steps of Plasma's ruler and Alignment menu this stand-in did not
    // play: each leaves the panel as it was. Out of step, that is every step
    // of the position handle or the menu that would move the panel, though
    // Plasma 6.8.4's own ruler gives each a known answer. The menu's Centre
    // takes the panel to the middle at offset 0, and the other end's item to
    // offset 0 at the end it stands at, both keeping the limits, the ruler in
    // step again after either. The position handle is drawn at the ruler's
    // start, not at the panel: dragged from there, it takes the panel to
    // where a person leaves it, the limits kept, as far as the upper limit
    // holds the panel within the edge, and the ruler stays out of step, so
    // that a Centre after it moves the panel elsewhere and halves the limits
    // once more. A snap to the middle stops short there. Nor is a snap
    // played whose doubled upper limit would pass the screen's end
    // (snapToMiddle). The two tests that play Plasma's panel,
    // plasmaEditsKeepTheSpotAndLength and studioOffsetReachesPlasmaAtOnce,
    // require that there are none.
    QStringList stepsNotFollowed;

    bool vertical() const
    {
        const int edge = values.value(QStringLiteral("edge"));
        return edge == 2 || edge == 3;
    }
    // The screen's length along the panel's edge.
    int side() const { return vertical() ? screenHeight : screenWidth; }

    // How long Plasma shows the panel (PanelView::preferredSize): the whole
    // edge to fill it; to fit its content, that content and the floating
    // gap; set, the content and gap held between the two length limits, the
    // larger of which stops at the screen's end.
    int shown() const
    {
        return shownWithin(values.value(QStringLiteral("minimumLength")),
                           values.value(QStringLiteral("maximumLength")));
    }
    // How long it would show the panel were its length limits those given.
    int shownWithin(int lowest, int highest) const
    {
        const int gap = floating ? 16 : 0;
        const int length = values.value(QStringLiteral("length"));
        switch (values.value(QStringLiteral("lengthMode")))
        {
        case 2:
            return side();
        case 0:
            return std::max(values.value(QStringLiteral("height")) + gap, std::min(side(), length + gap));
        default:
        {
            const int least = std::max(10, lowest);
            const int most = std::max(least, std::min(highest, side() - values.value(QStringLiteral("offset"))));
            return std::clamp(length + gap, least, most);
        }
        }
    }

    // Plasma's setters, as PanelView has them. A limit pushes the other
    // when they would cross; both are kept for the panel's orientation and
    // for any. A test sets a limit as a person's drag of its handle in
    // Plasma's ruler would, but any value: on a centred panel the handle
    // moves its limit two pixels for each pixel dragged, so a value an odd
    // number of pixels from where the drag began is set there though no
    // drag at that point gives it. Plasma holds it all the same.
    void setMaximumLength(int length)
    {
        if (length == values.value(QStringLiteral("maximumLength")))
        {
            return;
        }
        if (values.value(QStringLiteral("minimumLength")) > length)
        {
            setMinimumLength(length);
        }
        keep(QStringLiteral("maxLength"), length);
        values.insert(QStringLiteral("maximumLength"), length);
    }
    void setMinimumLength(int length)
    {
        if (length == values.value(QStringLiteral("minimumLength")))
        {
            return;
        }
        if (values.value(QStringLiteral("maximumLength")) < length)
        {
            setMaximumLength(length);
        }
        keep(QStringLiteral("minLength"), length);
        values.insert(QStringLiteral("minimumLength"), length);
    }
    // An offset that would take the longest length past the screen's end
    // sets that length to the room past the offset it replaces, as
    // PanelView::setOffset does: shorter where it already passed the end
    // (as the ruler's doubling can leave it), longer where it still fitted.
    void setOffset(int offset)
    {
        const int old = values.value(QStringLiteral("offset"));
        if (offset == old)
        {
            return;
        }
        if (offset + values.value(QStringLiteral("maximumLength")) > side())
        {
            setMaximumLength(side() - old);
        }
        values.insert(QStringLiteral("offset"), offset);
        keep(QStringLiteral("offset"), offset);
    }
    void setAlignment(int alignment) { values.insert(QStringLiteral("alignment"), alignment); }
    void setLengthMode(int mode) { values.insert(QStringLiteral("lengthMode"), mode); }
    // Moved to another edge: Plasma reads the panel's offset and lengths
    // back for the new orientation (PanelView::restore()).
    void setLocation(int edge)
    {
        if (edge == values.value(QStringLiteral("edge")))
        {
            return;
        }
        values.insert(QStringLiteral("edge"), edge);
        restore();
    }
    // PanelView::restore(): a centred panel's offset is 0, any other's at
    // least 0; the lengths are what was kept, else the whole edge, held
    // between 10 and the room past the offset.
    void restore()
    {
        const int kept = keptValue(QStringLiteral("offset"), values.value(QStringLiteral("offset")));
        const int offset = values.value(QStringLiteral("alignment")) == 1 ? 0 : std::max(0, kept);
        values.insert(QStringLiteral("offset"), offset);
        const int most = side() - offset;
        values.insert(QStringLiteral("maximumLength"),
                      std::max(10, std::min(most, keptValue(QStringLiteral("maxLength"), side()))));
        values.insert(QStringLiteral("minimumLength"),
                      std::max(10, std::min(most, keptValue(QStringLiteral("minLength"), side()))));
    }
    // Plasma's edit mode opened or closed: Plasma's binding sets the panel's
    // length to its widgets' length again, with Plasma's configure button
    // (30 px) while edit mode is open.
    void setEditMode(bool open)
    {
        values.insert(QStringLiteral("length"), content + (open ? 30 : 0));
        if (open)
        {
            positionDragged = false;
            rulerOutOfStep = false;
        }
    }
    // Plasma's ruler moves both length limits halfway towards the length it
    // shows the panel at. Plasma works the half out in JavaScript and Qt
    // drops the fraction as it stores the limit (433.5 becomes 433, 523.5
    // becomes 523).
    void halveLengthRoom()
    {
        const int length = shown();
        const int least = values.value(QStringLiteral("minimumLength"));
        const int most = values.value(QStringLiteral("maximumLength"));
        setMinimumLength(static_cast<int>(least - (least - length) / 2.0));
        setMaximumLength(static_cast<int>(most - (most - length) / 2.0));
    }
    // Plasma's ruler, in its settings: the position handle dragged towards
    // one end (Plasma's alignment 0 or 2) to `offset` from it; leaving the
    // middle, the room between the length limits and the panel is halved.
    // Any offset is taken, also one no person can drag to: Plasma's ruler
    // centres a panel whose middle comes less than 5 px from the screen's
    // middle and names one whose middle is further past it from the other
    // end, so a long panel never reaches a large offset from the start that
    // way, though Plasma holds it there when a script sets it. Out of step
    // (rulerOutOfStep), only a drag to where the panel already is is
    // played, changing nothing; what Plasma does with any other is told at
    // stepsNotFollowed.
    void dragPositionHandle(int alignment, int offset)
    {
        if (rulerOutOfStep)
        {
            if (alignment != values.value(QStringLiteral("alignment"))
                || offset != values.value(QStringLiteral("offset")))
            {
                stepsNotFollowed.append(QStringLiteral("a drag while the ruler is out of step"));
            }
            return;
        }
        positionDragged = true;
        if (values.value(QStringLiteral("alignment")) == 1)
        {
            halveLengthRoom();
        }
        setAlignment(alignment);
        setOffset(offset);
    }
    // The position handle dragged to the middle: the panel centred, its
    // offset 0, the room between the length limits and the panel doubled
    // (a lower limit under the panel's length goes below zero). Not
    // followed where the doubled upper limit would pass the screen's end:
    // there Plasma's position handle stops short of the middle, as the
    // upper limit holds a panel at one end, or Plasma brings that limit in
    // to the room past where the panel stood just before it reached the
    // middle, which depends on how the handle was dragged. Nor out of step
    // (rulerOutOfStep), where the handle stops short of the middle as well.
    void snapToMiddle()
    {
        if (rulerOutOfStep)
        {
            stepsNotFollowed.append(QStringLiteral("a snap to the middle while the ruler is out of step"));
            return;
        }
        if (values.value(QStringLiteral("alignment")) != 1
            && 2 * values.value(QStringLiteral("maximumLength")) - shown() > side())
        {
            stepsNotFollowed.append(QStringLiteral("a snap to the middle past the screen's end"));
            return;
        }
        positionDragged = true;
        if (values.value(QStringLiteral("alignment")) != 1)
        {
            const int length = shown();
            setAlignment(1);
            setMinimumLength(2 * values.value(QStringLiteral("minimumLength")) - length);
            setMaximumLength(2 * values.value(QStringLiteral("maximumLength")) - length);
        }
        setOffset(0);
    }
    // Plasma's Alignment menu. It sets the panel's alignment alone, which
    // Plasma does not do for the alignment the panel already has. Once the
    // position handle was dragged in these settings, Plasma's ruler moves
    // the panel as well, as Plasma 6.8.4's own ruler was seen to: Centre for
    // a panel at one end moves both length limits halfway towards the panel
    // again, as leaving the middle does, and leaves the panel where it was,
    // the ruler then out of step with it; Start or End for a centred panel
    // both take it to the end, offset 0; the other end takes it there,
    // offset 0. The limits are kept but where said.
    void chooseAlignment(int alignment)
    {
        const int was = values.value(QStringLiteral("alignment"));
        if (alignment == was)
        {
            return;
        }
        if (rulerOutOfStep)
        {
            stepsNotFollowed.append(QStringLiteral("the Alignment menu while the ruler is out of step"));
            return;
        }
        if (!positionDragged)
        {
            setAlignment(alignment);
            return;
        }
        if (alignment == 1)
        {
            halveLengthRoom();
            rulerOutOfStep = true;
            return;
        }
        setAlignment(was == 1 ? 2 : alignment);
        setOffset(0);
    }

    std::optional<int> execute(const QString &script)
    {
        scripts.append(script);
        if (!forcedReplies.isEmpty())
        {
            return forcedReplies.takeFirst();
        }
        if (script.contains(ArchDock::plasmaPanelScreenGone()) &&
            !(screenCount > std::max(values.value(QStringLiteral("screen")), 0)))
        {
            return ArchDock::kPlasmaPanelScreenUnavailable;
        }
        // A move asks whether the screen it goes to is there.
        static const QRegularExpression target(
            QStringLiteral("screenCount > Math\\.max\\(Number\\((-?\\d+)\\), 0\\)"));
        const QRegularExpressionMatch moveTo = target.match(script);
        if (moveTo.hasMatch() && !(screenCount > std::max(moveTo.captured(1).toInt(), 0)))
        {
            return ArchDock::kPlasmaPanelScreenUnavailable;
        }

        if (script.contains(QStringLiteral("var actualHiding")) &&
            script.contains(QStringLiteral("var temporaryCode")))
        {
            return executeVisibilityState(script);
        }

        // How long Plasma shows the panel: the only script that asks
        // Plasma for the screen's size. Asked with two length limits of
        // Arch Dock's own, how long it would with those.
        if (script.contains(QStringLiteral("screenGeometry(")))
        {
            if (unsupported.contains(QStringLiteral("shownLength")))
            {
                return -1002;
            }
            static const QRegularExpression given(
                QStringLiteral("var lowest = (-?\\d+);var highest = (-?\\d+);"));
            const QRegularExpressionMatch limits = given.match(script);
            return limits.hasMatch() ? shownWithin(limits.captured(1).toInt(), limits.captured(2).toInt())
                                     : shown();
        }

        const QString property = propertyForScript(script);
        if (property.isEmpty())
        {
            return -1003;
        }
        if (unsupported.contains(property))
        {
            return -1002;
        }

        // A thickness given only to a thinner panel, or asked for as such:
        // a thicker one stays and answers as asked.
        static const QRegularExpression atLeast(QStringLiteral("return Math\\.min\\(actual, (\\d+)\\);"));
        if (const QRegularExpressionMatch least = atLeast.match(script); least.hasMatch())
        {
            const int asked = least.captured(1).toInt();
            if (script.contains(QStringLiteral("{ panel.height = %1; }").arg(asked)) && values.value(property) < asked)
            {
                set(property, asked);
            }
            return std::min(values.value(property), asked);
        }

        const std::optional<int> mutation = mutationValue(script, property);
        if (mutation.has_value())
        {
            const int mutationCount = ++mutationCounts[property];
            set(property, property == coerceFirstMutationProperty && mutationCount == 1
                ? coercedValue
                : *mutation);
            if (property == failFirstMutationProperty && mutationCount == 1)
            {
                return -1003;
            }
            if (property == failRollbackProperty && mutationCount > 1)
            {
                return -1003;
            }
        }
        // Plasma's QML layout may overwrite content length while custom bounds
        // continue to determine the actual fixed panel surface.
        if (property == QStringLiteral("length") &&
            script.contains(QStringLiteral("actual = Number(panel.minimumLength)")) &&
            values.value(QStringLiteral("lengthMode")) == 1 &&
            values.value(QStringLiteral("minimumLength")) ==
                values.value(QStringLiteral("maximumLength")))
        {
            return values.value(QStringLiteral("minimumLength"));
        }
        return values.value(property);
    }

private:
    // A value a script sets: through Plasma's setter where Plasma is played.
    void set(const QString &property, int value)
    {
        if (!playsPlasma)
        {
            values[property] = value;
        }
        else if (property == QLatin1String("edge"))
        {
            setLocation(value);
        }
        else if (property == QLatin1String("offset"))
        {
            setOffset(value);
        }
        else if (property == QLatin1String("minimumLength"))
        {
            setMinimumLength(value);
        }
        else if (property == QLatin1String("maximumLength"))
        {
            setMaximumLength(value);
        }
        else
        {
            values[property] = value;
        }
    }

    QString group() const
    {
        return vertical() ? QStringLiteral("Vertical%1").arg(screenHeight)
                          : QStringLiteral("Horizontal%1").arg(screenWidth);
    }
    void keep(const QString &key, int value)
    {
        stored[group()].insert(key, value);
        stored[QStringLiteral("Defaults")].insert(key, value);
    }
    int keptValue(const QString &key, int fallback) const
    {
        return stored.value(group()).value(
            key, stored.value(QStringLiteral("Defaults")).value(key, fallback));
    }

    std::optional<int> executeVisibilityState(const QString &script)
    {
        if (unsupported.contains(QStringLiteral("hiding")) ||
            unsupported.contains(QStringLiteral("temporaryHidden")))
        {
            return -1002;
        }

        const auto mutate = [this](const QString &property, int requestedValue)
            -> std::optional<int>
        {
            const int mutationCount = ++mutationCounts[property];
            values[property] = property == coerceFirstMutationProperty && mutationCount == 1
                ? coercedValue
                : requestedValue;
            if (property == failFirstMutationProperty && mutationCount == 1)
            {
                return -1003;
            }
            if (property == failRollbackProperty && mutationCount > 1)
            {
                return -1003;
            }
            return std::nullopt;
        };

        const QRegularExpression temporaryExpression(
            QStringLiteral("panel\\.writeConfig\\('temporaryHidden', '([01])'\\);"));
        const QRegularExpressionMatch temporaryMatch = temporaryExpression.match(script);
        if (temporaryMatch.hasMatch())
        {
            const std::optional<int> failure = mutate(
                QStringLiteral("temporaryHidden"), temporaryMatch.captured(1).toInt());
            if (failure.has_value())
            {
                return failure;
            }
        }

        const QRegularExpression hidingExpression(
            QStringLiteral("panel\\.hiding = '([^']+)';"));
        const QRegularExpressionMatch hidingMatch = hidingExpression.match(script);
        if (hidingMatch.hasMatch())
        {
            const QMap<QString, int> hidingValues{
                {QStringLiteral("none"), 0},
                {QStringLiteral("autohide"), 1},
                {QStringLiteral("dodgewindows"), 2},
                {QStringLiteral("windowsgobelow"), 3},
            };
            if (!hidingValues.contains(hidingMatch.captured(1)))
            {
                return -1004;
            }
            const std::optional<int> failure = mutate(
                QStringLiteral("hiding"), hidingValues.value(hidingMatch.captured(1)));
            if (failure.has_value())
            {
                return failure;
            }
        }

        // Plasma's panel.hiding names Windows go below "none"; only a script
        // that reads Plasma's stored panel settings tells it apart.
        const int hiding = values.value(QStringLiteral("hiding"));
        const bool readsStored = script.contains(QStringLiteral("readEntry('panelVisibility')"));
        return (hiding == 3 && !readsStored ? 0 : hiding) * 2 +
            values.value(QStringLiteral("temporaryHidden"));
    }

    static QString propertyForScript(const QString &script)
    {
        // Each field's script asks first whether its property exists; the
        // screen check before it names panel.screen in every script.
        static const QRegularExpression asked(
            QStringLiteral("typeof panel\\.([A-Za-z]+) === 'undefined'"));
        const QRegularExpressionMatch match = asked.match(script);
        if (match.hasMatch())
        {
            return match.captured(1) == QLatin1String("location") ? QStringLiteral("edge")
                                                                 : match.captured(1);
        }
        if (script.contains(QStringLiteral("var actual = Number(panel.length);")))
        {
            return QStringLiteral("length");
        }
        if (script.contains(QStringLiteral("panel.maximumLength")))
        {
            return QStringLiteral("maximumLength");
        }
        if (script.contains(QStringLiteral("panel.minimumLength")))
        {
            return QStringLiteral("minimumLength");
        }
        if (script.contains(QStringLiteral("panel.lengthMode")))
        {
            return QStringLiteral("lengthMode");
        }
        if (script.contains(QStringLiteral("panel.length")))
        {
            return QStringLiteral("length");
        }
        if (script.contains(QStringLiteral("panel.location")))
        {
            return QStringLiteral("edge");
        }
        if (script.contains(QStringLiteral("panel.screen")))
        {
            return QStringLiteral("screen");
        }
        if (script.contains(QStringLiteral("panel.alignment")))
        {
            return QStringLiteral("alignment");
        }
        if (script.contains(QStringLiteral("panel.offset")))
        {
            return QStringLiteral("offset");
        }
        if (script.contains(QStringLiteral("panel.height")))
        {
            return QStringLiteral("height");
        }
        return {};
    }

    static std::optional<int> stringMutationValue(const QString &script,
                                                  const QString &property,
                                                  const QMap<QString, int> &mapping)
    {
        const QRegularExpression expression(
            QStringLiteral("panel\\.%1 = '([^']+)';").arg(property));
        const QRegularExpressionMatch match = expression.match(script);
        if (!match.hasMatch() || !mapping.contains(match.captured(1)))
        {
            return std::nullopt;
        }
        return mapping.value(match.captured(1));
    }

    static std::optional<int> mutationValue(const QString &script,
                                            const QString &property)
    {
        if (property == QLatin1String("edge"))
        {
            return stringMutationValue(
                script,
                QStringLiteral("location"),
                {{QStringLiteral("top"), 0},
                 {QStringLiteral("bottom"), 1},
                 {QStringLiteral("left"), 2},
                 {QStringLiteral("right"), 3}});
        }
        if (property == QLatin1String("alignment"))
        {
            return stringMutationValue(
                script,
                QStringLiteral("alignment"),
                {{QStringLiteral("left"), 0},
                 {QStringLiteral("center"), 1},
                 {QStringLiteral("right"), 2}});
        }
        if (property == QLatin1String("lengthMode"))
        {
            return stringMutationValue(
                script,
                QStringLiteral("lengthMode"),
                {{QStringLiteral("fit"), 0},
                 {QStringLiteral("custom"), 1},
                 {QStringLiteral("fill"), 2}});
        }

        const QRegularExpression expression(
            QStringLiteral("panel\\.%1 = (-?\\d+);").arg(property));
        const QRegularExpressionMatch match = expression.match(script);
        if (!match.hasMatch())
        {
            return std::nullopt;
        }
        return match.captured(1).toInt();
    }
};
}
