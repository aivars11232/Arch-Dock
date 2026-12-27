// SPDX-License-Identifier: GPL-3.0-or-later
// The bell of Arch Dock's own bars. It has the name of Plasma's Notifications
// widget and lies in a folder only the bars' program looks in, before
// Plasma's: the tray and the bars take it where they would take Plasma's.
#include "BellChoice.h"

#include <KPluginFactory>
#include <KPluginMetaData>
#include <Plasma/Applet>

#include <QCoreApplication>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>

using ArchDock::Bars::BellChoice;

class BellApplet final : public Plasma::Applet
{
    Q_OBJECT

public:
    using Plasma::Applet::Applet;

    // What listens to Plasma's desktop, made of the component of BellSource
    // and one for as long as the program runs: Plasma's goes on listening
    // after it is gone and falls over the next notification, and the widgets'
    // engine goes with the last widget.
    Q_INVOKABLE QObject *listener(QQmlComponent *component) const
    {
        static QPointer<QObject> made;
        if (!made && component)
        {
            made = component->create();
            if (made)
                made->setParent(QCoreApplication::instance());
        }
        if (made)
            QQmlEngine::setObjectOwnership(made, QQmlEngine::CppOwnership);
        return made;
    }
};

class BellFactory final : public KPluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID KPluginFactory_iid FILE "metadata.json")
    Q_INTERFACES(KPluginFactory)

public:
    BellFactory() { registerPlugin<BellApplet>(); }

protected:
    QObject *create(const char *iface, QWidget *parentWidget, QObject *parent, const QVariantList &args) override
    {
        if (BellChoice::self().bell() == BellChoice::Bell::Plasma)
            if (KPluginFactory *plasmas = plasmaFactory())
                if (auto *applet = plasmas->create<Plasma::Applet>(parentWidget, parent, args))
                    return applet;
        return KPluginFactory::create(iface, parentWidget, parent, args);
    }

private:
    // Plasma's own widget of the same name, in the next folder that has it.
    static KPluginFactory *plasmaFactory()
    {
        const QString file = QStringLiteral("/plasma/applets/org.kde.plasma.notifications.so");
        const QStringList folders = QCoreApplication::libraryPaths();
        for (const QString &folder : folders)
        {
            const KPluginMetaData found(folder + file);
            if (found.isValid() && found.value(QStringLiteral("X-Plasma-RootPath")).isEmpty())
                return KPluginFactory::loadFactory(found).plugin;
        }
        return nullptr;
    }
};

#include "BellPlugin.moc"
