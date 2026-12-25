#include "DiagReport.h"

#include <QCheckBox>
#include <QClipboard>
#include <QCursor>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleOption>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>

#include <array>
#include <cstdint>

#include <SchHelpRequest.h>

#include "ContextHelp.h"
#include "PathLabel.h"

namespace sch::app::report {
namespace {

// The wording (Robert, 2026-12-17).  The forum address is the one on
// the help's Project page.
QString explanationText() {
  return QObject::tr(
      "This packages files into one ZIP file. Use it when QSchEdit shows an "
      "error or something looks wrong. You can also use it to send a "
      "schematic and the files it uses. Nothing is sent anywhere. Save the "
      "report from the window where the problem happened, before you close "
      "it: Each window keeps its own log, and it "
      "is deleted when the window closes.");
}

// F1 and, if the program offers help, a Help button: The help on
// reporting a problem (kHelpId).
void addHelp(QDialog *dlg, QDialogButtonBox *buttons) {
  const QString helpId = QString::fromLatin1(kHelpId);
  dlg->setProperty(kHelpIdProperty, helpId);
  if (!sch::core::helpAvailable()) return;

  QPushButton *help =
      buttons->addButton(QObject::tr("Help"), QDialogButtonBox::HelpRole);
  QObject::connect(help, &QPushButton::clicked, dlg,
                   [helpId]() { sch::core::requestHelp(helpId); });
}

// Where to report: The forum, by name, as a link (Robert, 2026-12-18).
constexpr const char *kForumUrl = "https://forum.qorvo.com/c/qspice/9";

// What to do with the report, as rich text: The forum's name a link.
QString afterSaveText() {
  return QObject::tr(
             "Open the ZIP file and review it, and delete any file that "
             "might hold proprietary information. Then report the problem to "
             "@RDunn on the <a href=\"%1\">Qorvo QSpice Forum</a> and ask how "
             "to send the file, or attach it to a public post. To attach it, "
             "first add .txt to the end of the file name.")
      .arg(QString::fromLatin1(kForumUrl));
}

// The saved message's dialog: Ctrl+C with nothing selected copies the
// path.
class SavedDialog : public QDialog {
public:
  SavedDialog(QWidget *parent, const QString &path)
      : QDialog(parent), nativePath(path) {}

protected:
  void keyPressEvent(QKeyEvent *event) override {
    if (event->matches(QKeySequence::Copy)) {
      const QLabel *focus = qobject_cast<const QLabel *>(focusWidget());
      if (focus == nullptr || !focus->hasSelectedText()) {
        QGuiApplication::clipboard()->setText(nativePath);
        return;
      }
    }
    QDialog::keyPressEvent(event);
  }

  QString nativePath;
};

// File Explorer in the zip's folder, the zip selected.  Elsewhere, the
// folder in the file manager.
void showInFolder(const QString &zipPath) {
#ifdef Q_OS_WIN
  QProcess explorer;
  explorer.setProgram(QStringLiteral("explorer.exe"));
  explorer.setNativeArguments(
      QStringLiteral("/select,\"%1\"").arg(QDir::toNativeSeparators(zipPath)));
  if (explorer.startDetached()) return;
  qWarning().noquote() << "Diagnostic report: File Explorer did not start";
#else
  QDesktopServices::openUrl(
      QUrl::fromLocalFile(QFileInfo(zipPath).absolutePath()));
#endif
}

// After saving (Robert, 2026-12-18): Where the report is -- on one line,
// shortened to fit -- with Show in Folder and Copy Path, then what to do
// with it.  Resizable.
void showSaved(QWidget *parent, const QString &zipPath) {
  const QString nativePath = QDir::toNativeSeparators(zipPath);

  SavedDialog dlg(parent, nativePath);
  dlg.setWindowTitle(QObject::tr("Save Diagnostic Report"));
  dlg.setSizeGripEnabled(true);

  QHBoxLayout *top  = new QHBoxLayout(&dlg);
  QLabel      *icon = new QLabel(&dlg);
  const int    size =
      dlg.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &dlg);
  icon->setPixmap(
      dlg.style()
          ->standardIcon(QStyle::SP_MessageBoxInformation, nullptr, &dlg)
          .pixmap(size, size));
  top->addWidget(icon, 0, Qt::AlignTop);

