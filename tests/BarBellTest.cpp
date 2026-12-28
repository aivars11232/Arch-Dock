// SPDX-License-Identifier: GPL-3.0-or-later
// The bell of Arch Dock's own bars: which bell the bars take, and that it
// hears what Plasma's desktop (a stand-in here, on a private bus) tells.
#include "BellChoice.h"

#include <KPluginMetaData>

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusMessage>
#include <QFile>
#include <QPluginLoader>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

using ArchDock::Bars::BellChoice;
using Bell = ArchDock::Bars::BellChoice::Bell;

namespace
{
const QString Service = QStringLiteral("org.freedesktop.Notifications");
const QString Path = QStringLiteral("/org/freedesktop/Notifications");

// Plasma's desktop, as far as a listener knows it.
class Desktop : public QObject, protected QDBusContext
{
    Q_OBJECT

public:
    Desktop()
        : bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("desktop")))
    {
    }
    void start()
    {
        bus.registerObject(Path, this, QDBusConnection::ExportAdaptors);
        QVERIFY(bus.registerService(Service));
    }
    void stop() { QVERIFY(bus.unregisterService(Service)); }
    void tell(uint id, const QString &summary, const QVariantMap &hints = {}, int timeout = 5000,
              const QStringList &actions = {})
    {
        QDBusMessage message = QDBusMessage::createMethodCall(listener, QStringLiteral("/NotificationWatcher"),
                                                              QStringLiteral("org.kde.NotificationWatcher"), QStringLiteral("Notify"));
        message.setArguments({id, QStringLiteral("App"), 0u, QStringLiteral("icon"), summary, QStringLiteral("Body"),
                              actions, hints, timeout});
        bus.call(message, QDBus::NoBlock);
    }
    void gone(uint id, uint reason)
    {
        QDBusMessage message = QDBusMessage::createSignal(Path, Service, QStringLiteral("NotificationClosed"));
        message.setArguments({id, reason});
        bus.send(message);
    }

    QDBusConnection bus;
    QString listener;
    int registrations = 0, listenersGone = 0;
    QList<uint> closed;
};

class Manager : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationManager")

public:
    explicit Manager(Desktop *desktop) : QDBusAbstractAdaptor(desktop) {}

public Q_SLOTS:
    void RegisterWatcher(const QDBusMessage &message)
    {
        auto *desktop = static_cast<Desktop *>(parent());
        desktop->listener = message.service();
        ++desktop->registrations;
    }
    void UnRegisterWatcher() { ++static_cast<Desktop *>(parent())->listenersGone; }
};

class Server : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
    Q_PROPERTY(bool Inhibited READ inhibited)

public:
    explicit Server(Desktop *desktop) : QDBusAbstractAdaptor(desktop) {}
    bool inhibited() const { return held; }
    void hold(bool holds)
    {
        held = holds;
        QDBusMessage message = QDBusMessage::createSignal(Path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                          QStringLiteral("PropertiesChanged"));
        message.setArguments({Service, QVariantMap{{QStringLiteral("Inhibited"), holds}}, QStringList{}});
        static_cast<Desktop *>(parent())->bus.send(message);
    }
    bool held = false;

public Q_SLOTS:
    void CloseNotification(uint id) { static_cast<Desktop *>(parent())->closed.append(id); }
};
}

class BarBellTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theBellFollowsWhoHoldsTheNotifications_data()
    {
        QTest::addColumn<QString>("holder");
        QTest::addColumn<QString>("desktop");
        QTest::addColumn<int>("last");
        QTest::addColumn<int>("bell");
        const int plasma = int(Bell::Plasma), own = int(Bell::ArchDock);
        QTest::newRow("Plasma's desktop") << ":1.5" << ":1.5" << plasma << own;
        QTest::newRow("the bars themselves") << ":1.9" << ":1.5" << own << plasma;
        QTest::newRow("another program") << ":1.7" << ":1.5" << own << plasma;
        QTest::newRow("nobody yet, Plasma's desktop the last time") << "" << "" << own << own;
        QTest::newRow("nobody yet, nobody the last time") << "" << ":1.5" << plasma << plasma;
    }
    void theBellFollowsWhoHoldsTheNotifications()
    {
        QFETCH(QString, holder);
        QFETCH(QString, desktop);
        QFETCH(int, last);
        QFETCH(int, bell);
        QCOMPARE(int(BellChoice::choose(holder, desktop, QStringLiteral(":1.9"), Bell(last))), bell);
    }

    void theWidgetHasTheNameOfPlasmas()
    {
        const KPluginMetaData widget(QStringLiteral(ARCHDOCK_BAR_BELL));
        QVERIFY(widget.isValid());
        QCOMPARE(widget.pluginId(), QStringLiteral("org.kde.plasma.notifications"));
        QVERIFY(!widget.value(QStringLiteral("X-Plasma-NotificationAreaCategory")).isEmpty());
        QPluginLoader loader(QStringLiteral(ARCHDOCK_BAR_BELL));
        QVERIFY2(loader.load(), qPrintable(loader.errorString()));
        QVERIFY(QFile::exists(QStringLiteral(":/qt/qml/plasma/applet/")
                              + widget.value(QStringLiteral("X-Plasma-RootPath")).replace(QLatin1Char('.'), QLatin1Char('/'))
                              + QStringLiteral("/main.qml")));
    }

    void itHearsWhatPlasmasDesktopTells()
    {
        Desktop desktop;
        new Manager(&desktop);
        auto *server = new Server(&desktop);
        desktop.start();

        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport \"" ARCHDOCK_BAR_BELL_UI "\" as Bell\n"
                          "QtObject { property var source: Bell.BellSource\n"
                          "  function titles() { const h = source.history, all = []\n"
                          "    for (let k = 0; k < h.rowCount(); ++k) all.push(h.data(h.index(k, 0), role))\n"
                          "    return all.join() }\n"
                          "  property int role: 0\n"
                          "  Component.onCompleted: Bell.BellSource.listen({ listener: made => made.createObject(null) }) }", QUrl(QStringLiteral("file:///bell-test.qml")));
        std::unique_ptr<QObject> holder(component.create());
        QVERIFY2(holder, qPrintable(component.errorString()));
        auto *source = holder->property("source").value<QObject *>();
        QVERIFY(source);
        auto *history = source->property("history").value<QAbstractItemModel *>();
        QVERIFY(history);
        QTRY_VERIFY(desktop.registrations > desktop.listenersGone);
        QTest::qWait(100);

        // While its popup is seen it is not an unread one.
        desktop.tell(1, QStringLiteral("first"));
        QTRY_COMPARE(history->rowCount(), 1);
        QTest::qWait(50);
        QCOMPARE(source->property("unread").toInt(), 0);
        QCOMPARE(source->property("clearable").toInt(), 0);
        desktop.gone(1, 1);
        QTRY_COMPARE(source->property("unread").toInt(), 1);
        QCOMPARE(source->property("clearable").toInt(), 1);

        // A program that holds the popups back crosses the bell out, which is
        // no "Do not disturb" of the user's.
        QVERIFY(!source->property("held").toBool());
        server->hold(true);
        QTRY_VERIFY(source->property("held").toBool());
        QVERIFY(!source->property("quiet").toBool());
        server->hold(false);
        QTRY_VERIFY(!source->property("held").toBool());

        // The newest stands first; what Plasma keeps out of its history, a
        // little urgent one, is not there.
        desktop.tell(2, QStringLiteral("second"));
        desktop.tell(3, QStringLiteral("slight"), {{QStringLiteral("urgency"), QVariant::fromValue(uchar(0))}});
        QTRY_COMPARE(source->property("model").value<QAbstractItemModel *>()->rowCount(), 3);
        holder->setProperty("role", history->roleNames().key("summary"));
        QVariant titles;
        QVERIFY(QMetaObject::invokeMethod(holder.get(), "titles", Q_RETURN_ARG(QVariant, titles)));
        QCOMPARE(titles.toString(), QStringLiteral("second,first"));

        // One with buttons Plasma keeps as it was when its popup is gone: it
        // counts once it has had its time.
        QCOMPARE(source->property("unread").toInt(), 1);
        desktop.tell(5, QStringLiteral("with a button"), {}, 300, {QStringLiteral("open"), QStringLiteral("Open")});
        QTRY_COMPARE(history->rowCount(), 3);
        QTest::qWait(50);
        QCOMPARE(source->property("unread").toInt(), 1);
        QTRY_COMPARE(source->property("unread").toInt(), 2);
        desktop.gone(5, 2);

        // Closed in Plasma it goes here, closed here it goes in Plasma.
        desktop.gone(2, 2);
        QTRY_COMPARE(history->rowCount(), 1);
        QVERIFY(QMetaObject::invokeMethod(source, "markRead"));
        QCOMPARE(source->property("unread").toInt(), 0);
        QVERIFY(QMetaObject::invokeMethod(source, "clear"));
        QTRY_COMPARE(desktop.closed, QList<uint>{1});
        QTRY_COMPARE(history->rowCount(), 0);

        // Plasma's desktop started again: what it told before is gone, and it
        // is asked again to tell.
        desktop.tell(4, QStringLiteral("old"));
        QTRY_COMPARE(history->rowCount(), 1);
        desktop.stop();
        QTRY_COMPARE(history->rowCount(), 0);
        const int before = desktop.registrations;
        desktop.start();
        QTRY_COMPARE(desktop.registrations, before + 1);
        desktop.tell(1, QStringLiteral("anew"));
        QTRY_COMPARE(history->rowCount(), 1);
    }
};

QTEST_MAIN(BarBellTest)
#include "BarBellTest.moc"
