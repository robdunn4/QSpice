#include "AboutBox.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QObject>
#include <QPair>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QSysInfo>
#include <QTimer>
#include <QVBoxLayout>
#include <QtGlobal>

#include <algorithm>

#include "AppIcon.h"
#include "ContextHelp.h"

#include <QSpiceInstall.h>
#include <SchHelpRequest.h>

// Each shared library's name and version.
#include <QParser2_Version.h>
#include <SchCoreVersion.h>
#include <SchLinkVersion.h>
#include <SchOutputVersion.h>
#include <SchProgAttrVersion.h>
#include <SchRenderVersion.h>

#include "SchAppVersion.h"

namespace sch::app {
namespace {

// The icon beside the text, in logical pixels.
constexpr int kAboutIconPx = 96;

// How long Copy shows "Copied" before its own name again.
constexpr int kCopiedMs = 1500;

// The system row's name.
#ifdef Q_OS_WIN
const QString kSystemName = QStringLiteral("Windows");
#else
const QString kSystemName = QObject::tr("Operating system");
#endif

// One line of a section: a name and its value.
using Row = QPair<QString, QString>;

// A titled group of rows: "Shared libraries:", "Built with:"...
struct Section {
  QString    title;
  QList<Row> rows;
};

QList<Row> libraryRows() {
  struct Lib {
    const char *name;
    const char *version;
  };

  const qparser2::LibraryInfo      parser   = qparser2::libraryInfo();
  const sch::core::LibraryInfo     core     = sch::core::libraryInfo();
  const sch::link::LibraryInfo     link     = sch::link::libraryInfo();
  const sch::render::LibraryInfo   render   = sch::render::libraryInfo();
  const sch::output::LibraryInfo   output   = sch::output::libraryInfo();
  const sch::app::LibraryInfo      app      = sch::app::libraryInfo();
  const sch::progattr::LibraryInfo progAttr = sch::progattr::libraryInfo();

  const Lib libs[] = {
      {parser.name, parser.version},     {core.name, core.version},
      {progAttr.name, progAttr.version}, {link.name, link.version},
      {render.name, render.version},     {output.name, output.version},
      {app.name, app.version},
  };

  QList<Row> rows;
  for (const Lib &lib : libs)
    rows.append(
        {QString::fromLatin1(lib.name), QString::fromLatin1(lib.version)});
  return rows;
}

// The compiler this file was built with, as it reports itself:
// "MSVC 19.44.35211 (x64)".  Every library and the program are built
// with the same one.
QString compilerText() {
  QString arch = QSysInfo::buildCpuArchitecture();
  if (arch == QLatin1String("x86_64")) arch = QStringLiteral("x64");
  else if (arch == QLatin1String("i386")) arch = QStringLiteral("x86");

#if defined(_MSC_FULL_VER)
  const QString name = QStringLiteral("MSVC %1.%2.%3")
                           .arg(_MSC_VER / 100)
                           .arg(_MSC_VER % 100, 2, 10, QLatin1Char('0'))
                           .arg(_MSC_FULL_VER % 100000);
#elif defined(__clang__)
  const QString name =
      QStringLiteral("Clang %1").arg(QString::fromLatin1(__clang_version__));
#elif defined(__GNUC__)
  const QString name =
      QStringLiteral("GCC %1").arg(QString::fromLatin1(__VERSION__));
#else
  const QString name = QObject::tr("Unknown compiler");
#endif

  return QStringLiteral("%1 (%2)").arg(name, arch);
}

// Qt as built against and as running: the two differ only if the Qt
// DLLs beside the program were replaced.
QString qtText() {
  return QObject::tr("%1 (running %2)")
      .arg(QString::fromLatin1(QT_VERSION_STR),
           QString::fromLatin1(qVersion()));
}

// "Windows 11 Version 24H2 (10.0.26100)".
QString systemText() {
  return QStringLiteral("%1 (%2)").arg(QSysInfo::prettyProductName(),
                                       QSysInfo::kernelVersion());
}

// Where QUX.exe is, or "Not found".  Not its version: QSpice's files all
// carry 0.0.0.0, so the QSpice version is in QSpice's own Help > About.
QString quxText() {
  const QString path = sch::link::install::quxExePath();
  if (path.isEmpty() || !QFileInfo::exists(path))
    return QObject::tr("Not found");

  return QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
}

QList<Section> sections() {
  return {
      {QObject::tr("Shared libraries:"), libraryRows()},
      {QObject::tr("Built with:"),
       {{QObject::tr("Compiler"), compilerText()},
        {QStringLiteral("Qt"), qtText()}}},
      {QObject::tr("System:"), {{kSystemName, systemText()}}},
      {QObject::tr("QSpice:"), {{QStringLiteral("QUX.exe"), quxText()}}},
  };
}

// The sections as rich text: a heading and a two-column table each.
// Starts with a tag, so a label takes it as rich text.
QString sectionsHtml(const QList<Section> &list) {
  QString html;
  for (const Section &section : list) {
    html += QStringLiteral("<p style=\"margin-top:8px; margin-bottom:2px\">"
                           "%1</p><table>")
                .arg(section.title.toHtmlEscaped());
    for (const Row &row : section.rows)
      html += QStringLiteral("<tr><td>%1</td>"
                             "<td style=\"padding-left:16px\">%2</td></tr>")
                  .arg(row.first.toHtmlEscaped(), row.second.toHtmlEscaped());
    html += QStringLiteral("</table>");
  }
  return html;
}

} // namespace

QString libraryVersionsHtml() {
  return sectionsHtml({{QObject::tr("Shared libraries:"), libraryRows()}});
}

QString aboutText(const QString &programName, const QString &version) {
  const QList<Section> list = sections();

  // One width for every section's names, so all the values line up.
  qsizetype width = 0;
  for (const Section &section : list)
    for (const Row &row : section.rows)
      width = std::max(width, row.first.size());

  QString text = QStringLiteral("%1 %2\n").arg(programName, version);
  for (const Section &section : list) {
    text += QStringLiteral("\n%1\n").arg(section.title);
    for (const Row &row : section.rows)
      text += QStringLiteral("  %1  %2\n")
                  .arg(row.first.leftJustified(width), row.second);
  }
  return text;
}

void showAbout(QWidget *parent, const QString &programName,
               const QString &version, const QString &helpId) {
  QDialog box(parent);
  box.setWindowTitle(QObject::tr("About %1").arg(programName));
  box.setWindowFlag(Qt::WindowContextHelpButtonHint, false);

  // F1 asks for the same page as the Help button.
  const bool withHelp = !helpId.isEmpty() && sch::core::helpAvailable();
  if (withHelp) box.setProperty(kHelpIdProperty, helpId);

  QVBoxLayout *layout = new QVBoxLayout(&box);
  QHBoxLayout *top    = new QHBoxLayout();
  layout->addLayout(top);

  // The program's icon, or the standard information icon if it cannot be
  // loaded.
  QLabel *iconLbl = new QLabel(&box);
  QPixmap icon    = appIconPixmap(kAboutIconPx);
  if (icon.isNull())
    icon = box.style()
               ->standardIcon(QStyle::SP_MessageBoxInformation)
               .pixmap(kAboutIconPx / 2);
  iconLbl->setPixmap(icon);
  iconLbl->setAlignment(Qt::AlignTop);
  top->addWidget(iconLbl);
  top->addSpacing(12);

  QLabel *textLbl = new QLabel(&box);
  textLbl->setTextFormat(Qt::RichText);
  textLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
  textLbl->setText(
      QStringLiteral("<p><b>%1</b><br>%2</p>")
          .arg(programName.toHtmlEscaped(),
               QObject::tr("Version %1").arg(version).toHtmlEscaped()) +
      sectionsHtml(sections()));
  top->addWidget(textLbl, 1);

  // Copy leaves the box open: a QMessageBox would close on any button,
  // which is why this is a dialog of its own.
  QDialogButtonBox *buttons =
      new QDialogButtonBox(QDialogButtonBox::Close, &box);
  QPushButton *copyBtn =
      buttons->addButton(QObject::tr("Copy"), QDialogButtonBox::ActionRole);
  copyBtn->setToolTip(
      QObject::tr("Copy this information as text, for a problem report"));
  QObject::connect(
      copyBtn, &QPushButton::clicked, &box, [copyBtn, programName, version]() {
        QApplication::clipboard()->setText(aboutText(programName, version));
        copyBtn->setText(QObject::tr("Copied"));
        QTimer::singleShot(kCopiedMs, copyBtn, [copyBtn]() {
          copyBtn->setText(QObject::tr("Copy"));
        });
      });

  if (withHelp) {
    QPushButton *helpBtn = buttons->addButton(QDialogButtonBox::Help);
    QObject::connect(helpBtn, &QPushButton::clicked, &box,
                     [helpId]() { sch::core::requestHelp(helpId); });
  }

  QObject::connect(buttons, &QDialogButtonBox::rejected, &box,
                   &QDialog::reject);
  layout->addWidget(buttons);

  // Close starts with the focus, so Enter closes the box.  In a dialog
  // the focused button is the default, and Copy, first in the tab order,
  // would otherwise have it.
  QPushButton *closeBtn = buttons->button(QDialogButtonBox::Close);
  closeBtn->setDefault(true);
  closeBtn->setFocus();

  // Resizable, in case a long line (a path, say) runs wider than the
  // screen allows.
  box.setSizeGripEnabled(true);
  box.exec();
}

} // namespace sch::app
