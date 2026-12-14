#include "InputPrefs.h"

#include <IniValues.h>
#include <QSpicePrefs.h>
#include <RenderStyle.h>

#include "Version.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPair>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

#include <algorithm>
#include <utility>

// SchApp names used in this file.
namespace ini = sch::app::ini;
using sch::app::ini::prefBool;
using sch::app::ini::prefDouble;
using sch::app::ini::prefValue;
using sch::app::ini::setPrefBool;
using sch::app::ini::setPrefDouble;
using sch::app::ini::setPrefValue;

const QColor Prefs::kDefaultTetherColor = QColor(200, 0, 0);

const QColor Prefs::kDefaultDoNotStuffColor = QColor(0xAA, 0xAA, 0xAA);

const QString Prefs::kProbeTipAutoColor = QStringLiteral("auto");

const QString Prefs::kDefaultQInstallDirKey =
    QStringLiteral("HKEY_CURRENT_USER\\Software\\Marcus Aurelius Software LLC");

const QString Prefs::kExeFolderToken =
    QStringLiteral("[%1 Folder]").arg(QLatin1String(Version::kProgramName));

const QString Prefs::kDefaultBuiltInsPath =
    Prefs::kExeFolderToken + QStringLiteral("/Built_Ins");

namespace {
constexpr const char *kSelGroup             = "Selection";
constexpr const char *kAddModsKey           = "AddToSelectionModifiers";
constexpr const char *kRemoveModsKey        = "RemoveFromSelectionModifiers";
constexpr const char *kShortcutsGroup        = "Shortcuts"; // before the split
constexpr const char *kSchShortcutsGroup     = "SchematicShortcuts";
constexpr const char *kSymShortcutsGroup     = "SymbolShortcuts";
constexpr const char *kGridGroup            = "Grid";
constexpr const char *kDisplayGroup         = "Display";
constexpr const char *kShowResistorOrientKey = "ShowResistorOrientation";
constexpr const char *kDoNotStuffColorKey    = "DoNotStuffColor";
constexpr const char *kJumperWidthKey        = "JumperWidthPixels";
constexpr const char *kJunctionSizeKey       = "JunctionRadiusLineWidths";
constexpr const char *kProbeTipFontScaleKey  = "ProbeTipFontScale";
constexpr const char *kProbeTipMaxPointsKey  = "ProbeTipMaxPoints";
constexpr const char *kProbeTipMovePixelsKey = "ProbeTipMovePixels";
constexpr const char *kProbeTipDelayMsKey    = "ProbeTipDelayMs";
constexpr const char *kProbeTipTextColorKey  = "ProbeTipTextColor";
constexpr const char *kProbeTipBackColorKey  = "ProbeTipBackColor";
constexpr const char *kNewSchViewWidthKey    = "NewSchematicViewWidth";
constexpr const char *kEdgePanBandKey        = "EdgePanBand";
constexpr const char *kEdgePanSpeedKey       = "EdgePanSpeed";
constexpr const char *kLibraryGroup          = "Library";
constexpr const char *kQSpiceGroup           = "QSpice";
constexpr const char *kCodeGenGroup          = "CodeGen";
constexpr const char *kUserTemplateDirKey    = "UserTemplateDir";
constexpr const char *kNonDmcEditorKey       = "NonDmcEditor";
constexpr const char *kQInstallDirKeyKey     = "QInstallDirKey";
constexpr const char *kBuiltInsPathKey       = "BuiltInsPath";
constexpr const char *kSymbolBrowserGroup    = "SymbolBrowser";
constexpr const char *kBrowserFolderPrefix   = "Folder";
constexpr const char *kQSpiceToken           = "{QSpice}";

// [SymbolBrowser]'s Folder keys, in numeric order: Folder2 before
// Folder10. Keys that are not FolderN are ignored.
QStringList browserFolderKeys(QSettings &settings) {
  QList<QPair<int, QString>> numbered;

  for (const QString &key : settings.childKeys()) {
    if (!key.startsWith(QLatin1String(kBrowserFolderPrefix),
                        Qt::CaseInsensitive))
      continue;

    bool      ok = false;
    const int n =
        key.mid(static_cast<int>(qstrlen(kBrowserFolderPrefix))).toInt(&ok);
    if (ok) numbered.append({n, key});
  }

  std::sort(numbered.begin(), numbered.end());

  QStringList keys;
  for (const QPair<int, QString> &entry : numbered) keys.append(entry.second);
  return keys;
}
constexpr const char *kColorsGroup            = "Colors";
constexpr const char *kAnchorMarkLineKey      = "AnchorMarkLine";
constexpr const char *kAnchorMarkFillKey      = "AnchorMarkFill";
constexpr const char *kFilesGroup             = "Files";
constexpr const char *kDropConfirmCountKey    = "DropConfirmCount";
constexpr const char *kAutoDeleteRawFilesKey  = "AutoDeleteRawFiles";
constexpr const char *kConvertToPngKey        = "ConvertToPng";
constexpr const char *kBlendWithCanvasKey     = "BlendWithCanvas";
constexpr const char *kExcludeModelCommentsKey = "ExcludeModelComments";
constexpr const char *kReverseMouseWheelKey   = "ReverseMouseWheel";
constexpr const char *kMaxRecentFilesKey      = "MaxRecentFiles";
constexpr const char *kDefaultSaveDirKey      = "DefaultSaveDir";
constexpr const char *kGridVisibleKey         = "Visible";
constexpr const char *kGridSpacingKey         = "Spacing";
constexpr const char *kSnapToGridKey          = "SnapEnabled";
constexpr const char *kGridMinDevicePixelsKey = "MinDevicePixels";
constexpr const char *kGridMajorLinesKey      = "MajorLines";
constexpr const char *kSelHiLiteColorKey      = "HighlightColor";
constexpr const char *kPickRadiusKey          = "PickRadiusPixels";
constexpr const char *kTetherColorKey         = "TetherColor";
constexpr const char *kPartMarkColorKey       = "PartMarkColor";
constexpr const char *kSelFlashColorKey       = "SelFlashColor";
constexpr const char *kZoomGroup              = "Zoom";
constexpr const char *kMinZoomScaleKey        = "MinScale";
constexpr const char *kMaxZoomScaleKey        = "MaxScale";
constexpr const char *kRecentFilesGroup       = "RecentFiles";
// One setting whose first value is QSpice's: if `key` is missing from
// `group`, `member` is set from QSpice's `qspiceName` -- `defValue` when
// QSpice has none -- and written. Ours from then on: QSpice's later
// changes are not followed. See Prefs::importQSpiceDefaults().
void importQSpiceBool(QSettings &settings, const char *group, const char *key,
                      const char *qspiceName, bool defValue, bool &member) {
  settings.beginGroup(group);
  if (!settings.contains(QLatin1String(key))) {
    const QString qspice =
        sch::link::prefs::valueText(QLatin1String(qspiceName)).trimmed();
    member = qspice.isEmpty() ? defValue
                              : qspice.compare(QLatin1String("true"),
                                               Qt::CaseInsensitive) == 0;
    setPrefBool(settings, key, member, defValue);
  }
  settings.endGroup();
}

} // namespace