  QVBoxLayout *layout = new QVBoxLayout;
  top->addLayout(layout, 1);

  layout->addWidget(new QLabel(QObject::tr("The report was saved to:"), &dlg));
  layout->addWidget(new PathLabel(nativePath, &dlg));

  QLabel *after = new QLabel(afterSaveText(), &dlg);
  after->setTextFormat(Qt::RichText);
  after->setWordWrap(true);
  after->setTextInteractionFlags(Qt::TextBrowserInteraction);
  after->setOpenExternalLinks(true);
  // The address, while the pointer is on the link.
  QObject::connect(after, &QLabel::linkHovered, after,
                   [after](const QString &link) {
                     if (link.isEmpty()) QToolTip::hideText();
                     else QToolTip::showText(QCursor::pos(), link, after);
                   });
  layout->addSpacing(8);
  layout->addWidget(after);
  layout->addStretch(1);

  QDialogButtonBox *buttons = new QDialogButtonBox(&dlg);
  QPushButton      *show    = buttons->addButton(QObject::tr("Show in Folder"),
                                                 QDialogButtonBox::ActionRole);
  QPushButton      *copy    = buttons->addButton(QObject::tr("Copy Path"),
                                                 QDialogButtonBox::ActionRole);
  QPushButton      *ok      = buttons->addButton(QDialogButtonBox::Ok);
  ok->setDefault(true);
  addHelp(&dlg, buttons);
  QObject::connect(show, &QPushButton::clicked, &dlg,
                   [zipPath]() { showInFolder(zipPath); });
  QObject::connect(copy, &QPushButton::clicked, &dlg, [nativePath]() {
    QGuiApplication::clipboard()->setText(nativePath);
  });
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  layout->addWidget(buttons);

  // Wide enough for the whole path, if the screen allows.
  const int pathWidth = dlg.fontMetrics().horizontalAdvance(nativePath);
  dlg.resize(qBound(480, pathWidth + size + 80, 900), dlg.sizeHint().height());
  ok->setFocus();
  dlg.exec();
}

// ---------------------------------------------------------------------
// The zip.

uint32_t crc32Of(const QByteArray &data) {
  static const std::array<uint32_t, 256> table = []() {
    std::array<uint32_t, 256> t{};
    for (uint32_t n = 0; n < 256; ++n) {
      uint32_t c = n;
      for (int k = 0; k < 8; ++k)
        c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : (c >> 1);
      t[n] = c;
    }
    return t;
  }();

  uint32_t crc = 0xFFFFFFFFu;
  for (const char ch : data)
    crc = table[(crc ^ static_cast<uint8_t>(ch)) & 0xFFu] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFu;
}

// Raw deflate: The output of qCompress() is a 4-byte size, a 2-byte
// zlib header, the deflate stream, and a 4-byte checksum.
QByteArray deflated(const QByteArray &data) {
  const QByteArray zlib = qCompress(data, 9);
  if (zlib.size() < 10) return QByteArray();
  return zlib.mid(6, zlib.size() - 10);
}

void put16(QByteArray &out, uint32_t v) {
  out.append(static_cast<char>(v & 0xFFu));
  out.append(static_cast<char>((v >> 8) & 0xFFu));
}

void put32(QByteArray &out, uint32_t v) {
  put16(out, v & 0xFFFFu);
  put16(out, (v >> 16) & 0xFFFFu);
}

// MS-DOS time and date, as zip stores them.
void dosStamp(const QDateTime &when, uint32_t &time, uint32_t &date) {
  const QDate d = when.date();
  const QTime t = when.time();
  time          = static_cast<uint32_t>((t.hour() << 11) | (t.minute() << 5) |
                                        (t.second() / 2));
  date          = static_cast<uint32_t>(((qMax(d.year(), 1980) - 1980) << 9) |
                                        (d.month() << 5) | d.day());
}

// "Settings/QSchEdit.ini" twice: "Settings/QSchEdit (2).ini".
QString uniqueName(const QString &name, QList<QString> &used) {
  QString candidate = name;
  for (int n = 2; used.contains(candidate.toLower()); ++n) {
    const qsizetype slash = name.lastIndexOf(QLatin1Char('/'));
    const qsizetype dot   = name.lastIndexOf(QLatin1Char('.'));
    if (dot > slash)
      candidate =
          name.left(dot) + QStringLiteral(" (%1)").arg(n) + name.mid(dot);
    else candidate = name + QStringLiteral(" (%1)").arg(n);
  }
  used.append(candidate.toLower());
  return candidate;
}

QString defaultZipPath(const QString &programName, const QString &startFolder) {
  // The folder asked for (the schematic's), if it is there; Documents
  // otherwise.
  const QString folder =
      (!startFolder.isEmpty() && QFileInfo(startFolder).isDir())
          ? startFolder
          : QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  return QDir(folder).filePath(
      QStringLiteral("%1_Report_%2.zip")
          .arg(programName, QDateTime::currentDateTime().toString(
                                QStringLiteral("yyyy-MM-dd_HHmm"))));
}

} // namespace

