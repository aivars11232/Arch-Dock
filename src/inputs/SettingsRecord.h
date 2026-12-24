// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QJSValue>
#include <QJSValueIterator>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSet>
#include <QtQml/qqmlregistration.h>

#include <cmath>
#include <memory>

// Makes the objects settings are kept in: a QML object with a property for
// every setting any record of this engine has been given. Qt finds the
// properties of such an object at once. In a QQmlPropertyMap, which is made
// for this too, it goes through all of the names at every single read.
class SettingsKeeper : public QObject
{
    Q_OBJECT

public:
    static SettingsKeeper *of(QQmlEngine *engine)
    {
        if (!engine)
            return nullptr;
        if (auto *known = engine->findChild<SettingsKeeper *>(Qt::FindDirectChildrenOnly))
            return known;
        return new SettingsKeeper(engine);
    }

    // An object with a property for each of these settings.
    QObject *make(const QStringList &settings, QObject *parent)
    {
        const qsizetype known = m_names.size();
        for (const QString &setting : settings)
            if (canBeAProperty(setting))
                m_names.insert(setting);
        if (!m_component || m_names.size() != known) {
            QByteArray text("import QtQml\nQtObject {\n");
            for (const QString &name : std::as_const(m_names))
                text += "property var " + name.toLatin1() + '\n';
            m_component = std::make_unique<QQmlComponent>(m_engine);
            m_component->setData(text + "}\n", QUrl());
        }
        QObject *made = m_component->create();
        if (!made) {
            qWarning().noquote() << "SettingsRecord:" << m_component->errorString();
            return new QObject(parent);
        }
        made->setParent(parent);
        QQmlEngine::setObjectOwnership(made, QQmlEngine::CppOwnership);
        return made;
    }

    // A setting by another kind of name stays in the record's source alone.
    static bool canBeAProperty(const QString &name)
    {
        static const QRegularExpression plain(QStringLiteral("^[a-z][A-Za-z0-9_]*$"));
        static const QSet<QString> taken{
            QStringLiteral("id"), QStringLiteral("objectName"), QStringLiteral("break"), QStringLiteral("case"),
            QStringLiteral("catch"), QStringLiteral("class"), QStringLiteral("const"), QStringLiteral("continue"),
            QStringLiteral("debugger"), QStringLiteral("default"), QStringLiteral("delete"), QStringLiteral("do"),
            QStringLiteral("else"), QStringLiteral("enum"), QStringLiteral("export"), QStringLiteral("extends"),
            QStringLiteral("false"), QStringLiteral("finally"), QStringLiteral("for"), QStringLiteral("function"),
            QStringLiteral("if"), QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("instanceof"),
            QStringLiteral("let"), QStringLiteral("new"), QStringLiteral("null"), QStringLiteral("return"),
            QStringLiteral("static"), QStringLiteral("super"), QStringLiteral("switch"), QStringLiteral("this"),
            QStringLiteral("throw"), QStringLiteral("true"), QStringLiteral("try"), QStringLiteral("typeof"),
            QStringLiteral("var"), QStringLiteral("void"), QStringLiteral("while"), QStringLiteral("with"),
            QStringLiteral("yield")};
        return plain.match(name).hasMatch() && !taken.contains(name);
    }

private:
    explicit SettingsKeeper(QQmlEngine *engine)
        : QObject(engine), m_engine(engine) {}

    QQmlEngine *m_engine;
    QSet<QString> m_names;
    std::unique_ptr<QQmlComponent> m_component;
};

// A panel's settings, each telling of its own change.
//
// A panel has some two hundred settings, handed about as one JavaScript
// object. A property holding such an object tells of a change whenever it is
// set, so one new icon size had everything that reads any setting worked out
// again, for every icon. Given each new object as `source`, this keeps the
// settings in `values`, where a binding reading values.iconSize is asked
// again only when the icon size changes. A list or a map counts as changed
// when what is in it is; one that did not change stays the same object.
//
// When many settings change together, as with another look, or one arrives
// that `values` has no property for, `values` becomes another object that
// holds them all: what reads several of them is then asked once, not once for
// each.
class SettingsRecord : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QJSValue source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QObject *values READ values NOTIFY valuesChanged)