// Green, deliberately distinct from the accent blue used for the
// rubber band -- "what is selected" and "what the drag is about to
// select" should never be mistaken for one another.
const QColor Prefs::kDefaultSelHiLiteColor = QColor(0, 170, 0);

// Red, as QSpice marks the pin of the current row.
const QColor Prefs::kDefaultPartMarkColor = QColor(255, 0, 0);
const QColor Prefs::kDefaultSelFlashColor = QColor(255, 0, 0);

QString Prefs::programFolder() {
  // ==================================================================
  // TEMPORARY -- FOR THE AUTHOR'S DEVELOPMENT ENVIRONMENT ONLY.
  //
  // Debug builds keep their files TWO FOLDER LEVELS ABOVE the
  // executable, so every debug configuration shares one copy instead of
  // each keeping its own beside its exe. It assumes the Visual Studio
  // layout <project>\x64\<Configuration>\QSchEdit.exe, putting the
  // files in <project>: the .ini, Built_Ins, and QSpiceHelpNdx.ini (looked
  // for beside the .ini).
  //
  // Release builds are unaffected, and the ini's "default:" comments
  // describe them. Remove before distribution.
  // ==================================================================
#ifdef _DEBUG
  return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../..");
#else
  return QCoreApplication::applicationDirPath();
#endif
}

QString Prefs::helpFolder() {
  return QDir(programFolder())
      .filePath(QString::fromLatin1(Version::kProgramName) +
                QStringLiteral("_Help"));
}

QString Prefs::iniFilePath() {
  return QDir(programFolder())
      .filePath(QString::fromLatin1(Version::kProgramName) +
                QStringLiteral(".ini"));
}