bool writeZip(const QString &zipPath, const QList<Entry> &entries,
              QString &error) {
  QByteArray     out;
  QByteArray     central;
  QList<QString> used;
  uint32_t       time = 0;
  uint32_t       date = 0;
  dosStamp(QDateTime::currentDateTime(), time, date);

  int count = 0;
  for (const Entry &entry : entries) {
    QByteArray data = entry.bytes;
    if (data.isEmpty() && !entry.path.isEmpty()) {
      QFile file(entry.path);
      if (!file.open(QIODevice::ReadOnly)) {
        error =
            QObject::tr("Could not read %1: %2")
                .arg(QDir::toNativeSeparators(entry.path), file.errorString());
        return false;
      }
      data = file.readAll();
    }

    const QByteArray name =
        uniqueName(QDir::fromNativeSeparators(entry.name), used).toUtf8();
    const uint32_t crc    = crc32Of(data);
    QByteArray     packed = deflated(data);
    uint32_t       method = 8; // deflate
    if (packed.isEmpty() || packed.size() >= data.size()) {
      packed = data;
      method = 0; // stored
    }

    const uint32_t offset = static_cast<uint32_t>(out.size());
    const uint32_t flags  = 0x0800; // names in UTF-8

    // Local header.
    put32(out, 0x04034B50u);
    put16(out, 20);
    put16(out, flags);
    put16(out, method);
    put16(out, time);
    put16(out, date);
    put32(out, crc);
    put32(out, static_cast<uint32_t>(packed.size()));
    put32(out, static_cast<uint32_t>(data.size()));
    put16(out, static_cast<uint32_t>(name.size()));
    put16(out, 0);
    out.append(name);
    out.append(packed);

    // Central directory entry.
    put32(central, 0x02014B50u);
    put16(central, 20);
    put16(central, 20);
    put16(central, flags);
    put16(central, method);
    put16(central, time);
    put16(central, date);
    put32(central, crc);
    put32(central, static_cast<uint32_t>(packed.size()));
    put32(central, static_cast<uint32_t>(data.size()));
    put16(central, static_cast<uint32_t>(name.size()));
    put16(central, 0);
    put16(central, 0);
    put16(central, 0);
    put16(central, 0);
    put32(central, 0);
    put32(central, offset);
    central.append(name);
    ++count;
  }

  const uint32_t centralAt = static_cast<uint32_t>(out.size());
  out.append(central);

  // End of central directory.
  put32(out, 0x06054B50u);
  put16(out, 0);
  put16(out, 0);
  put16(out, static_cast<uint32_t>(count));
  put16(out, static_cast<uint32_t>(count));
  put32(out, static_cast<uint32_t>(central.size()));
  put32(out, centralAt);
  put16(out, 0);

  QSaveFile file(zipPath);
  if (!file.open(QIODevice::WriteOnly) || file.write(out) != out.size() ||
      !file.commit()) {
    error = QObject::tr("Could not write %1: %2")
                .arg(QDir::toNativeSeparators(zipPath), file.errorString());
    return false;
  }
  return true;
}

