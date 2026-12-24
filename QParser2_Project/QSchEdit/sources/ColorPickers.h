#pragma once

#include <QColor>
#include <QList>
#include <QWidget>

// The color pickers drawn into SchColorDlg's tabs: QSpice's honeycomb
// and a grid of swatches (the Swatches tab, and the Recent row).
//
// Both say which color was clicked (picked()) and outline the cell
// matching the color they are given (setCurrent()), if any.

// The HONEYCOMB QSpice's color dialogs show -- MFC's standard one: 127
// pointed-top hexagons in one large hexagon, rows of 7 up to 13 and back,
// white at the center. The colors are MFC's table, read cell by cell
// from QSpice's own dialog (Robert's screenshot, 2026-11-12) rather than
// rebuilt from a formula.
class ColorHoneycomb : public QWidget {
  Q_OBJECT

public:
  explicit ColorHoneycomb(QWidget *parent = nullptr);

  // The cell matching `color` outlined; none if no cell matches.
  void setCurrent(const QColor &color);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

signals:
  void picked(const QColor &color);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;

  // The cell at `pos`, or -1.
  int cellAt(const QPointF &pos) const;

  // A cell's center, in widget coordinates.
  QPointF centerOf(int cell) const;

  int current = -1; // the outlined cell
};

// A grid of swatches, `columns` wide. A cell with no color (an invalid
// QColor) is drawn empty and cannot be picked -- the Recent row before
// eight colors have been used.
class ColorSwatches : public QWidget {
  Q_OBJECT

public:
  ColorSwatches(const QList<QColor> &colors, int columns,
                QWidget *parent = nullptr);

  void setColors(const QList<QColor> &colors);

  // The cell matching `color` outlined; none if no cell matches.
  void setCurrent(const QColor &color);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

signals:
  void picked(const QColor &color);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;

  int   cellAt(const QPoint &pos) const;
  QRect rectOf(int cell) const;

  QList<QColor> swatches;
  int           cols    = 8;
  int           current = -1;
};