QString Prefs::modsToStr(Qt::KeyboardModifiers mods) {
  QStringList parts;

  if (mods.testFlag(Qt::ControlModifier)) parts << "Ctrl";
  if (mods.testFlag(Qt::AltModifier)) parts << "Alt";
  if (mods.testFlag(Qt::ShiftModifier)) parts << "Shift";
  if (mods.testFlag(Qt::MetaModifier)) parts << "Meta";

  return parts.join("+");
}

Qt::KeyboardModifiers Prefs::modsFromStr(const QString &txt) {
  Qt::KeyboardModifiers mods = Qt::NoModifier;

  const QStringList parts = txt.split('+', Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    const QString trimmed = part.trimmed();

    if (trimmed.compare("Ctrl", Qt::CaseInsensitive) == 0) {
      mods |= Qt::ControlModifier;
      continue;
    }
    if (trimmed.compare("Alt", Qt::CaseInsensitive) == 0) {
      mods |= Qt::AltModifier;
      continue;
    }
    if (trimmed.compare("Shift", Qt::CaseInsensitive) == 0) {
      mods |= Qt::ShiftModifier;
      continue;
    }
    if (trimmed.compare("Meta", Qt::CaseInsensitive) == 0) {
      mods |= Qt::MetaModifier;
      continue;
    }
  }

  return mods;
}

// The recent list is SHARED by every running instance, so each change
// is a read-modify-write of the file (SchApp's ini::readPaths() and
// writePaths()), not a write of this instance's copy.
QString Prefs::lastTemplate(const QString &kind) {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  return settings.value(QStringLiteral("Last_") + kind).toString();
}

void Prefs::setLastTemplate(const QString &kind, const QString &title) {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  settings.setValue(QStringLiteral("Last_") + kind, title);
  settings.endGroup();
  settings.sync();
}

QString Prefs::nonDmcEditor() {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  return settings.value(kNonDmcEditorKey).toString().trimmed();
}

void Prefs::setNonDmcEditor(const QString &editor) {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  if (editor.isEmpty()) settings.remove(kNonDmcEditorKey);
  else settings.setValue(kNonDmcEditorKey, editor);
  settings.endGroup();
  settings.sync();
}

QString Prefs::shortcutsText(const QList<QKeySequence> &shortcuts) {
  if (shortcuts.isEmpty()) return QString::fromLatin1(kNoShortcut);
  return QKeySequence::listToString(shortcuts, QKeySequence::PortableText);
}

QList<QKeySequence> Prefs::shortcutsFromText(const QString &text) {
  const QString trimmed = text.trimmed();
  if (trimmed.compare(QLatin1String(kNoShortcut), Qt::CaseInsensitive) == 0)
    return {};
  return QKeySequence::listFromString(trimmed, QKeySequence::PortableText);
}

void Prefs::applyOwnColors(sch::render::RenderStyle &style) const {
  style.anchorMarkLine = anchorMarkLine_;
  style.anchorMarkFill = anchorMarkFill_;
}

QString Prefs::colorText(const QColor &color) {
  if (color.alpha() == 0) return QStringLiteral("none");
  return color.name(color.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb)
      .toUpper();
}

QColor Prefs::colorFromText(const QString &text, const QColor &fallback) {
  const QString trimmed = text.trimmed();
  if (trimmed.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0)
    return QColor(Qt::transparent);

  // Only the forms written above: a color NAME ("red") would read too,
  // and then be written back as "#FF0000".
  if (!trimmed.startsWith(QLatin1Char('#'))) return fallback;
  const QColor color = QColor::fromString(trimmed);
  return color.isValid() ? color : fallback;
}

void Prefs::saveShortcutOverrides(
    ShortcutSet set, const QMap<QString, QList<QKeySequence>> &overrides) {
  const bool  symbol = (set == ShortcutSet::Symbol);
  const char *group  = symbol ? kSymShortcutsGroup : kSchShortcutsGroup;
  if (symbol) symShortcutOverrides = overrides;
  else schShortcutOverrides = overrides;

  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.remove(group);

  // The schematic's now live in their own section: the old one goes.
  if (!symbol) settings.remove(kShortcutsGroup);

  settings.beginGroup(group);
  for (QMap<QString, QList<QKeySequence>>::const_iterator it =
           overrides.constBegin();
       it != overrides.constEnd(); ++it)
    settings.setValue(it.key(), shortcutsText(it.value()));
  settings.endGroup();
  settings.sync();
}

void Prefs::removeRecentFile(const QString &path) {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  recentFiles_ = ini::readPaths(settings, kRecentFilesGroup);
  ini::removePath(recentFiles_, path);
  ini::writePaths(settings, kRecentFilesGroup, recentFiles_);
}