public:
    explicit SettingsRecord(QObject *parent = nullptr)
        : QObject(parent), m_values(new QObject(this)) {}

    // The settings as a plain object, for what copies or lists them.
    QJSValue source() const { return m_source; }
    QObject *values() const { return m_values; }

    void setSource(const QJSValue &source)
    {
        QQmlEngine *engine = qmlEngine(this);
        const bool another = !m_source.strictlyEquals(source);
        m_source = source;
        QStringList changed;
        bool roomForAll = !m_held.isEmpty();
        QHash<QString, Held> next;
        if (source.isObject()) {
            QJSValueIterator settings(source);
            while (settings.hasNext()) {
                settings.next();
                const QString key = settings.name();
                const auto held = m_held.constFind(key);
                Held value{settings.value(), {}};
                if (held != m_held.cend() && same(*held, value)) {
                    next.insert(key, {held->value, value.text.isEmpty() ? held->text : value.text});
                    continue;
                }
                changed.append(key);
                roomForAll = roomForAll && (held != m_held.cend() || !SettingsKeeper::canBeAProperty(key)
                                            || m_values->metaObject()->indexOfProperty(key.toLatin1().constData()) >= 0);
                next.insert(key, value);
            }
        }
        for (auto held = m_held.cbegin(); held != m_held.cend(); ++held)
            if (!next.contains(held.key()))
                changed.append(held.key());
        m_held = next;
        if (engine && !changed.isEmpty()) {
            if (roomForAll && changed.size() <= fewSettings) {
                QJSValue values = engine->newQObject(m_values);
                for (const QString &key : std::as_const(changed))
                    if (SettingsKeeper::canBeAProperty(key))
                        values.setProperty(key, m_held.value(key).value);
            } else {
                QObject *before = m_values;
                m_values = SettingsKeeper::of(engine)->make(m_held.keys(), this);
                QJSValue values = engine->newQObject(m_values);
                for (auto held = m_held.cbegin(); held != m_held.cend(); ++held)
                    if (SettingsKeeper::canBeAProperty(held.key()))
                        values.setProperty(held.key(), held->value);
                emit valuesChanged();
                before->deleteLater();
            }
        }
        if (another || !changed.isEmpty())
            emit sourceChanged();
    }

signals:
    void sourceChanged();
    void valuesChanged();

private:
    struct Held
    {
        QJSValue value;
        // What a list or map holds, written out the first time it is compared.
        QString text;
    };

    bool same(const Held &held, Held &value) const
    {
        if (held.value.strictlyEquals(value.value))
            return true;
        if (held.value.isNumber() && value.value.isNumber())
            return std::isnan(held.value.toNumber()) && std::isnan(value.value.toNumber());
        if (!held.value.isObject() || !value.value.isObject() || held.value.isCallable() || value.value.isCallable()
            || held.value.isQObject() || value.value.isQObject())
            return false;
        value.text = written(value.value);
        return !value.text.isEmpty() && (held.text.isEmpty() ? written(held.value) : held.text) == value.text;
    }

    QString written(const QJSValue &value) const
    {
        QJSEngine *engine = qjsEngine(this);
        if (!engine)
            return {};
        if (!m_stringify.isCallable())
            m_stringify = engine->globalObject().property(QStringLiteral("JSON")).property(QStringLiteral("stringify"));
        const QJSValue text = m_stringify.call({value});
        return text.isString() ? text.toString() : QString();
    }

    // As many changed settings are told of one by one.
    static constexpr qsizetype fewSettings = 12;

    QJSValue m_source;
    QObject *m_values = nullptr;
    QHash<QString, Held> m_held;
    mutable QJSValue m_stringify;
};
