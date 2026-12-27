#pragma once

#include <QHash>
#include <QJSEngine>
#include <QJSValue>
#include <QString>

#include <functional>

namespace ArchDock
{

// The decoration scripts (ArchDock.Rendering's DecorationJob.js, IconJob.js
// and what they import) loaded into a JavaScript engine of their own. A script written
// for QML (".pragma library", ".import ... as Name") is loaded the way QML
// loads it: each imported file once, under its name, and every top-level
// function, var and const of a file is what the file gives.
class DecorationScripts
{
public:
    // The module in `file`, with its imports; undefined, with `error` set,
    // when it cannot be loaded.
    QJSValue module(const QString &file, QString *error);
    // Bytes as a script takes them (an ArrayBuffer).
    QJSValue bytes(const QByteArray &bytes) { return m_engine.toScriptValue(bytes); }

private:
    QJSEngine m_engine;
    QHash<QString, QJSValue> m_modules;
};

// One thread every decoration baker shares, so working out and lighting a
// decoration never holds up a panel, and a desktop of panels does not fill
// the processor: the jobs run one after another, each with the worker's
// scripts at hand.
namespace DecorationWorker
{
// An icon's solid takes a moment and shows at once: it goes before the
// decorations still waiting.
enum Turn { InTurn, Soon };
// Runs `job` on the worker's thread after the jobs of its kind posted
// before it.
void post(std::function<void(DecorationScripts &)> job, Turn turn = InTurn);
// A look has been built: once nothing new has been for a while, the scripts
// and the memory the building no longer needs go back to the system. Posting
// a job says so too.
void tidyLater();
// What else is let go of then, on the worker's thread.
void whenTidied(void (*letGo)());
// True once the application has started to quit: a job then stops.
bool stopping();
} // namespace DecorationWorker

} // namespace ArchDock
