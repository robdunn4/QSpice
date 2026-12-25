#include "SelGuideDlg.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QTableWidget>
#include <QUndoStack>
#include <QUrl>
#include <QVBoxLayout>

// Inside the block too: they bring in Qt headers of their own.
#include <ItemLib.h>
#include <ItemSym.h>
#include <ItemText.h>
#include <ItemType.h>
#include <ItemTypes.h>
#include <ProgAttr.h>
#include <SchItemBase.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"
#include "SetSymFieldCmd.h"
#include "StdValueDlg.h"

#include <LogDetail.h>
#include <cmath>

namespace {

// Where a row's part is kept: an index into SelGuideDlg::shown.
constexpr int kPartRole = Qt::UserRole + 1;

// A cell that sorts by its NUMBER, not its text ("100" after "30").
// Cells with no number sort last.
class NumberItem : public QTableWidgetItem {
public:
  NumberItem(const QString &text, bool hasNumber, double number)
      : QTableWidgetItem(text), hasNumber(hasNumber), number(number) {}

  bool operator<(const QTableWidgetItem &other) const override {
    const NumberItem *that = dynamic_cast<const NumberItem *>(&other);
    if (that == nullptr) return QTableWidgetItem::operator<(other);

    if (hasNumber != that->hasNumber) return hasNumber;
    if (!hasNumber) return false;
    return number < that->number;
  }

protected:
  bool   hasNumber = false;
  double number    = 0.0;
};

// The «type:» and the symbol's name for a component.
bool symbolInfo(const NodePtr &compNode, QString &type, QString &name) {
  if (compNode == nullptr || compNode->getEnumID() != QPI::COMP) return false;

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return false;

  const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE);
  if (typeNode == nullptr) return false;

  const ItemTypePtr typeRec =
      std::static_pointer_cast<ItemType>(typeNode->item());
  if (typeRec == nullptr) return false;

  type = sch::core::decodeQSpiceString(typeRec->text.getValue()).trimmed();

  const ItemSymPtr symRec = std::static_pointer_cast<ItemSym>(symNode->item());
  name                    = (symRec != nullptr)
                                ? sch::core::decodeQSpiceString(symRec->text.getValue()).trimmed()
                                : QString();
  return !type.isEmpty();
}

// What a component's «library» record holds, decoded: a file name, or
// embedded text starting with '|'. Empty if it has none.
QString libraryOf(const NodePtr &compNode) {
  if (compNode == nullptr) return QString();

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const NodePtr libNode = symNode->findFirstOf(QPI::LIB);
  if (libNode == nullptr) return QString();

  const ItemLibPtr lib = std::static_pointer_cast<ItemLib>(libNode->item());
  if (lib == nullptr) return QString();

  return sch::core::decodeQSpiceString(lib->libText.getValue()).trimmed();
}

} // namespace

bool SelGuideDlg::available(sch::render::SchItemBase *comp) {
  if (comp == nullptr) return false;

  QString type;
  QString name;
  if (!symbolInfo(comp->node(), type, name)) return false;
  if (StdValueDlg::valueNode(comp->node()) == nullptr) return false;

  // Offered whenever the record names a library, as QSpice does -- what
  // the library holds is found out on opening -- or embeds one (ours).
  return SelGuide::hasGuide(type) && !libraryOf(comp->node()).isEmpty();
}

bool SelGuideDlg::choosePart(QWidget *parent, QUndoStack *stack,
                             sch::render::SchItemBase *comp,
                             const QString            &schematicDir) {
  if (stack == nullptr || comp == nullptr) return false;

  QString type;
  QString name;
  if (!symbolInfo(comp->node(), type, name)) return false;

  const NodePtr node = StdValueDlg::valueNode(comp->node());
  if (node == nullptr) return false;

  // The library first: nothing to offer is QSpice's message, not an
  // empty guide.
  SelGuide::PartSet library;
  QString           problem;
  if (!SelGuide::readLibrary(libraryOf(comp->node()), type, schematicDir,
                             library, problem)) {
    qWarning().noquote() << "Selection Guide:" << problem << "| library"
                         << sch::app::logdetail::quoted(libraryOf(comp->node()))
                         << "| type" << type << "| folder" << schematicDir;
    QMessageBox::critical(parent, tr("Selection Guide"), problem);
    return false;
  }

  const ItemTextPtr text = std::static_pointer_cast<ItemText>(node->item());
  if (text == nullptr) return false;

  // A Programmable Attribute ("Value=<10k>Resistor Value") opens the
  // dialog at its VALUE alone.
  const QString content = sch::core::decodeQSpiceString(text->text.getValue());
  const sch::progattr::ProgAttr attr = sch::progattr::parse(content);
  const QString current = attr.isProgrammable() ? attr.value : content;

  SelGuideDlg dlg(type, current, library, parent);
  if (dlg.exec() != QDialog::Accepted) return false;

  const QString chosen = dlg.partName();
  if (chosen.isEmpty() || chosen == content.trimmed()) return false;

  // The pick REPLACES the attribute, Programmable or not -- as QSpice
  // does: a Programmable Attribute becomes the plain value chosen. Only
  // what the dialog opens with is the attribute's value alone.
  const QString after = chosen;

  stack->push(new SetSymFieldCmd(node, SetSymFieldCmd::Field::TextContent,
                                 content, after, comp));
  return true;
}

