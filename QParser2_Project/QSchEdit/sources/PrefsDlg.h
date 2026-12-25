#pragma once

#include <QDialog>
#include <QList>
#include <QString>

#include <functional>

#include "InputPrefs.h"

class QCheckBox;
class QTabWidget;

namespace sch::output {
class SchPrintDefaultsPanel;
}

// Preferences > Preferences... (step 2a; Robert, 2026-12-21): The pages
// General, Display, and Mouse and Keyboard show the settings in Prefs'
// catalog, each with its label, tooltip, and range.  The Grid page went
// in 0.6.22 with the settings nothing used.  The Startup page's settings
// joined General in 0.6.23, and the Selection page went with the colors,
// which are in the ini file only until the Colors dialog shows them
// (Prefs::catalog()).  Mouse and Keyboard also has a button that opens
// Keyboard Shortcuts (Hooks::openShortcuts).  The Printing page is
// SchOutput's print defaults panel (Hooks::makePrintPanel), covered by
// OK, Apply, Reset Page, Reset All, and the question Cancel asks like the
// rest.
//
// The dialog edits a copy of the window's Prefs.  OK and Apply write only
// the settings that changed, so another window's changes to the others
// are not overwritten, then call Hooks::applied() for the window to read
// them again, use them, and tell the other windows.  Reset Page and
// Reset All change the dialog's values only, until OK or Apply.  Cancel,
// Escape, and the window's close button ask before discarding changes
// not yet applied, as Keyboard Shortcuts does.
//
// General's Show defaults group also shows which panels a new window
// starts with.
// Those are window state, kept by MainWin in QSchEdit_State.ini, so the
// dialog reads and writes them through Hooks.
//
// Resizable; its size and last page are remembered in QSchEdit_State.ini.
// No Q_OBJECT -- lambdas only -- so no moc.
class PrefsDlg : public QDialog {
public:
  // Which panels a new window starts with.
  struct Panels {
    bool symBrowser = true;
    bool symProps   = true;
    bool toolbars   = true;
    bool statBar    = true;

    bool operator==(const Panels &) const = default;
  };

  struct Hooks {
    std::function<Panels()>             loadPanels;
    std::function<void(const Panels &)> savePanels;
    std::function<void()>               applied; // after OK or Apply wrote

    // The Mouse and Keyboard page's Keyboard Shortcuts... button, with
    // the Preferences dialog as the parent to show it over.
    std::function<void(QWidget *)> openShortcuts;

    // The Printing page's controls (SchOutput's print defaults panel),
    // made with `parent`.  None: No Printing page.
    std::function<sch::output::SchPrintDefaultsPanel *(QWidget *parent)>
        makePrintPanel;
  };

  PrefsDlg(const Prefs &current, const Hooks &hooks, QWidget *parent = nullptr);
  ~PrefsDlg() override;

  // Cancel, Escape, and the window's close button: Asks first when there
  // are changes not yet applied.
  void reject() override;

protected:
  // One setting's controls on a page: `show` puts the edited value into
  // them.
  struct Field {
    QString               page;
    std::function<void()> show;
  };

  // The catalog row for `section` and `key`, or null.
  const Prefs::Setting *settingFor(const char *section, const char *key) const;

  // Every setting, or only `page`'s, back to its default here.
  void reset(const QString &page);

  // Writes what changed since it was last written; tells the window.
  void apply();

  // Whether any setting or panel differs from what was last written.
  bool unapplied() const;

  // The dialog's size and page, in QSchEdit_State.ini.
  void restoreState();
  void saveState() const;

  Hooks                 hooks;
  QList<Prefs::Setting> catalog;
  Prefs                 edited;   // what the dialog shows
  Prefs                 original; // what was last written
  Panels                panels;
  Panels                originalPanels;

  QTabWidget  *tabs = nullptr;
  QList<Field> fields;

  // The Printing page's controls; null without one.
  sch::output::SchPrintDefaultsPanel *printPanel = nullptr;

  // The Show defaults group's panel checkboxes, in Panels' order.
  QList<QCheckBox *> panelBoxes;
};
