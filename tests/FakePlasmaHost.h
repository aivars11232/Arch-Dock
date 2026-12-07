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

        const QString property = propertyForScript(script);
        if (property.isEmpty())
        {
            return -1003;
        }
        if (unsupported.contains(property))
        {
            return -1002;
        }

        const std::optional<int> mutation = mutationValue(script, property);
        if (mutation.has_value())
        {
            const int mutationCount = ++mutationCounts[property];
            values[property] = property == coerceFirstMutationProperty && mutationCount == 1
                ? coercedValue
                : *mutation;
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

        return values.value(QStringLiteral("hiding")) * 2 +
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
