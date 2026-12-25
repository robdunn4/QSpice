#include "ClipInspectDlg.h"

#include <QtGlobal> // Q_OS_WIN, needed before the test below

#ifdef Q_OS_WIN
// NOMINMAX: windows.h otherwise defines min() and max() as macros.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h> // the clipboard's native formats
#endif

#include <LogDetail.h>
#include <QApplication>
#include <QBuffer>
#include <QByteArray>
#include <QClipboard>
#include <QColor>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMessageBox>
#include <QMimeData>
#include <QPair>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QThread>
#include <QVBoxLayout>

#include "SchClpbrd.h"

namespace ClipInspectDlg {
namespace {

// One clipboard format, as it was when the dialog opened.
struct Format {
  QString    source;  // "Qt" (what QMimeData offers) or "Windows" (native)
  QString    name;    // "text/plain", "CF_DIB (8)"
  QString    size;    // as shown: "2,510 bytes", "640 x 480 image"
  QByteArray bytes;   // what Save All writes; empty for nothing to write
  QString    fileExt; // "bin", "png", "emf"
};

// The formats Qt offers.  An image's bytes do not come through data() --
// it is a QImage, from imageData() -- so it is saved as a PNG.
QList<Format> qtFormats(const QMimeData *mimeData) {
  QList<Format> formats;
  if (mimeData == nullptr) return formats;

  for (const QString &name : mimeData->formats()) {
    Format format{QStringLiteral("Qt"), name, QString(), mimeData->data(name),
                  QStringLiteral("bin")};
    format.size = QObject::tr("%L1 bytes").arg(format.bytes.size());
    formats.append(format);
  }

  if (mimeData->hasImage()) {
    const QImage image = qvariant_cast<QImage>(mimeData->imageData());
    QByteArray   png;
    QBuffer      buffer(&png);
    if (!image.isNull() && buffer.open(QIODevice::WriteOnly) &&
        image.save(&buffer, "PNG"))
      formats.append({QStringLiteral("Qt"), QObject::tr("image (as PNG)"),
                      QObject::tr("%1 x %2 image, %L3 bytes as PNG")
                          .arg(image.width())
                          .arg(image.height())
                          .arg(png.size()),
                      png, QStringLiteral("png")});
  }
  return formats;
}

#ifdef Q_OS_WIN

// A native format's name: the standard ones by their CF_ names, the
// registered ones by the name they were registered under.
QString nativeName(UINT id) {
  static const QList<QPair<UINT, const char *>> kStandard = {
      {CF_TEXT, "CF_TEXT"},
      {CF_BITMAP, "CF_BITMAP"},
      {CF_METAFILEPICT, "CF_METAFILEPICT"},
      {CF_SYLK, "CF_SYLK"},
      {CF_DIF, "CF_DIF"},
      {CF_TIFF, "CF_TIFF"},
      {CF_OEMTEXT, "CF_OEMTEXT"},
      {CF_DIB, "CF_DIB"},
      {CF_PALETTE, "CF_PALETTE"},
      {CF_PENDATA, "CF_PENDATA"},
      {CF_RIFF, "CF_RIFF"},
      {CF_WAVE, "CF_WAVE"},
      {CF_UNICODETEXT, "CF_UNICODETEXT"},
      {CF_ENHMETAFILE, "CF_ENHMETAFILE"},
      {CF_HDROP, "CF_HDROP"},
      {CF_LOCALE, "CF_LOCALE"},
      {CF_DIBV5, "CF_DIBV5"},
      {CF_OWNERDISPLAY, "CF_OWNERDISPLAY"},
      {CF_DSPTEXT, "CF_DSPTEXT"},
      {CF_DSPBITMAP, "CF_DSPBITMAP"},
      {CF_DSPMETAFILEPICT, "CF_DSPMETAFILEPICT"},
      {CF_DSPENHMETAFILE, "CF_DSPENHMETAFILE"},
  };
  for (const QPair<UINT, const char *> &entry : kStandard)
    if (entry.first == id)
      return QStringLiteral("%1 (%2)").arg(QLatin1String(entry.second)).arg(id);

  wchar_t   buffer[256] = {0};
  const int length      = GetClipboardFormatNameW(id, buffer, 256);
  if (length > 0)
    return QStringLiteral("%1 (%2)")
        .arg(QString::fromWCharArray(buffer, length))
        .arg(id);
  return QStringLiteral("(%1)").arg(id);
}

// Every format on the Windows clipboard, with its bytes where it has
// any: memory formats as they are, an enhanced metafile as an .emf.
// GDI handles (a bitmap, a palette) and owner-display formats are listed
// without bytes.
QList<Format> nativeFormats() {
  QList<Format> formats;

  // Another program may have the clipboard open for a moment.
  bool opened = false;
  for (int attempt = 0; attempt < 5 && !opened; ++attempt) {
    opened = OpenClipboard(nullptr) != 0;
    if (!opened) QThread::msleep(20);
  }
  if (!opened) {
    formats.append({QStringLiteral("Windows"),
                    QObject::tr("(the clipboard could not be opened)"),
                    QString(), QByteArray(), QString()});
    return formats;
  }

  for (UINT id = EnumClipboardFormats(0); id != 0;
       id      = EnumClipboardFormats(id)) {
    Format format{QStringLiteral("Windows"), nativeName(id), QString(),
                  QByteArray(), QStringLiteral("bin")};

    const bool gdiHandle = id == CF_BITMAP || id == CF_PALETTE ||
                           id == CF_DSPBITMAP || id == CF_DSPENHMETAFILE ||
                           id == CF_OWNERDISPLAY;
    const HANDLE data = gdiHandle ? nullptr : GetClipboardData(id);

    if (gdiHandle) {
      format.size = QObject::tr("(a handle: no bytes)");
    } else if (data == nullptr) {
      format.size = QObject::tr("(no data)");
    } else if (id == CF_ENHMETAFILE) {
      const HENHMETAFILE emf  = static_cast<HENHMETAFILE>(data);
      const UINT         size = GetEnhMetaFileBits(emf, 0, nullptr);
      format.bytes.resize(static_cast<qsizetype>(size));
      if (size > 0)
        GetEnhMetaFileBits(emf, size,
                           reinterpret_cast<BYTE *>(format.bytes.data()));
      format.fileExt = QStringLiteral("emf");
      format.size    = QObject::tr("%L1 bytes").arg(size);
    } else {
      const SIZE_T size = GlobalSize(data);
      const void  *lock = (size > 0) ? GlobalLock(data) : nullptr;
      if (lock != nullptr) {
        format.bytes = QByteArray(static_cast<const char *>(lock),
                                  static_cast<qsizetype>(size));
        GlobalUnlock(data);
      }
      format.size = QObject::tr("%L1 bytes").arg(static_cast<qint64>(size));
    }
    formats.append(format);
  }

  CloseClipboard();
  return formats;
}

#else

QList<Format> nativeFormats() { return {}; }

#endif

// What Paste makes of the clipboard, in a sentence.
QString verdict(const SchClpbrd::ClipContent &content) {
  using Kind = SchClpbrd::ClipContent::Kind;

  switch (content.kind) {
  case Kind::Records: {
    const int count =
        content.tree.empty()
            ? 0
            : static_cast<int>(content.tree.root()->children().size());
    return QObject::tr("Paste would place %n item(s).", nullptr, count);
  }
  case Kind::Image:
    if (!content.files.isEmpty())
      return QObject::tr("%n file(s) copied in File Explorer: Paste places "
                         "the pictures among them.",
                         nullptr, static_cast<int>(content.files.size()));
    if (!content.svg.isEmpty())
      return QObject::tr("An SVG picture: Paste places it, kept as vectors.");
    if (!content.encoded.isEmpty())
      return QObject::tr("A picture with its own file bytes: Paste keeps "
                         "them as they are.");
    return QObject::tr("A picture: Paste places it, stored as PNG.");
  case Kind::Unreadable:
    return content.problem.isEmpty()
               ? QObject::tr("Text that is not QSpice records.")
               : QObject::tr("QSpice records that could not be read: %1")
                     .arg(content.problem);
  case Kind::Nothing:
    break;
  }
  return QObject::tr("Nothing Paste can use.");
}

// The details as text: when, the owner, the verdict, and the formats.
QString detailsText(const QString &owner, const QString &paste,
                    const QList<Format> &formats) {
  QString text = QObject::tr("Clipboard inspected %1\n")
                     .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
  text += QObject::tr("Owner: %1\n")
              .arg(owner.isEmpty() ? QObject::tr("(unknown)") : owner);
  text += QObject::tr("Paste: %1\n").arg(paste);
  text += QObject::tr("Formats:\n");
  for (const Format &format : formats)
    text += QStringLiteral("  %1  %2  %3\n")
                .arg(format.source, format.name, format.size);
  return text;
}

// A format's name made safe for a file name: "text/plain" -> "text_plain".
QString fileNameFor(const QString &name) {
  return sch::app::logdetail::safeFileName(name);
}

// Asks for the folder to save in: a path typed (or pasted) on the line,
// or chosen with Browse.  A folder that does not exist is made, parents
// and all -- Windows' folder picker cannot name a new one.  Empty if
// canceled, or if the folder could not be made.  The last folder is
// offered again, for as long as QSchEdit runs.
QString askFolder(QWidget *parent) {
  static QString lastFolder =
      QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
          .filePath(QStringLiteral("ClipDumps"));

  QDialog box(parent);
  box.setWindowTitle(QObject::tr("Save Clipboard Formats To"));
  box.setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(&box);
  layout->addWidget(
      new QLabel(QObject::tr("Folder (made if it does not exist):"), &box));

  QHBoxLayout *row = new QHBoxLayout();
  QLineEdit   *pathEdit =
      new QLineEdit(QDir::toNativeSeparators(lastFolder), &box);
  QPushButton *browseBtn = new QPushButton(QObject::tr("Browse..."), &box);
  row->addWidget(pathEdit, 1);
  row->addWidget(browseBtn);
  layout->addLayout(row);

  QObject::connect(browseBtn, &QPushButton::clicked, &box, [&box, pathEdit]() {
    const QString chosen = QFileDialog::getExistingDirectory(
        &box, QObject::tr("Save Clipboard Formats To"), pathEdit->text());
    if (!chosen.isEmpty()) pathEdit->setText(QDir::toNativeSeparators(chosen));
  });

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &box);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &box,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &box,
                   &QDialog::reject);
  layout->addWidget(buttons);