QList<Prefs::BrowserFolder> Prefs::stockBrowserFolders() {
  // Qorvo and Skyworks carry the registered-trademark sign, as QSpice's
  // browser shows them -- written as an escape, not a literal, so the
  // source's encoding cannot change it. QSettings writes the ini as UTF-8.
  const QString token = QLatin1String(kQSpiceToken);
  const QString reg   = QString(QChar(0x00AE));
  return {
      {QStringLiteral("Behavioral"), token + QStringLiteral("/Behavioral")},
      {QStringLiteral("Qorvo") + reg, token + QStringLiteral("/Qorvo")},
      {QStringLiteral("Skyworks") + reg, token + QStringLiteral("/Skyworks")},
  };
}

QString Prefs::expandBrowserPath(const QString &path,
                                 const QString &installPath) {
  const QString token = QLatin1String(kQSpiceToken);
  if (!path.startsWith(token, Qt::CaseInsensitive))
    return QDir::toNativeSeparators(QDir::cleanPath(path));

  if (installPath.isEmpty()) return QString();

  return QDir::toNativeSeparators(
      QDir::cleanPath(installPath + QLatin1Char('/') + path.mid(token.size())));
}

QString Prefs::expandBuiltInsPath(const QString &path) {
  const QString &token = kExeFolderToken;
  if (!path.startsWith(token, Qt::CaseInsensitive))
    return QDir::toNativeSeparators(QDir::cleanPath(path));

  return QDir::toNativeSeparators(QDir::cleanPath(
      programFolder() + QLatin1Char('/') + path.mid(token.size())));
}

QString Prefs::stockSaveDir() {
  const QString documents =
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  return QDir::toNativeSeparators(
      QDir(documents).filePath(QStringLiteral("QSpice")));
}

void Prefs::addRecentFile(const QString &path) {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  recentFiles_ = ini::readPaths(settings, kRecentFilesGroup);
  ini::removePath(recentFiles_, path);
  recentFiles_.prepend(path);
  while (recentFiles_.size() > maxRecentFiles_) recentFiles_.removeLast();
  ini::writePaths(settings, kRecentFilesGroup, recentFiles_);
}

void Prefs::refreshRecentFiles() {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  recentFiles_ = ini::readPaths(settings, kRecentFilesGroup);
  trimRecentFiles();
}

// The list as read may be longer than the limit -- the limit lowered by
// hand, or an instance with a higher one wrote it. Only the menu is
// trimmed; the file is trimmed at the next addRecentFile().
void Prefs::trimRecentFiles() {
  while (recentFiles_.size() > maxRecentFiles_) recentFiles_.removeLast();
}

// Every preference is self-documenting -- "Key=[] // default: 7" -- see
// SchApp's IniValues.h.

namespace {

// One section's overrides.
QMap<QString, QList<QKeySequence>> readShortcutGroup(QSettings  &settings,
                                                     const char *group) {
  QMap<QString, QList<QKeySequence>> overrides;
  settings.beginGroup(group);
  const QStringList shortcutKeys = settings.childKeys();
  for (const QString &actId : shortcutKeys) {
    // A value written by hand with a comma ("Ctrl+,") comes back from
    // QSettings as a list: joined again.
    const QVariant value = settings.value(actId);
    const QString  text  = value.typeId() == QMetaType::QStringList
                               ? value.toStringList().join(QLatin1Char(','))
                               : value.toString();
    overrides.insert(actId, Prefs::shortcutsFromText(text));
  }
  settings.endGroup();
  return overrides;
}

} // namespace

void Prefs::readShortcutOverrides(QSettings &settings) {
  // The schematic's from the section before the split, until its own
  // exists.
  settings.beginGroup(kSchShortcutsGroup);
  const bool split = !settings.childKeys().isEmpty();
  settings.endGroup();

  schShortcutOverrides =
      readShortcutGroup(settings, split ? kSchShortcutsGroup : kShortcutsGroup);
  symShortcutOverrides = readShortcutGroup(settings, kSymShortcutsGroup);
}

void Prefs::reloadShortcutOverrides() {
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  readShortcutOverrides(settings);
}