SelGuideDlg::SelGuideDlg(const QString &symType_, const QString &current_,
                         const SelGuide::PartSet &library_, QWidget *parent)
    : QDialog(parent), symType(symType_), current(current_.trimmed()),
      library(library_) {
  buildUi();
}

void SelGuideDlg::buildUi() {
  setWindowFlag(Qt::WindowContextHelpButtonHint, false);
  setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(this);

  // --- The fields above the table.
  QFormLayout *fields = new QFormLayout();

  searchEdit = new QLineEdit(this);
  searchEdit->setClearButtonEnabled(true);
  searchEdit->setPlaceholderText(tr("Part number or maker; * and ? allowed"));
  fields->addRow(tr("Part Number Search:"), searchEdit);

  if (SelGuide::hasGateVoltage(symType)) {
    gateEdit = new QLineEdit(this);
    gateEdit->setPlaceholderText(tr("Rated"));
    gateEdit->setToolTip(
        tr("Gate drive in volts (\"10\", \"4.5\"). Given, the Rds(on) of\n"
           "each VDMOS part is estimated from its model at that\n"
           "drive; empty, the rated Rds(on) is shown."));
    fields->addRow(tr("Gate Voltage:"), gateEdit);
  }

  layout->addLayout(fields);

  // --- The table and the model text, split so either can be enlarged.
  QSplitter *split = new QSplitter(Qt::Vertical, this);

  table = new QTableWidget(split);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->verticalHeader()->setVisible(false);
  table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() +
                                                 6); // compact rows
  table->setShowGrid(false);
  table->setAlternatingRowColors(false);
  table->setSortingEnabled(false);
  // Every column can be dragged, the last included -- a STRETCHED last
  // section cannot be. fitColumns() makes them fill the width instead.
  table->horizontalHeader()->setStretchLastSection(false);
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setSectionsClickable(true);

  details = new QPlainTextEdit(split);
  details->setReadOnly(true);
  details->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  details->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

  split->addWidget(table);
  split->addWidget(details);
  split->setStretchFactor(0, 3);
  split->setStretchFactor(1, 1);
  layout->addWidget(split, 1);

  // --- The buttons: links on the left, Cancel and OK on the right.
  QHBoxLayout *buttons = new QHBoxLayout();
  infoBtn              = new QPushButton(tr("More Info"), this);
  buyBtn               = new QPushButton(tr("Buy Now"), this);
  buttons->addWidget(infoBtn);
  buttons->addWidget(buyBtn);
  buttons->addStretch();

  QDialogButtonBox *box = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, box, QStringLiteral("selection.guide"));
  okBtn = box->button(QDialogButtonBox::Ok);
  buttons->addWidget(box);
  layout->addLayout(buttons);

  connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);

  connect(infoBtn, &QPushButton::clicked, this, [this]() {
    if (const SelGuide::Part *part = chosenPart())
      QDesktopServices::openUrl(QUrl(SelGuide::moreInfoUrl(*part)));
  });
  connect(buyBtn, &QPushButton::clicked, this, [this]() {
    if (const SelGuide::Part *part = chosenPart())
      QDesktopServices::openUrl(QUrl(SelGuide::buyNowUrl(*part)));
  });

  connect(table, &QTableWidget::itemSelectionChanged, this,
          [this]() { updateDetails(); });
  connect(table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
    if (chosenPart() != nullptr) accept();
  });

  // Sorting by a heading's click, numerically for the ratings. The
  // header itself flips the indicator -- a new column ascending, the same
  // column the other way -- and says so; the rows follow it.
  table->horizontalHeader()->setSortIndicatorShown(true);
  table->horizontalHeader()->setSortIndicator(-1,
                                              Qt::AscendingOrder); // file order
  connect(table->horizontalHeader(), &QHeaderView::sortIndicatorChanged, this,
          [this](int section, Qt::SortOrder order) {
            if (section < 0) return;
            table->sortItems(section, order);

            const QList<QTableWidgetItem *> sel = table->selectedItems();
            if (!sel.isEmpty()) table->scrollToItem(sel.first());
          });

  connect(searchEdit, &QLineEdit::textChanged, this,
          [this](const QString &) { fillTable(); });
  if (gateEdit != nullptr)
    connect(gateEdit, &QLineEdit::textChanged, this,
            [this](const QString &) { fillTable(); });

  updateTitle();
  fillTable();

  table->setFocus();

  // Room for the columns as QSpice sizes its own, and never narrower
  // than the title.
  resize(qMax(600, titleWidth()), 420);
  setMinimumWidth(titleWidth());
}