  box.resize(560, box.sizeHint().height());
  if (box.exec() != QDialog::Accepted) return QString();

  const QString folder =
      QDir::cleanPath(QDir::fromNativeSeparators(pathEdit->text().trimmed()));
  if (folder.isEmpty() || folder == QLatin1String(".")) return QString();

  if (!QDir().mkpath(folder)) {
    QMessageBox::critical(parent, QObject::tr("Save All"),
                          QObject::tr("The folder could not be made:\n\n%1")
                              .arg(QDir::toNativeSeparators(folder)));
    return QString();
  }

  lastFolder = folder;
  return folder;
}

// Writes every format that has bytes, and details.txt, to a folder the
// user picks.  The names share a time stamp, so a second dump never
// overwrites a first.
void saveAll(QWidget *parent, const QList<Format> &formats,
             const QString &details, QLabel *statusLbl) {
  const QString folder = askFolder(parent);
  if (folder.isEmpty()) return;

  const QString stamp =
      QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
  const QDir dir(folder);

  QList<QPair<QString, QByteArray>> files;
  for (const Format &format : formats) {
    if (format.bytes.isEmpty()) continue;
    files.append({QStringLiteral("Clip_%1_%2_%3.%4")
                      .arg(stamp, format.source, fileNameFor(format.name),
                           format.fileExt),
                  format.bytes});
  }
  files.append(
      {QStringLiteral("Clip_%1_details.txt").arg(stamp), details.toUtf8()});

  QStringList failed;
  for (const QPair<QString, QByteArray> &file : files) {
    QFile out(dir.filePath(file.first));
    if (out.open(QIODevice::WriteOnly) &&
        out.write(file.second) == file.second.size())
      continue;
    failed.append(file.first);
  }

  if (!failed.isEmpty()) {
    QMessageBox::critical(parent, QObject::tr("Save All"),
                          QObject::tr("These files could not be written in "
                                      "%1:\n\n%2")
                              .arg(QDir::toNativeSeparators(folder),
                                   failed.join(QLatin1Char('\n'))));
    return;
  }

  statusLbl->setText(QObject::tr("Saved %n file(s) to %1.", nullptr,
                                 static_cast<int>(files.size()))
                         .arg(QDir::toNativeSeparators(folder)));
}

} // namespace