void Prefs::load() {
  QSettings settings(iniFilePath(), QSettings::IniFormat);

  settings.beginGroup(kSelGroup);
  addToSelMods_ = modsFromStr(
      prefValue(settings, kAddModsKey, modsToStr(kDefaultAddToSelMods)));
  removeFromSelMods_ = modsFromStr(prefValue(
      settings, kRemoveModsKey, modsToStr(kDefaultRemoveFromSelMods)));
  settings.endGroup();

  readShortcutOverrides(settings);

  settings.beginGroup(kGridGroup);
  gridVisible_ = prefBool(settings, kGridVisibleKey, kDefaultGridVisible);

  setGridSpacing(prefDouble(settings, kGridSpacingKey, kMinimumGridSpacing));
  snapToGridEnabled_ = prefBool(settings, kSnapToGridKey, kDefaultSnapToGrid);
  setGridMinDevicePixels(prefDouble(settings, kGridMinDevicePixelsKey,
                                    kDefaultGridMinDevicePixels));
  gridMajorLines_ =
      prefBool(settings, kGridMajorLinesKey, kDefaultGridMajorLines);
  settings.endGroup();

  settings.beginGroup(kDisplayGroup);
  showResistorOrient_ =
      prefBool(settings, kShowResistorOrientKey, kDefaultShowResistorOrient);

  newSchViewWidth_ =
      prefDouble(settings, kNewSchViewWidthKey, kDefaultNewSchViewWidth);

  edgePanBand_  = prefDouble(settings, kEdgePanBandKey, kDefaultEdgePanBand);
  edgePanSpeed_ = prefDouble(settings, kEdgePanSpeedKey, kDefaultEdgePanSpeed);

  // An unreadable color name keeps the default rather than leaving
  // unstuffed parts invisible.
  const QColor gray(
      prefValue(settings, kDoNotStuffColorKey, kDefaultDoNotStuffColor.name()));
  doNotStuffColor_ = gray.isValid() ? gray : kDefaultDoNotStuffColor;

  jumperWidthPx_ = prefDouble(settings, kJumperWidthKey, kDefaultJumperWidthPx);

  // Zero or negative would draw a hairline or nothing at all, which is
  // the opposite of the point.
  if (!(jumperWidthPx_ > 0.0)) jumperWidthPx_ = kDefaultJumperWidthPx;

  junctionLineWidths_ =
      prefDouble(settings, kJunctionSizeKey, kDefaultJunctionLineWidths);
  if (!(junctionLineWidths_ > 0.0))
    junctionLineWidths_ = kDefaultJunctionLineWidths;

  // The probe tooltip: a scale or a tolerance of zero or less would make
  // it unreadable or impossible to keep up; a delay may be zero.
  probeTipFontScale_ =
      prefDouble(settings, kProbeTipFontScaleKey, kDefaultProbeTipFontScale);
  if (!(probeTipFontScale_ > 0.0))
    probeTipFontScale_ = kDefaultProbeTipFontScale;

  probeTipMaxPoints_ =
      prefDouble(settings, kProbeTipMaxPointsKey, kDefaultProbeTipMaxPoints);
  if (!(probeTipMaxPoints_ > 0.0))
    probeTipMaxPoints_ = kDefaultProbeTipMaxPoints;

  probeTipMovePixels_ =
      prefDouble(settings, kProbeTipMovePixelsKey, kDefaultProbeTipMovePixels);
  if (!(probeTipMovePixels_ > 0.0))
    probeTipMovePixels_ = kDefaultProbeTipMovePixels;

  probeTipDelayMs_ =
      prefDouble(settings, kProbeTipDelayMsKey, kDefaultProbeTipDelayMs);
  if (!(probeTipDelayMs_ >= 0.0)) probeTipDelayMs_ = kDefaultProbeTipDelayMs;

  // Kept as written; SchView turns "auto", or a name that is not a
  // color, into QSpice's net-label colors.
  probeTipTextColor_ =
      prefValue(settings, kProbeTipTextColorKey, kProbeTipAutoColor);
  probeTipBackColor_ =
      prefValue(settings, kProbeTipBackColorKey, kProbeTipAutoColor);

  // A nonsense value -- zero, negative, or unparseable and so read as 0
  // -- would give a degenerate zoom. Fall back rather than draw nothing.
  if (!(newSchViewWidth_ > 0.0)) newSchViewWidth_ = kDefaultNewSchViewWidth;

  // The same for edge panning: no band, or no speed, would mean none.
  if (!(edgePanBand_ > 0.0)) edgePanBand_ = kDefaultEdgePanBand;
  if (!(edgePanSpeed_ > 0.0)) edgePanSpeed_ = kDefaultEdgePanSpeed;

  settings.endGroup();

  settings.beginGroup(kLibraryGroup);
  builtInsPath_ = prefValue(settings, kBuiltInsPathKey, kDefaultBuiltInsPath);
  settings.endGroup();

  // "Label | path", one per FolderN key. A line without its bar, or with
  // nothing on either side, is skipped -- and with no usable line at all,
  // the stock list.
  settings.beginGroup(kSymbolBrowserGroup);
  {
    QList<BrowserFolder> folders;

    for (const QString &key : browserFolderKeys(settings)) {
      const QString line =
          prefValue(settings, key.toLatin1().constData(), QString());
      const qsizetype bar = line.indexOf(QLatin1Char('|'));
      if (bar < 0) continue;

      BrowserFolder folder;
      folder.label = line.left(bar).trimmed();
      folder.path  = line.mid(bar + 1).trimmed();
      if (folder.label.isEmpty() || folder.path.isEmpty()) continue;

      folders.append(folder);
    }

    browserFolders_ = folders.isEmpty() ? stockBrowserFolders() : folders;
  }
  settings.endGroup();

  // Unreadable keeps the default.
  settings.beginGroup(kColorsGroup);
  anchorMarkLine_ = colorFromText(
      prefValue(settings, kAnchorMarkLineKey, colorText(QColor(Qt::black))),
      QColor(Qt::black));
  anchorMarkFill_ = colorFromText(
      prefValue(settings, kAnchorMarkFillKey, colorText(QColor(Qt::white))),
      QColor(Qt::white));
  settings.endGroup();

  // Negative or unreadable keeps the default; 0 is meaningful (never ask).
  settings.beginGroup(kFilesGroup);
  {
    bool      ok    = false;
    const int count = prefValue(settings, kDropConfirmCountKey,
                                QString::number(kDefaultDropConfirmCount))
                          .toInt(&ok);
    dropConfirmCount_ = (ok && count >= 0) ? count : kDefaultDropConfirmCount;
  }
  {
    // Outside 1..kMaxMaxRecentFiles, or unreadable, keeps the default.
    bool      ok    = false;
    const int count = prefValue(settings, kMaxRecentFilesKey,
                                QString::number(kDefaultMaxRecentFiles))
                          .toInt(&ok);
    maxRecentFiles_ = (ok && count >= 1 && count <= kMaxMaxRecentFiles)
                          ? count
                          : kDefaultMaxRecentFiles;
  }
  defaultSaveDir_ = QDir::toNativeSeparators(
      prefValue(settings, kDefaultSaveDirKey, stockSaveDir()));
  autoDeleteRawFiles_ =
      prefBool(settings, kAutoDeleteRawFilesKey, kDefaultAutoDeleteRawFiles);
  convertToPng_ = prefBool(settings, kConvertToPngKey, kDefaultConvertToPng);
  blendWithCanvas_ =
      prefBool(settings, kBlendWithCanvasKey, kDefaultBlendWithCanvas);
  excludeModelComments_ = prefBool(settings, kExcludeModelCommentsKey,
                                   kDefaultExcludeModelComments);
  settings.endGroup();

  settings.beginGroup(kQSpiceGroup);
  qInstallDirKey_ =
      prefValue(settings, kQInstallDirKeyKey, kDefaultQInstallDirKey).trimmed();
  settings.endGroup();

  // Empty is treated as absent: an ini edited to "QInstallDirKey=" would
  // otherwise point everything at the registry root.
  if (qInstallDirKey_.isEmpty()) qInstallDirKey_ = kDefaultQInstallDirKey;

  settings.beginGroup(kCodeGenGroup);
  userTemplateDir_ =
      prefValue(settings, kUserTemplateDirKey, QString()).trimmed();
  settings.endGroup();

  settings.beginGroup(kSelGroup);
  setTetherColor(
      QColor(prefValue(settings, kTetherColorKey, kDefaultTetherColor.name())));
  setPickRadiusPixels(
      prefDouble(settings, kPickRadiusKey, kDefaultPickRadiusPixels));
  setSelHiLiteColor(QColor(
      prefValue(settings, kSelHiLiteColorKey, kDefaultSelHiLiteColor.name())));
  setPartMarkColor(QColor(
      prefValue(settings, kPartMarkColorKey, kDefaultPartMarkColor.name())));
  setSelFlashColor(QColor(
      prefValue(settings, kSelFlashColorKey, kDefaultSelFlashColor.name())));
  settings.endGroup();

  settings.beginGroup(kZoomGroup);
  setMinZoomScale(prefDouble(settings, kMinZoomScaleKey, kDefaultMinZoomScale));
  setMaxZoomScale(prefDouble(settings, kMaxZoomScaleKey, kDefaultMaxZoomScale));
  reverseMouseWheel_ =
      prefBool(settings, kReverseMouseWheelKey, kDefaultReverseMouseWheel);
  settings.endGroup();

  recentFiles_ = ini::readPaths(settings, kRecentFilesGroup);
  trimRecentFiles();
}

