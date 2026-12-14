#include "SchHelp.h"

#include <QFileInfo>
#include <QMessageBox>
#include <QObject>

#include <QSpiceHelp.h>

#include "InputPrefs.h"

namespace SchHelp {
namespace {

constexpr const char *kIndexName = "QSpiceHelpNdx.ini";

// The overrides file sits beside our settings file -- see
// sch::link::help::loadOverrides(). Read once, on first use.
void ensureOverrides() {
  static bool read = false;
  if (read) return;

  read = true;

  const QString path = QFileInfo(Prefs::iniFilePath()).absolutePath() +
                       QLatin1Char('/') + QLatin1String(kIndexName);
  sch::link::help::loadOverrides(path);
}

bool display(QWidget *parent, const QString &pageName) {
  const QString error = sch::link::help::show(pageName);
  if (error.isEmpty()) return true;

  QMessageBox::warning(parent, QObject::tr("QSpice Help"), error);
  return false;
}

} // namespace

QString pageForSymbolType(const QString &type) {
  ensureOverrides();
  return sch::link::help::pageForSymbolType(type);
}

bool showContents(QWidget *parent) { return display(parent, QString()); }

bool search(QWidget *parent, const QString &query) {
  const QString error = sch::link::help::search(query);
  if (error.isEmpty()) return true;

  QMessageBox::warning(parent, QObject::tr("QSpice Help"), error);
  return false;
}

bool showTopic(QWidget *parent, const QString &pageName) {
  return display(parent, pageName);
}

void closeAll() { sch::link::help::closeAll(); }

} // namespace SchHelp
