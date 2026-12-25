#include "ComponentBar.h"

#include <QContextMenuEvent>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QImage>
#include <QMenu>
#include <QPainter>
#include <QToolButton>

#include <ItemTree.h>
#include <SchItemText.h>
#include <SchTreeBuilder.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "SchBuiltIns.h"
#include "SchClpbrd.h"

namespace SchTreeBuilder = sch::render::SchTreeBuilder;
using sch::render::SchItemText;

namespace {

// The sizes each picture is drawn at: the toolbar's 24 and what a
// scaled screen asks for.
constexpr int kIconSizes[] = {16, 24, 32, 48};

// The lightest a line may stay dark at, on a dark toolbar (HSL, 0-255):
// lighter than toolicons::onMenu()'s, as a symbol's thin lines need it.
constexpr int kDarkMinLightness = 185;

// The air around a symbol, as a fraction of its larger side.
constexpr double kIconMargin = 1.08;

// `element` -- a built-ins entry -- drawn `size` pixels square, its
// texts (designator, value) left out: at toolbar size they are noise.
// Lightened where a dark palette would hide it.
QPixmap drawEntry(const NodePtr &element, int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  // A COPY, as every use of the library is.
  const NodePtr copy = SchClpbrd::cloneSubtree(element);
  if (copy == nullptr) return pixmap;

  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(QPI::SCH));
  const NodePtr root = tree.root();
  if (root == nullptr) return pixmap;
  root->addLast(copy);

  QGraphicsScene scene;
  for (QGraphicsItem *item : SchTreeBuilder::buildTopLevelItems(tree))
    scene.addItem(item);

  for (QGraphicsItem *item : scene.items())
    if (dynamic_cast<SchItemText *>(item) != nullptr) item->setVisible(false);

  // Fitted to what is drawn: the shapes without their texts.
  QRectF bounds;
  for (QGraphicsItem *item : scene.items()) {
    if (!item->isVisible() || !item->childItems().isEmpty()) continue;
    bounds |= item->sceneBoundingRect();
  }
  if (bounds.isEmpty()) bounds = scene.itemsBoundingRect();
  if (bounds.isEmpty()) return pixmap;

  const double  side = std::max(bounds.width(), bounds.height()) * kIconMargin;
  const QPointF center = bounds.center();
  const QRectF  source(center.x() - side / 2.0, center.y() - side / 2.0, side,
                       side);

  {
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // The schematic's Y-flip: up is up, as the symbol is placed.
    painter.translate(0.0, size);
    painter.scale(1.0, -1.0);
    scene.render(&painter, QRectF(0.0, 0.0, size, size), source);
  }

  if (!dark) return pixmap;

  // Each dark color lightened, its hue kept, so it shows on the bar.
  QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); ++y) {
    for (int x = 0; x < image.width(); ++x) {
      const QColor color = image.pixelColor(x, y).toHsl();
      if (color.alpha() == 0 || color.lightness() >= kDarkMinLightness)
        continue;
      QColor shown;
      shown.setHsl(color.hslHue(), color.hslSaturation(), kDarkMinLightness,
                   color.alpha());
      image.setPixelColor(x, y, shown);
    }
  }
  return QPixmap::fromImage(image);
}

// The tooltip and list text for a symbol: its description, or its name.
QString entryText(const SchBuiltIns::Entry &entry) {
  return entry.displayName();
}

} // namespace

ComponentBar::ComponentBar(QWidget *parent) : QToolBar(parent) {
  setWindowTitle(tr("Components"));
  setObjectName(QStringLiteral("compTbar"));
}

void ComponentBar::setPlaceHandler(
    std::function<void(const QString &groupName, int index)> handler) {
  place = std::move(handler);
}

void ComponentBar::rebuild() {
  // Each button goes with the action holding it; its list with it.
  for (const Button &entry : buttons) {
    removeAction(entry.action);
    delete entry.action;
  }
  buttons.clear();

  const qsizetype count = static_cast<qsizetype>(std::strlen(kKeys));
  for (qsizetype i = 0; i < count; ++i) {
    const QChar               key   = QLatin1Char(kKeys[i]);
    const SchBuiltIns::Group *group = SchBuiltIns::groupNamed(QString(key));
    if (group == nullptr || group->entries.isEmpty()) continue;

    Button entry;
    entry.key    = key;
    entry.button = new QToolButton(this);
    entry.button->setPopupMode(QToolButton::MenuButtonPopup);
    entry.button->setAutoRaise(true);
    entry.button->setFocusPolicy(Qt::NoFocus);
    entry.button->installEventFilter(this);
    entry.menu = new QMenu(entry.button);
    entry.button->setMenu(entry.menu);
    entry.action = addWidget(entry.button);

    connect(entry.button, &QToolButton::clicked, this, [this, key]() {
      const Button *clicked = find(key);
      if (clicked != nullptr && place) place(QString(key), clicked->current);
    });

    buttons.append(entry);
  }

  refreshIcons();
}

void ComponentBar::refreshIcons() {
  const bool dark = palette().color(QPalette::Window).lightness() < 128;

  for (Button &entry : buttons) {
    const SchBuiltIns::Group *group =
        SchBuiltIns::groupNamed(QString(entry.key));
    entry.icons.clear();
    if (group == nullptr) continue;

    for (const SchBuiltIns::Entry &symbol : group->entries) {
      QIcon icon;
      for (const int size : kIconSizes)
        icon.addPixmap(drawEntry(symbol.element, size, dark));
      entry.icons.append(icon);
    }

    entry.current =
        std::clamp(entry.current, 0, static_cast<int>(entry.icons.size()) - 1);
    fillMenu(entry);
    showCurrent(entry);
  }
}

void ComponentBar::showCurrent(Button &entry) {
  const SchBuiltIns::Group *group = SchBuiltIns::groupNamed(QString(entry.key));
  if (group == nullptr || entry.current >= group->entries.size()) return;

  // With the group's key as Keyboard Shortcuts has it, if it has one.
  entry.button->setIcon(entry.icons.value(entry.current));
  const QString text = entryText(group->entries.at(entry.current));
  entry.button->setToolTip(
      group->keys.isEmpty()
          ? text
          : tr("%1 (%2)").arg(
                text, group->keys.first().toString(QKeySequence::NativeText)));
}

void ComponentBar::fillMenu(Button &entry) {
  entry.menu->clear();

  const SchBuiltIns::Group *group = SchBuiltIns::groupNamed(QString(entry.key));
  if (group == nullptr) return;

  const QChar key = entry.key;
  for (int index = 0; index < group->entries.size(); ++index) {
    QAction *act = entry.menu->addAction(entry.icons.value(index),
                                         entryText(group->entries.at(index)));
    connect(act, &QAction::triggered, this, [this, key, index]() {
      Button *picked = find(key);
      if (picked == nullptr) return;
      picked->current = index;
      showCurrent(*picked);
      if (place) place(QString(key), index);
    });
  }
}

void ComponentBar::refreshTips() {
  for (Button &entry : buttons) showCurrent(entry);
}

ComponentBar::Button *ComponentBar::find(QChar key) {
  for (Button &entry : buttons)
    if (entry.key == key) return &entry;
  return nullptr;
}

bool ComponentBar::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() != QEvent::ContextMenu)
    return QToolBar::eventFilter(watched, event);

  QToolButton *button = qobject_cast<QToolButton *>(watched);
  if (button == nullptr) return QToolBar::eventFilter(watched, event);

  button->showMenu();
  return true;
}
