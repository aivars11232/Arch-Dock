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
#include <QDateTime>
#include <QDesktopServices>
#include <QFile>
#include <QPluginLoader>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QScopeGuard>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::StringLiterals;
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

// Arch Dock, as far as the bell knows it.
class Opener : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "local.PanelWindow")

public:
    QStringList opened;

public Q_SLOTS:
    void giveActivationToken(const QString &) {}
    bool openDockUrl(const QString &url)
    {
        opened.append(url);
        return true;
    }
    // What this program was asked to open itself.
    void openHere(const QUrl &url) { opened.append(QStringLiteral("here ") + url.toString()); }
};

class BarBellTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Plasma's settings for notifications as they are at first, not the user's.
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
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
        ring();
        auto *history = source->property("history").value<QAbstractItemModel *>();
        QVERIFY(history);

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

        // One that stays until it is closed counts where Plasma showed no
        // popup of it, also once popups are let through again.
        desktop.tell(6, QStringLiteral("shown"), {}, 0);
        QTRY_COMPARE(history->rowCount(), 1);
        QTest::qWait(50);
        QCOMPARE(source->property("unread").toInt(), 0);
        server->hold(true);
        QTRY_VERIFY(source->property("held").toBool());
        desktop.tell(7, QStringLiteral("held back"), {}, 0);
        QTRY_COMPARE(source->property("unread").toInt(), 2);
        server->hold(false);
        QTRY_VERIFY(!source->property("held").toBool());
        QTRY_COMPARE(source->property("unread").toInt(), 1);
        QCOMPARE(source->property("clearable").toInt(), 1);
        desktop.gone(6, 2);
        desktop.gone(7, 2);
        QTRY_COMPARE(history->rowCount(), 0);

        // Plasma's desktop started again: what it told before is gone, and it
        // is asked again to tell. It does not say that it holds nothing back
        // any more.
        desktop.tell(4, QStringLiteral("old"));
        QTRY_COMPARE(history->rowCount(), 1);
        server->hold(true);
        QTRY_VERIFY(source->property("held").toBool());
        desktop.stop();
        QTRY_COMPARE(history->rowCount(), 0);
        const int before = desktop.registrations;
        server->held = false;
        desktop.start();
        QTRY_COMPARE(desktop.registrations, before + 1);
        QTRY_VERIFY(!source->property("held").toBool());
        desktop.tell(1, QStringLiteral("anew"));
        QTRY_COMPARE(history->rowCount(), 1);
        desktop.gone(1, 2);
        QTRY_COMPARE(history->rowCount(), 0);
    }

    // What Plasma keeps in its history is set in System Settings: the list
    // follows a change at once, as the count does.
    void theListFollowsWhatPlasmaKeeps()
    {
        ring();
        auto *history = source->property("history").value<QAbstractItemModel *>();
        auto *settings = source->property("settings").value<QObject *>();
        QVERIFY(history && settings);
        desktop.tell(11, QStringLiteral("slight"), {{QStringLiteral("urgency"), QVariant::fromValue(uchar(0))}});
        desktop.gone(11, 1);
        QTRY_COMPARE(source->property("model").value<QAbstractItemModel *>()->rowCount(), 1);
        QTest::qWait(50);
        const bool kept = settings->property("lowPriorityHistory").toBool();
        QCOMPARE(history->rowCount(), kept ? 1 : 0);
        for (const bool now : {!kept, kept})
        {
            settings->setProperty("lowPriorityHistory", now);
            // (Told once the settings are saved, by whoever changes them.)
            QVERIFY(QMetaObject::invokeMethod(settings, "settingsChanged"));
            QCOMPARE(history->rowCount(), now ? 1 : 0);
            QCOMPARE(source->property("clearable").toInt(), now ? 1 : 0);
        }
        desktop.gone(11, 2);
        QTRY_COMPARE(source->property("model").value<QAbstractItemModel *>()->rowCount(), 0);
    }

    // The PC's clock may be set back: what came before that bears a later time
    // than what comes now. The list once open, only the new ones count, and one
    // whose popup is over stays among those to be cleared.
    void theClockMayBeSetBack()
    {
        ring();
        auto *real = source->property("model").value<QAbstractItemModel *>();
        QVERIFY(real);
        // (Nothing in QML holds it while another stands there.)
        QJSEngine::setObjectOwnership(real, QJSEngine::CppOwnership);
        QStandardItemModel told;
        const auto roles = real->roleNames();
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const auto tell = [&](uint id, const QDateTime &created, bool expired, int timeout)
        {
            auto *item = new QStandardItem;
            for (const auto &[name, value] : {std::pair{"notificationId", QVariant(id)}, std::pair{"created", QVariant(created)},
                                              std::pair{"expired", QVariant(expired)}, std::pair{"timeout", QVariant(timeout)}})
                item->setData(value, roles.key(name, -1));
            told.appendRow(item);
        };
        QVERIFY(roles.key("notificationId", -1) > 0 && roles.key("expired", -1) > 0 && roles.key("timeout", -1) > 0);
        source->setProperty("model", QVariant::fromValue<QObject *>(&told));
        const auto real_again = qScopeGuard([&] { source->setProperty("model", QVariant::fromValue<QObject *>(real)); });
        const auto count = [&](const char *which) { return source->property(which).toInt(); };

        tell(1, now.addSecs(3600), true, 5000);
        QTRY_COMPARE(count("unread"), 1);
        QVERIFY(QMetaObject::invokeMethod(source, "markRead"));
        QTRY_COMPARE(count("unread"), 0);
        tell(2, now, true, 5000);
        QTRY_COMPARE(count("unread"), 1);
        QTRY_COMPARE(count("clearable"), 2);
        // One with buttons, its time over, and that time ahead again.
        tell(3, now.addSecs(-60), false, 5000);
        QTRY_COMPARE(count("unread"), 2);
        QVERIFY(QMetaObject::invokeMethod(source, "markRead"));
        told.item(2)->setData(3600000, roles.key("timeout"));
        QTest::qWait(100);
        QTRY_COMPARE(count("unread"), 0);
        QTRY_COMPARE(count("clearable"), 3);
        // Changed later it is a new one, and its popup is there again.
        told.item(2)->setData(now, roles.key("updated"));
        QTRY_COMPARE(count("clearable"), 2);
        told.item(2)->setData(true, roles.key("expired"));
        QTRY_COMPARE(count("unread"), 1);
    }

    // The buttons stay on one in the list as long as Plasma keeps them, as
    // wide as there is room, and read no tags.
    void theListKeepsTheButtons()
    {
        ring();
        auto *model = source->property("model").value<QAbstractItemModel *>();
        QVERIFY(model);
        const auto ask = [this](const char *what) {
            QVariant answer;
            QMetaObject::invokeMethod(holder.get(), what, Q_RETURN_ARG(QVariant, answer));
            return answer;
        };

        const QString longest = QStringLiteral("Something said with very many words ").repeated(5).trimmed();
        desktop.tell(1, QStringLiteral("with buttons"), {}, 300,
                     {QStringLiteral("default"), QStringLiteral("View"), QStringLiteral("open"),
                      QStringLiteral("<img src='http://127.0.0.1:9/a.png'>Open"), QStringLiteral("long"), longest});
        const QString all = QStringLiteral("View|Open|") + longest;
        QTRY_COMPARE(ask("labels").toString(), all);
        QTRY_VERIFY(ask("widest").toReal() > 200);
        QVERIFY2(ask("widest").toReal() <= 240, qPrintable(ask("widest").toString()));

        // The model lets go of them after a while, Plasma does not.
        QVERIFY(QMetaObject::invokeMethod(model, "expire", Q_ARG(uint, 1)));
        QTRY_VERIFY(model->index(0, 0).data(model->roleNames().key("expired")).toBool());
        QVERIFY(model->index(0, 0).data(model->roleNames().key("actionNames")).toStringList().isEmpty());
        QTest::qWait(50);
        QCOMPARE(ask("labels").toString(), all);

        // Its application is gone, or one of them was pressed elsewhere.
        desktop.gone(1, 1);
        QTRY_COMPARE(ask("labels").toString(), QString());
        QCOMPARE(model->rowCount(), 1);
        desktop.gone(1, 2);
        QTRY_COMPARE(model->rowCount(), 0);
    }

    // A file a notification names is opened by Arch Dock: from this program KDE
    // would ask which application to use.
    void archDockOpensWhatANotificationNames()
    {
        ring();
        const QString file = QStringLiteral("file:///tmp/what%20came.txt");
        desktop.tell(1, QStringLiteral("with a file"), {{QStringLiteral("x-kde-urls"), QStringList{file}}});
        QVariant labels;
        QTRY_VERIFY(QMetaObject::invokeMethod(holder.get(), "labels", Q_RETURN_ARG(QVariant, labels))
                    && labels.toString() == QLatin1String("View"));
        QVERIFY(QMetaObject::invokeMethod(holder.get(), "press"));
        // (Told as it is read, with a space: the same file.)
        QTRY_COMPARE(opener.opened.size(), 1);
        QCOMPARE(QUrl(opener.opened.constFirst()), QUrl(file));
        desktop.gone(1, 2);
    }

