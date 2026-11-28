#pragma once

#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QStringList>
#include <QToolButton>
#include <QWidget>

// A text field with a list of suggestions beside it.
//
// Replaces an editable QComboBox, which could not be made to work here:
// an editable combo hangs a COMPLETER popup under its line edit AND uses
// the drop-down view for it, so the field ended up with a list sitting
// over the text being typed -- defeating the one thing the open list
// exists for, entering a value the list does not contain.
//
// This keeps the two jobs separate: the line edit is an ordinary text
// field, and the button shows the list as a MENU, which opens beside the
// field rather than over it. The current value is ticked when it matches
// an entry, and nothing is ticked when it does not -- which is the
// honest display for a typed-in value.
class SchListEdit : public QWidget {
public:
  SchListEdit(const QStringList &choices, QWidget *parent = nullptr)
      : QWidget(parent) {
    // OPAQUE, or the selected row's blue highlight shows through the
    // editor -- the line edit covers its own area, but the button and
    // the gaps around it do not.
    setAutoFillBackground(true);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    line = new QLineEdit(this);
    line->setFrame(false);
    layout->addWidget(line);

    QToolButton *button = new QToolButton(this);
    button->setText(QStringLiteral("\u25BC"));

    // Drawn as a REAL button, not flat: flat left it invisible against
    // the row highlight, so the one control that opens the list gave no
    // sign it was there.
    button->setAutoRaise(false);
    button->setFixedWidth(18);
    // QObject::tr rather than tr(): this class deliberately has no
    // Q_OBJECT -- it needs no signals of its own, and the delegate finds
    // it with dynamic_cast.
    button->setToolTip(QObject::tr("Choose from the standard values"));

    button->setFocusPolicy(Qt::NoFocus); // never steals focus from the text
    layout->addWidget(button);

    // A POPUP LIST rather than a menu.
    //
    // A QMenu is styled as a menu, positions itself off the button, and
    // is free to open anywhere on screen -- so the list appeared beside
    // the pane looking like it belonged to something else. This opens
    // under the CELL, at the cell's width, and looks like the drop-down
    // on the closed lists.
    popup = new QListWidget(this);
    popup->setWindowFlags(Qt::Popup);
    popup->setUniformItemSizes(true);
    popup->setSpacing(0);
    popup->setStyleSheet(
        QStringLiteral("QListWidget::item { padding: 0px; margin: 0px; }"));

    for (const QString &choice : choices) {
      // An empty choice still needs a clickable row -- for the symbol
      // type it means "hierarchical schematic", a real choice rather
      // than a blank.
      QListWidgetItem *entry = new QListWidgetItem(
          choice.isEmpty() ? QStringLiteral(" ") : choice, popup);

      entry->setData(Qt::UserRole, choice);
      entry->setData(Qt::CheckStateRole, Qt::Unchecked);

      // Checkable but not USER-checkable: the indicator shows which
      // value is current, while a click picks the row.
      entry->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }

    connect(popup, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *entry) {
              line->setText(entry->data(Qt::UserRole).toString());
              popup->hide();
              line->setFocus();
            });

    connect(button, &QToolButton::clicked, this, [this]() { showList(); });

    // The popup takes the keyboard while it is up, so it has to answer
    // for Escape and Enter itself -- a plain QListWidget ignores both,
    // which left the list with no way out except picking something.
    popup->installEventFilter(this);

    setFocusProxy(line);
  }

  QString text() const { return line->text(); }
  void    setText(const QString &value) { line->setText(value); }

  bool eventFilter(QObject *watched, QEvent *event) override {
    if (watched != popup || event->type() != QEvent::KeyPress)
      return QWidget::eventFilter(watched, event);

    QKeyEvent *key = static_cast<QKeyEvent *>(event);

    // ESCAPE closes the list and leaves the value alone -- the usual
    // meaning, and the way out when nothing in the list is wanted.
    if (key->key() == Qt::Key_Escape) {
      popup->hide();
      line->setFocus();
      return true;
    }

    // ENTER takes the highlighted row, which is what the highlight
    // implies. Without it the list could only be used with the mouse.
    if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
      if (QListWidgetItem *entry = popup->currentItem())
        line->setText(entry->data(Qt::UserRole).toString());

      popup->hide();
      line->setFocus();
      return true;
    }

    return QWidget::eventFilter(watched, event);
  }

protected:
  // Ticks the entry matching what is typed, if any, and scrolls to it.
  void markCurrent() {
    const QString value = line->text();

    for (int row = 0; row < popup->count(); ++row) {
      QListWidgetItem *entry = popup->item(row);

      const bool current = entry->data(Qt::UserRole)
                               .toString()
                               .compare(value, Qt::CaseInsensitive) == 0;

      entry->setData(Qt::CheckStateRole, current ? Qt::Checked : Qt::Unchecked);

      if (current) popup->setCurrentItem(entry);
    }
  }

  void showList() {
    markCurrent();

    // Under the WHOLE editor and as wide as it, so it reads as this
    // cell's list rather than the button's.
    const int rowHeight = popup->sizeHintForRow(0);
    const int wanted    = rowHeight * qMin(popup->count(), 16) + 4;

    popup->setFixedWidth(width());
    popup->setFixedHeight(wanted);
    popup->move(mapToGlobal(QPoint(0, height())));
    popup->show();
  }

  QLineEdit   *line  = nullptr;
  QListWidget *popup = nullptr;
};
