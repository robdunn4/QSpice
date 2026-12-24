#pragma once

#include <QString>
#include <functional>
#include <utility>

// Asking the program for help, from code that cannot know how the program
// shows it -- the shared dialogs' Help buttons (SchOutput), F1 (SchApp's
// ContextHelp.h). The program sets the handler once, at startup (QSchView:
// the page in the web browser); until then help is not offered.
//
// A help ID names what help is asked for ("print.dialog"); the program
// says which of its pages it means.
//
// Header only: the handler is one per program, held by an inline
// function's static, so no library has to own it.
namespace sch::core {

using HelpHandler = std::function<void(const QString &helpId)>;

inline HelpHandler &helpHandler() {
  static HelpHandler handler;
  return handler;
}

inline void setHelpHandler(HelpHandler handler) {
  helpHandler() = std::move(handler);
}

// Whether help can be asked for: a dialog shows no Help button otherwise.
inline bool helpAvailable() { return static_cast<bool>(helpHandler()); }

inline void requestHelp(const QString &helpId) {
  if (helpHandler()) helpHandler()(helpId);
}

} // namespace sch::core