void show(QWidget *parent, const SchClpbrd::ClipContent &content) {
  // Everything taken now: The dialog shows, and Save All writes, the
  // clipboard as it was when the dialog opened.
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  QList<Format>    formats  = qtFormats(mimeData);
  formats += nativeFormats();
  const QString text    = (mimeData != nullptr) ? mimeData->text() : QString();
  const QString owner   = SchClpbrd::clipboardOwnerName();
  const QString paste   = verdict(content);
  const QString details = detailsText(owner, paste, formats);

  QDialog box(parent);
  box.setWindowTitle(QObject::tr("Inspect Clipboard (Debug)"));
  box.setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(&box);

  QLabel *pasteLbl = new QLabel(QObject::tr("Paste: %1").arg(paste), &box);
  pasteLbl->setWordWrap(true);
  pasteLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(pasteLbl);

  QLabel *ownerLbl =
      new QLabel(QObject::tr("Owner: %1")
                     .arg(owner.isEmpty() ? QObject::tr("(unknown)") : owner),
                 &box);
  ownerLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(ownerLbl);

  QSplitter *splitter = new QSplitter(Qt::Vertical, &box);
  layout->addWidget(splitter, 1);

  // The formats, Qt's and then Windows' own, and their sizes.
  QTableWidget *table =
      new QTableWidget(static_cast<int>(formats.size()), 3, splitter);
  table->setHorizontalHeaderLabels(
      {QObject::tr("From"), QObject::tr("Format"), QObject::tr("Size")});
  table->verticalHeader()->setVisible(false);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->horizontalHeader()->setSectionResizeMode(
      0, QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  table->horizontalHeader()->setSectionResizeMode(
      2, QHeaderView::ResizeToContents);
  for (int row = 0; row < formats.size(); ++row) {
    const Format &format = formats.at(row);
    table->setItem(row, 0, new QTableWidgetItem(format.source));
    table->setItem(row, 1, new QTableWidgetItem(format.name));
    table->setItem(row, 2, new QTableWidgetItem(format.size));
  }

  // The whole text, the failing line marked and the cursor put on it.
  QPlainTextEdit *textBox = new QPlainTextEdit(splitter);
  textBox->setReadOnly(true);
  textBox->setLineWrapMode(QPlainTextEdit::NoWrap);
  textBox->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  textBox->setPlainText(text);
  if (content.line > 0) {
    const QTextBlock block =
        textBox->document()->findBlockByNumber(content.line - 1);
    if (block.isValid()) {
      QTextEdit::ExtraSelection mark;
      // Black on the light mark, whatever the palette's text: Windows'
      // dark apps would make it white.
      mark.format.setBackground(QColor(255, 220, 160));
      mark.format.setForeground(QColor(Qt::black));
      mark.format.setProperty(QTextFormat::FullWidthSelection, true);
      mark.cursor = QTextCursor(block);
      textBox->setExtraSelections({mark});
      textBox->setTextCursor(mark.cursor);
      textBox->centerCursor();
    }
  }
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 3);

  QLabel *statusLbl = new QLabel(&box);
  statusLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(statusLbl);

  QDialogButtonBox *buttons =
      new QDialogButtonBox(QDialogButtonBox::Close, &box);
  QPushButton *saveBtn = buttons->addButton(QObject::tr("Save All..."),
                                            QDialogButtonBox::ActionRole);
  saveBtn->setToolTip(QObject::tr(
      "Write each format's exact bytes, and the details, to a folder"));
  QPushButton *copyBtn = buttons->addButton(QObject::tr("Copy Details"),
                                            QDialogButtonBox::ActionRole);
  copyBtn->setToolTip(
      QObject::tr("Copy the details as text. This replaces what is on the "
                  "clipboard; Save All still writes what was inspected."));

  QObject::connect(saveBtn, &QPushButton::clicked, &box,
                   [&box, formats, details, statusLbl]() {
                     saveAll(&box, formats, details, statusLbl);
                   });
  QObject::connect(
      copyBtn, &QPushButton::clicked, &box, [details, statusLbl]() {
        QApplication::clipboard()->setText(details);
        statusLbl->setText(QObject::tr("The details are on the clipboard."));
      });
  QObject::connect(buttons, &QDialogButtonBox::rejected, &box,
                   &QDialog::reject);
  layout->addWidget(buttons);

  // Close starts with the focus, so Enter closes the dialog.
  QPushButton *closeBtn = buttons->button(QDialogButtonBox::Close);
  closeBtn->setDefault(true);
  closeBtn->setFocus();

  box.resize(760, 560);
  box.exec();
}

} // namespace ClipInspectDlg
