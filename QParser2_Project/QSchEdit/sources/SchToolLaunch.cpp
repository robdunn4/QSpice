#include "SchToolLaunch.h"

#include <QMessageBox>
#include <QObject>

#include <QSpiceTools.h>

namespace SchToolLaunch {

bool run(QWidget *parent, const QString &exeName, const QString &workingDir) {
  const QString error = sch::link::tools::run(exeName, workingDir);
  if (error.isEmpty()) return true;

  QMessageBox::critical(parent, QObject::tr("QSpice Tools"), error);
  return false;
}

} // namespace SchToolLaunch