QString save(QWidget *parent, const QString &programName,
             const QList<Item> &items, const QString &startFolder) {
  QDialog dlg(parent);
  dlg.setWindowTitle(QObject::tr("Save Diagnostic Report"));
  dlg.setSizeGripEnabled(true);
  QVBoxLayout *layout = new QVBoxLayout(&dlg);

  QLabel *intro = new QLabel(explanationText(), &dlg);
  intro->setWordWrap(true);
  layout->addWidget(intro);

  QLabel *include = new QLabel(QObject::tr("Include:"), &dlg);
  layout->addWidget(include);

  // Text is never greyed (Robert, 2026-12-18): Grey text is hard to read.
  // Only an item that is always included has its box disabled, and its
  // label is a label of its own beside it, so the label stays black.
  //
  // Where a checkbox's text starts, from the style itself (Windows 11's
  // differs from the general measurements): That label and the notes
  // line up with it.
  QCheckBox probe(QStringLiteral("X"), &dlg);
  probe.hide();
  QStyleOptionButton probeOption;
  probeOption.initFrom(&probe);
  probeOption.text = probe.text();
  const int textLeft =
      dlg.style()
          ->subElementRect(QStyle::SE_CheckBoxContents, &probeOption, &probe)
          .left();

  QList<QCheckBox *> boxes;
  for (const Item &item : items) {
    QString label = item.label;
    if (item.recommended) label += QObject::tr(" (Recommended)");
    QCheckBox *box = new QCheckBox(&dlg);
    box->setChecked(item.checked || item.always);
    boxes.append(box);

    if (item.always) {
      box->setEnabled(false);
      box->setFixedWidth(textLeft); // the label starts where text would
      QHBoxLayout *row = new QHBoxLayout;
      row->setSpacing(0);
      row->addWidget(box);
      row->addWidget(new QLabel(label, &dlg), 1);
      layout->addLayout(row);
    } else {
      box->setText(label);
      layout->addWidget(box);
    }

    if (item.note.isEmpty()) continue;
    QLabel *note = new QLabel(item.note, &dlg);
    note->setWordWrap(true);
    note->setIndent(textLeft);
    layout->addWidget(note);
  }
  layout->addStretch(1);

  QDialogButtonBox *buttons = new QDialogButtonBox(&dlg);
  buttons->addButton(QObject::tr("Save..."), QDialogButtonBox::AcceptRole);
  buttons->addButton(QDialogButtonBox::Cancel);
  addHelp(&dlg, buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg,
                   &QDialog::reject);
  layout->addWidget(buttons);
  // Tall enough for its wrapped text at that width: sizeHint() alone
  // falls short with word-wrapped labels.
  constexpr int kWidth = 520;
  dlg.resize(kWidth, qMax(dlg.sizeHint().height(),
                          dlg.layout()->totalHeightForWidth(kWidth)));

  if (dlg.exec() != QDialog::Accepted) return QString();

  const QString zipPath = QFileDialog::getSaveFileName(
      parent, QObject::tr("Save Diagnostic Report"),
      defaultZipPath(programName, startFolder),
      QObject::tr("Zip files (*.zip)"));
  if (zipPath.isEmpty()) return QString();

  QList<Entry> entries;
  for (int i = 0; i < items.size(); ++i)
    if (boxes.at(i)->isChecked() && items.at(i).entries)
      entries.append(items.at(i).entries());

  qInfo().noquote() << "Diagnostic report:" << entries.size() << "file(s) to"
                    << QDir::toNativeSeparators(zipPath);

  QString error;
  if (!writeZip(zipPath, entries, error)) {
    QMessageBox::critical(parent, QObject::tr("Save Diagnostic Report"), error);
    return QString();
  }

  showSaved(parent, zipPath);
  return zipPath;
}

} // namespace sch::app::report
