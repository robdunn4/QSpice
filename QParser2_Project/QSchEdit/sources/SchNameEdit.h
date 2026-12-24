#pragma once

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>

// A line edit for NAMES -- net names, pin names, reference designators
// -- which cannot contain spaces.
//
// Rejected out loud: a key that would insert a space beeps instead,
// because silently dropping the character looks like a stuck keyboard.
// A paste carrying spaces is stripped and beeps once, rather than
// refusing the whole paste and leaving the user to find the space.
class SchNameEdit : public QLineEdit {
public:
  explicit SchNameEdit(QWidget *parent = nullptr) : QLineEdit(parent) {
    // Typed spaces are caught in keyPressEvent; this catches every other
    // route in -- paste, drag and drop, input methods.
    connect(this, &QLineEdit::textChanged, this, [this](const QString &text) {
      if (!text.contains(QLatin1Char(' '))) return;

      QString cleaned = text;
      cleaned.remove(QLatin1Char(' '));

      const int at = cursorPosition();

      QApplication::beep();
      setText(cleaned);
      setCursorPosition(qMin(at, cleaned.size()));
    });
  }

protected:
  void keyPressEvent(QKeyEvent *event) override {
    if (event->text() == QLatin1String(" ")) {
      QApplication::beep();
      event->accept();
      return;
    }

    QLineEdit::keyPressEvent(event);
  }
};