void SelGuideDlg::updateTitle() {
  // Which file opened, in full: one beside the schematic hides QSpice's
  // of the same name.
  QString title = SelGuide::titleFor(symType, library);
  if (!library.path.isEmpty())
    title += QStringLiteral(" - ") + QDir::toNativeSeparators(library.path);
  setWindowTitle(title);
}

bool SelGuideDlg::cellValue(const SelGuide::Part   &part,
                            const SelGuide::Column &column,
                            double                 &value) const {
  // Rds(on) at the given gate drive, for a VDMOS part with what it takes.
  if (column.param == QLatin1String("ron") && gateEdit != nullptr &&
      part.type == QLatin1String("VDMOS")) {
    double vgs = 0.0;
    double kp  = 0.0;
    double vto = 0.0;

    if (StdValueDlg::parseValue(gateEdit->text(), vgs) &&
        part.number(QStringLiteral("kp"), kp) &&
        part.number(QStringLiteral("vto"), vto) && kp > 0.0) {
      const double overdrive = std::abs(vgs) - std::abs(vto);

      if (overdrive > 0.0) {
        double rs = 0.0;
        double rd = 0.0;
        part.number(QStringLiteral("rs"), rs);
        part.number(QStringLiteral("rd"), rd);

        value = rs + rd + 1.0 / (kp * overdrive);
        return true;
      }
    }
  }

  return part.number(column.param, value);
}

void SelGuideDlg::fillTable() {
  const QString keep = (chosenPart() != nullptr)
                           ? chosenPart()->name
                           : current; // re-select after refilling

  columns.clear();
  shown.clear();

  const SelGuide::PartSet &set = library;
  columns                      = SelGuide::columnsFor(symType, set);

  QStringList headers = {tr("P/N"), tr("Manufacturer")};
  for (const SelGuide::Column &column : columns) headers.append(column.header);

  const QString filter = searchEdit->text().trimmed();

  // The search as a wildcard pattern found ANYWHERE in the part number
  // or maker -- "*text*": "3V6" finds MM3Z3V6T1G, and "MM3Z*V1" finds
  // MM3Z5V1T1G and MM3Z9V1T1G. '*' is any run of characters, '?' any one.
  // Ignores case.
  const QRegularExpression pattern(
      QRegularExpression::wildcardToRegularExpression(
          filter, QRegularExpression::UnanchoredWildcardConversion),
      QRegularExpression::CaseInsensitiveOption);

  for (const SelGuide::Part &part : set.parts) {
    if (!SelGuide::partFits(symType, part)) continue;
    if (!filter.isEmpty() && !pattern.match(part.name).hasMatch() &&
        !pattern.match(part.maker).hasMatch())
      continue;
    shown.append(&part);
  }

  const int sortSection = table->horizontalHeader()->sortIndicatorSection();
  const Qt::SortOrder sortOrder =
      table->horizontalHeader()->sortIndicatorOrder();

  table->clear();
  table->setColumnCount(static_cast<int>(headers.size()));
  table->setHorizontalHeaderLabels(headers);
  table->setRowCount(static_cast<int>(shown.size()));

  int selectRow = -1;

  for (int row = 0; row < shown.size(); ++row) {
    const SelGuide::Part &part = *shown.at(row);

    QTableWidgetItem *name = new QTableWidgetItem(part.name);
    name->setData(kPartRole, row);
    table->setItem(row, 0, name);

    QTableWidgetItem *maker = new QTableWidgetItem(part.maker);
    maker->setTextAlignment(Qt::AlignCenter);
    table->setItem(row, 1, maker);

    for (int col = 0; col < columns.size(); ++col) {
      const SelGuide::Column &column = columns.at(col);

      double        value = 0.0;
      const bool    has   = cellValue(part, column, value);
      const QString text =
          has ? QString::number(value * column.scale, 'f', column.decimals)
              : QString();

      NumberItem *item = new NumberItem(text, has, value);
      item->setTextAlignment(Qt::AlignCenter);
      table->setItem(row, col + 2, item);
    }

    if (selectRow < 0 && part.name.compare(keep, Qt::CaseInsensitive) == 0)
      selectRow = row;
  }

  if (sortSection >= 0) table->sortItems(sortSection, sortOrder);

  // Sized to the contents only when the COLUMNS change (opening, another
  // Type): a search or a gate voltage keeps the widths as they are,
  // dragged ones included.
  const QString layoutKey = headers.join(QLatin1Char('|'));
  if (layoutKey != columnsLayout) {
    columnsLayout = layoutKey;

    table->resizeColumnsToContents();
    for (int col = 0; col < table->columnCount(); ++col)
      table->setColumnWidth(col, table->columnWidth(col) + 24);
    fitColumns();
  }

  // The part kept, or the first row.
  int visualRow = -1;
  for (int row = 0; row < table->rowCount() && selectRow >= 0; ++row) {
    const QTableWidgetItem *item = table->item(row, 0);
    if (item != nullptr && item->data(kPartRole).toInt() == selectRow)
      visualRow = row;
  }

  if (visualRow < 0 && table->rowCount() > 0 && filter.isEmpty() == false)
    visualRow = 0;

  if (visualRow >= 0) {
    table->selectRow(visualRow);
    table->scrollToItem(table->item(visualRow, 0),
                        QAbstractItemView::PositionAtCenter);
  }

  updateDetails();
}