void Prefs::storeGridVisible(bool visible) {
  setGridVisible(visible);

  // Written NOW, this one key only -- see the class comment on sharing
  // the file between instances.
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kGridGroup);
  setPrefBool(settings, kGridVisibleKey, gridVisible_, kDefaultGridVisible);
  settings.endGroup();
  settings.sync();
}

void Prefs::storeExcludeModelComments(bool exclude) {
  excludeModelComments_ = exclude;

  // Written now, this one key only, as storeGridVisible() writes.
  QSettings settings(iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(kFilesGroup);
  setPrefBool(settings, kExcludeModelCommentsKey, excludeModelComments_,
              kDefaultExcludeModelComments);
  settings.endGroup();
  settings.sync();
}

void Prefs::writeMissingDefaults() const {
  const ini::OnlyMissing scope;
  writeAll();
}

void Prefs::importQSpiceDefaults() {
  QSettings settings(iniFilePath(), QSettings::IniFormat);

  importQSpiceBool(settings, kZoomGroup, kReverseMouseWheelKey,
                   "ReverseMouseWheelSense", kDefaultReverseMouseWheel,
                   reverseMouseWheel_);

  settings.sync();
}

void Prefs::writeAll() const {
  QSettings settings(iniFilePath(), QSettings::IniFormat);

  settings.beginGroup(kSelGroup);
  setPrefValue(settings, kAddModsKey, modsToStr(addToSelMods_),
               modsToStr(kDefaultAddToSelMods));
  setPrefValue(settings, kRemoveModsKey, modsToStr(removeFromSelMods_),
               modsToStr(kDefaultRemoveFromSelMods));
  settings.endGroup();

  settings.beginGroup(kDisplayGroup);
  setPrefBool(settings, kShowResistorOrientKey, showResistorOrient_,
              kDefaultShowResistorOrient);
  setPrefDouble(settings, kNewSchViewWidthKey, newSchViewWidth_,
                kDefaultNewSchViewWidth);
  setPrefDouble(settings, kEdgePanBandKey, edgePanBand_, kDefaultEdgePanBand);
  setPrefDouble(settings, kEdgePanSpeedKey, edgePanSpeed_,
                kDefaultEdgePanSpeed);
  setPrefValue(settings, kDoNotStuffColorKey, doNotStuffColor_.name(),
               kDefaultDoNotStuffColor.name());
  setPrefDouble(settings, kJumperWidthKey, jumperWidthPx_,
                kDefaultJumperWidthPx);
  setPrefDouble(settings, kJunctionSizeKey, junctionLineWidths_,
                kDefaultJunctionLineWidths);
  setPrefDouble(settings, kProbeTipFontScaleKey, probeTipFontScale_,
                kDefaultProbeTipFontScale);
  setPrefDouble(settings, kProbeTipMaxPointsKey, probeTipMaxPoints_,
                kDefaultProbeTipMaxPoints);
  setPrefDouble(settings, kProbeTipMovePixelsKey, probeTipMovePixels_,
                kDefaultProbeTipMovePixels);
  setPrefDouble(settings, kProbeTipDelayMsKey, probeTipDelayMs_,
                kDefaultProbeTipDelayMs);
  setPrefValue(settings, kProbeTipTextColorKey, probeTipTextColor_,
               kProbeTipAutoColor);
  setPrefValue(settings, kProbeTipBackColorKey, probeTipBackColor_,
               kProbeTipAutoColor);
  settings.endGroup();

  settings.beginGroup(kLibraryGroup);
  setPrefValue(settings, kBuiltInsPathKey, builtInsPath_, kDefaultBuiltInsPath);
  settings.endGroup();

  // The stock list, written only when the section has no Folder keys at
  // all -- a list the user has edited is never added to. Forward slashes,
  // which need no escaping in the file and are read back as native ones.
  settings.beginGroup(kSymbolBrowserGroup);
  if (browserFolderKeys(settings).isEmpty()) {
    const QList<BrowserFolder> stock = stockBrowserFolders();
    for (int i = 0; i < stock.size(); ++i)
      settings.setValue(
          QStringLiteral("%1%2")
              .arg(QLatin1String(kBrowserFolderPrefix))
              .arg(i + 1),
          QStringLiteral("%1 | %2").arg(stock.at(i).label, stock.at(i).path));
  }
  settings.endGroup();

  settings.beginGroup(kColorsGroup);
  setPrefValue(settings, kAnchorMarkLineKey, colorText(anchorMarkLine_),
               colorText(QColor(Qt::black)));
  setPrefValue(settings, kAnchorMarkFillKey, colorText(anchorMarkFill_),
               colorText(QColor(Qt::white)));
  settings.endGroup();

  settings.beginGroup(kFilesGroup);
  setPrefValue(settings, kDropConfirmCountKey,
               QString::number(dropConfirmCount_),
               QString::number(kDefaultDropConfirmCount));
  setPrefValue(settings, kMaxRecentFilesKey, QString::number(maxRecentFiles_),
               QString::number(kDefaultMaxRecentFiles));
  setPrefValue(settings, kDefaultSaveDirKey, defaultSaveDir_, stockSaveDir());
  setPrefBool(settings, kAutoDeleteRawFilesKey, autoDeleteRawFiles_,
              kDefaultAutoDeleteRawFiles);
  setPrefBool(settings, kConvertToPngKey, convertToPng_, kDefaultConvertToPng);
  setPrefBool(settings, kBlendWithCanvasKey, blendWithCanvas_,
              kDefaultBlendWithCanvas);
  setPrefBool(settings, kExcludeModelCommentsKey, excludeModelComments_,
              kDefaultExcludeModelComments);
  settings.endGroup();

  settings.beginGroup(kQSpiceGroup);
  setPrefValue(settings, kQInstallDirKeyKey, qInstallDirKey_,
               kDefaultQInstallDirKey);
  settings.endGroup();

  settings.beginGroup(kCodeGenGroup);
  setPrefValue(settings, kUserTemplateDirKey, userTemplateDir_, QString());
  settings.endGroup();

  // The overrides, each set in its own section -- the schematic's moved
  // out of the section before the split.
  const QList<
      std::pair<const char *, const QMap<QString, QList<QKeySequence>> *>>
      shortcutGroups = {{kSchShortcutsGroup, &schShortcutOverrides},
                        {kSymShortcutsGroup, &symShortcutOverrides}};
  for (const std::pair<const char *, const QMap<QString, QList<QKeySequence>> *>
           &group : shortcutGroups) {
    settings.beginGroup(group.first);
    for (QMap<QString, QList<QKeySequence>>::const_iterator it =
             group.second->constBegin();
         it != group.second->constEnd(); ++it) {
      if (ini::onlyMissing() && settings.contains(it.key())) continue;
      settings.setValue(it.key(), shortcutsText(it.value()));
    }
    settings.endGroup();
  }
  if (!schShortcutOverrides.isEmpty()) settings.remove(kShortcutsGroup);

  settings.beginGroup(kGridGroup);
  setPrefBool(settings, kGridVisibleKey, gridVisible_, kDefaultGridVisible);
  setPrefDouble(settings, kGridSpacingKey, gridSpacing_, kMinimumGridSpacing);
  setPrefBool(settings, kSnapToGridKey, snapToGridEnabled_, kDefaultSnapToGrid);
  setPrefDouble(settings, kGridMinDevicePixelsKey, gridMinDevicePixels_,
                kDefaultGridMinDevicePixels);
  setPrefBool(settings, kGridMajorLinesKey, gridMajorLines_,
              kDefaultGridMajorLines);
  settings.endGroup();

  settings.beginGroup(kSelGroup);
  setPrefDouble(settings, kPickRadiusKey, pickRadiusPixels_,
                kDefaultPickRadiusPixels);
  setPrefValue(settings, kTetherColorKey, tetherColor_.name(),
               kDefaultTetherColor.name());
  setPrefValue(settings, kSelHiLiteColorKey, selHiLiteColor_.name(),
               kDefaultSelHiLiteColor.name());
  setPrefValue(settings, kPartMarkColorKey, partMarkColor_.name(),
               kDefaultPartMarkColor.name());
  setPrefValue(settings, kSelFlashColorKey, selFlashColor_.name(),
               kDefaultSelFlashColor.name());
  settings.endGroup();

  settings.beginGroup(kZoomGroup);
  setPrefDouble(settings, kMinZoomScaleKey, minZoomScale_,
                kDefaultMinZoomScale);
  setPrefDouble(settings, kMaxZoomScaleKey, maxZoomScale_,
                kDefaultMaxZoomScale);
  settings.endGroup();

  // The recent list is NOT written here: it is shared, and only ever
  // changed by its own read-modify-write -- see addRecentFile().

  settings.sync();
}