private:
    // The bell's list in a window, once for all: a program listens to Plasma's
    // desktop once.
    void ring()
    {
        if (holder)
            return;
        new Manager(&desktop);
        server = new Server(&desktop);
        desktop.start();
        for (const char *scheme : {"file", "http", "https"})
            QDesktopServices::setUrlHandler(QString::fromLatin1(scheme), &opener, "openHere");
        QVERIFY(desktop.bus.registerObject(QStringLiteral("/Control"), &opener, QDBusConnection::ExportAllSlots));
        QVERIFY(desktop.bus.registerService(QStringLiteral("org.archdock.ArchDock")));
        engine.addImportPath(QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
            import QtQuick.Window
            import "BELL" as Bell
            Window {
                property var source: Bell.BellSource
                property int role: 0
                function i18nd(area, text) { return text }
                function i18ndc(area, about, text) { return text }
                function i18ndcp(area, about, one, more, count) { return more }
                function titles() {
                    const own = source.history
                    return Array.from({ length: own.rowCount() }, (none, k) => own.data(own.index(k, 0), role)).join()
                }
                // The first one's buttons, as they are seen from the left.
                function buttons() {
                    const found = [], look = item => {
                        for (const child of item.children) {
                            if (child.modelData !== undefined && child.modelData.name !== undefined)
                                found.push(child)
                            look(child)
                        }
                    }
                    if (list.itemAt(0))
                        look(list.itemAt(0))
                    return found.reverse()
                }
                function labels() { return buttons().map(own => own.text).join("|") }
                function press() { buttons()[0].clicked() }
                function widest() { return Math.max(0, ...buttons().map(own => own.width)) }
                width: 260
                height: 400
                visible: true
                Repeater {
                    id: list
                    delegate: Bell.BellEntry { width: 240 }
                }
                Component.onCompleted: {
                    source.listen({ listener: made => made.createObject(null) })
                    list.model = source.history
                }
            })"_ba.replace("BELL", ARCHDOCK_BAR_BELL_UI), QUrl(QStringLiteral("file:///bell-test.qml")));
        holder.reset(component.create());
        QVERIFY2(holder, qPrintable(component.errorString()));
        source = holder->property("source").value<QObject *>();
        QVERIFY(source);
        QTRY_VERIFY(desktop.registrations > desktop.listenersGone);
        QTest::qWait(100);
    }

    Opener opener;
    Desktop desktop;
    Server *server = nullptr;
    QQmlEngine engine;
    std::unique_ptr<QObject> holder;
    QObject *source = nullptr;
};

QTEST_MAIN(BarBellTest)
#include "BarBellTest.moc"
