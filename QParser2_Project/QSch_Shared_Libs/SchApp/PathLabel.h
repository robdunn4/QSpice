#pragma once

#include <QLabel>
#include <QResizeEvent>
#include <QString>

namespace sch::app {

// A path on one line, shortened in the middle to fit -- the drive and the
// file name stay -- and in full as its tooltip (Robert, 2026-12-18).  The
// path as given: Callers pass it with native separators.
//
// Header-only, no Q_OBJECT.
class PathLabel : public QLabel {
public:
  PathLabel(const QString &path, QWidget *parent)
      : QLabel(parent), fullPath(path) {
    setTextFormat(Qt::PlainText);
    setToolTip(path);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    setMinimumWidth(1);
    setText(path);
  }

protected:
  void resizeEvent(QResizeEvent *event) override {
    QLabel::resizeEvent(event);
    setText(fontMetrics().elidedText(fullPath, Qt::ElideMiddle,
                                     contentsRect().width()));
  }

  QString fullPath;
};

} // namespace sch::app
