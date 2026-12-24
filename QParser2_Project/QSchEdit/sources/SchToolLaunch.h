#pragma once

#include <QString>

class QWidget;

// Launching QSpice's own utility programs -- the model generators and
// the sound-card tools. The launching itself is sch::link::tools
// (QSpiceTools.h, SchLink); this adds the message box when it fails.
namespace SchToolLaunch {

// Runs `exeName` from the QSpice installation folder, or brings the
// running copy to the front if there is one.
//
// `workingDir` is where the program starts -- the schematic's folder,
// so anything it writes lands beside the design rather than in the
// installation.
//
// `parent` is only for the message box shown when the program cannot be
// started; the launch itself is parentless by design.
bool run(QWidget *parent, const QString &exeName, const QString &workingDir);

} // namespace SchToolLaunch
