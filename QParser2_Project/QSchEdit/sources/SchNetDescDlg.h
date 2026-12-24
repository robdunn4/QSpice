#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;

// A net's DESCRIPTION -- documentation attached to a net or port,
// carried in the record's netDesc field.
//
// A dialog rather than editing on the schematic, as QSpice does it: the
// description has no anchor, alignment or font of its own, so there is
// nothing to place or align -- only text to type.
//
// SINGLE LINE, and a real one-line control rather than a text area with
// newlines filtered out: the record holds one string with no CR or LF,
// so Enter has nothing to insert and belongs to the dialog's OK button.
class SchNetDescDlg : public QDialog {
  Q_OBJECT

public:
  SchNetDescDlg(const QString &text, QWidget *parent = nullptr);

  QString text() const;

  // Runs the dialog; false if canceled.
  static bool edit(QWidget *parent, const QString &before, QString &after);

protected:
  QLineEdit *editor = nullptr;
};