void SelGuideDlg::fitColumns() {
  if (table == nullptr || table->columnCount() == 0) return;

  // Not before the dialog is shown: until then the table has no real
  // width, and scaling to it would crush every column to its minimum and
  // lose the proportions the contents gave them.
  if (!isVisible()) return;

  QHeaderView *header = table->horizontalHeader();
  const int    avail  = table->viewport()->width();
  if (avail <= 0) return;

  int total = 0;
  for (int col = 0; col < table->columnCount(); ++col)
    total += header->sectionSize(col);
  if (total <= 0 || total == avail) return;

  // Every column scaled by the same factor, so the proportions -- the
  // user's, once a column has been dragged -- are kept. The last takes
  // what rounding leaves, so the row is exactly as wide as the table.
  const double factor  = static_cast<double>(avail) / total;
  const int    minimum = header->minimumSectionSize();

  int used = 0;
  for (int col = 0; col < table->columnCount() - 1; ++col) {
    const int width =
        qMax(minimum, static_cast<int>(header->sectionSize(col) * factor));
    header->resizeSection(col, width);
    used += width;
  }
  header->resizeSection(table->columnCount() - 1, qMax(minimum, avail - used));
}

void SelGuideDlg::resizeEvent(QResizeEvent *event) {
  QDialog::resizeEvent(event);
  fitColumns();
}

void SelGuideDlg::showEvent(QShowEvent *event) {
  QDialog::showEvent(event);
  fitColumns(); // the table's real width is known only once shown
}

const SelGuide::Part *SelGuideDlg::partAt(int row) const {
  const QTableWidgetItem *item = table->item(row, 0);
  if (item == nullptr) return nullptr;

  bool      ok    = false;
  const int index = item->data(kPartRole).toInt(&ok);
  if (!ok || index < 0 || index >= shown.size()) return nullptr;

  return shown.at(index);
}

const SelGuide::Part *SelGuideDlg::chosenPart() const {
  if (table == nullptr) return nullptr;

  const QList<QTableWidgetItem *> sel = table->selectedItems();
  if (sel.isEmpty()) return nullptr;

  return partAt(sel.first()->row());
}

void SelGuideDlg::updateDetails() {
  const SelGuide::Part *part = chosenPart();

  details->setPlainText(part != nullptr ? part->text : QString());

  // Links need a maker: the generic part has nowhere to point.
  const bool linked = (part != nullptr) && !part->maker.isEmpty();
  infoBtn->setEnabled(linked);
  buyBtn->setEnabled(linked);
  okBtn->setEnabled(part != nullptr);
}

QString SelGuideDlg::partName() const {
  const SelGuide::Part *part = chosenPart();
  return (part != nullptr) ? part->name : QString();
}

int SelGuideDlg::titleWidth() const {
  // As StdValueDlg's: the title's text in the dialog's font, plus room
  // for the icon and the close button.
  const QFontMetrics metrics(font());
  constexpr int      kCaptionExtras = 32 + 46 + 40;
  return metrics.horizontalAdvance(windowTitle()) + kCaptionExtras;
}
