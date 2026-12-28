#pragma once

#include <KWaylandExtras>
#include <KWindowSystem>
#include <QFuture>
#include <QJSValue>
#include <QObject>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Leave for a program to bring its window to the front (an activation token).
// The compositor gives it only to the window that was clicked, so the panel
// asks for it and hands it to Arch Dock, which opens the program.
class ClickToken : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit ClickToken(QObject *parent = nullptr) : QObject(parent) {}

    // Calls `given` with the token, or with nothing where there is none.
    Q_INVOKABLE void ask(QWindow *window, QJSValue given)
    {
        if (!window || !KWindowSystem::isPlatformWayland())
        {
            given.call({QString{}});
            return;
        }
        KWaylandExtras::xdgActivationToken(window, QString{}).then(
            this, [given](const QString &token) { given.call({token}); });
    }
};
