#include "InputPrefs.h"

#include <IniValues.h>
#include <QSpicePrefs.h>
#include <RenderStyle.h>
#include <SettingsCatalog.h>
#include <SettingsFiles.h>

#include "Version.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPair>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <functional>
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
// QSchEdit_Input.ini's: The selection modifiers and the wheel.
constexpr const char *kMouseGroup            = "Mouse";
constexpr const char *kAddModsKey           = "AddToSelectionModifiers";
constexpr const char *kRemoveModsKey        = "RemoveFromSelectionModifiers";
constexpr const char *kShortcutsGroup        = "Shortcuts"; // before the split
constexpr const char *kSchShortcutsGroup     = "SchematicShortcuts";
constexpr const char *kSymShortcutsGroup     = "SymbolShortcuts";
constexpr const char *kComponentHotkeysGroup = "ComponentHotkeys";
constexpr const char *kGridGroup            = "Grid";
constexpr const char *kDisplayGroup         = "Display";
constexpr const char *kShowResistorOrientKey = "ShowResistorOrientation";
constexpr const char *kJumperWidthKey        = "JumperWidthPixels";
constexpr const char *kJunctionSizeKey       = "JunctionRadiusLineWidths";
constexpr const char *kProbeTipFontScaleKey  = "ProbeTipFontScale";
constexpr const char *kProbeTipMaxPointsKey  = "ProbeTipMaxPoints";
constexpr const char *kProbeTipMovePixelsKey = "ProbeTipMovePixels";
constexpr const char *kProbeTipDelayMsKey    = "ProbeTipDelayMs";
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
constexpr const char *kFilesGroup             = "Files";
constexpr const char *kDropConfirmCountKey    = "DropConfirmCount";
constexpr const char *kAutoDeleteRawFilesKey  = "AutoDeleteRawFiles";
constexpr const char *kSimulationGroup         = "Simulation";
constexpr const char *kFastMathKey             = "FastMath";
constexpr const char *kScreenThemeKey          = "ScreenTheme";
constexpr const char *kNewTextSizeKey          = "NewTextSize";
constexpr const char *kUserSymbolDirsKey       = "UserSymbolDirectories";
constexpr const char *kConvertToPngKey        = "ConvertToPng";
constexpr const char *kBlendWithCanvasKey     = "BlendWithCanvas";
constexpr const char *kExcludeModelCommentsKey = "ExcludeModelComments";
constexpr const char *kReverseMouseWheelKey   = "ReverseMouseWheel";
constexpr const char *kInclusiveBandKey        = "InclusiveBandDirection";
constexpr const char *kWheelActionKey          = "WheelAction";
constexpr const char *kShiftWheelPansKey       = "ShiftWheelPans";
constexpr const char *kZoomStepPercentKey      = "ZoomStepPercent";
constexpr const char *kZoomTowardKey           = "ZoomToward";
constexpr const char *kRightDragPansKey        = "RightDragPans";
constexpr const char *kDragThresholdKey        = "DragThreshold";
constexpr const char *kMaxRecentFilesKey      = "MaxRecentFiles";
constexpr const char *kStartupFolderKey        = "StartupFolder";
constexpr const char *kGridVisibleKey         = "Visible";
constexpr const char *kGridMinDevicePixelsKey = "MinDevicePixels";
constexpr const char *kPickRadiusKey          = "PickRadiusPixels";
constexpr const char *kZoomGroup              = "Zoom";
constexpr const char *kMinZoomScaleKey        = "MinScale";
constexpr const char *kMaxZoomScaleKey        = "MaxScale";
constexpr const char *kRecentFilesGroup       = "RecentFiles";
// A row's getter and setter for a plain member -- bool, int, double,
// or QString.  The member pointer is formed by Prefs itself, in
// catalog().
template <typename T>
std::function<QVariant(const Prefs &)> getter(T Prefs::*member) {
  return [member](const Prefs &prefs) { return QVariant(prefs.*member); };
}

template <typename T>
std::function<void(Prefs &, const QVariant &)> setter(T Prefs::*member) {
  return [member](Prefs &prefs, const QVariant &value) {
    prefs.*member = value.value<T>();
  };
}

} // namespace

// Green, deliberately distinct from the accent blue used for the
// rubber band -- "what is selected" and "what the drag is about to
// select" should never be mistaken for one another.
const QColor Prefs::kDefaultSelHiLiteColor = QColor(0, 170, 0);

// Red, as QSpice marks the pin of the current row.
const QColor Prefs::kDefaultPartMarkColor = QColor(255, 0, 0);
const QColor Prefs::kDefaultSelFlashColor = QColor(255, 0, 0);

QString Prefs::programFolder() { return sch::app::settings::programFolder(); }

QString Prefs::helpFolder() {
  return QDir(programFolder())
      .filePath(QString::fromLatin1(Version::kProgramName) +
                QStringLiteral("_Help"));
}

QString Prefs::fileName(SettingsFile file) {
  const QString program = QString::fromLatin1(Version::kProgramName);
  switch (file) {
  case SettingsFile::Preferences:
    return program + QStringLiteral(".ini");
  case SettingsFile::Input:
    return program + QStringLiteral("_Input.ini");
  case SettingsFile::State:
    return program + QStringLiteral("_State.ini");
  case SettingsFile::Themes:
    return program + QStringLiteral("_Themes.ini");
  case SettingsFile::DllTools:
    return program + QStringLiteral("_DllTools.ini");
  }
  return program + QStringLiteral(".ini");
}

QString Prefs::filePath(SettingsFile file) {
  return sch::app::settings::path(fileName(file));
}

QString Prefs::folderFilePath(SettingsFile file) {
  return sch::app::settings::folderPath(fileName(file));
}

sch::app::settings::FileSpec Prefs::fileSpec(SettingsFile file) {
  // Every kind starts at layout 1 (Robert, 2026-12-21).  Raise one only
  // when an old file of that kind would need converting -- see SchApp's
  // SettingsFiles.h.
  const QString program = QString::fromLatin1(Version::kProgramName);
  switch (file) {
  case SettingsFile::Preferences:
    return {fileName(file), program + QStringLiteral(".Preferences"), 1};
  case SettingsFile::Input:
    return {fileName(file), program + QStringLiteral(".Input"), 1};
  case SettingsFile::State:
    return {fileName(file), program + QStringLiteral(".State"), 1};
  case SettingsFile::Themes:
    return {fileName(file), program + QStringLiteral(".Themes"), 1};
  case SettingsFile::DllTools:
    // Written by DllTools itself, comments and all.
    return {fileName(file), program + QStringLiteral(".DllTools"), 1, true};
  }
  return {fileName(file), program, 1};
}

QString Prefs::writtenBy() {
  return QStringLiteral("%1 %2").arg(
      QString::fromLatin1(Version::kProgramName),
      QString::fromStdString(Version::versionStr()));
}

QString Prefs::setUpFiles() {
  QList<sch::app::settings::FileSpec> files;
  for (const SettingsFile file :
       {SettingsFile::Preferences, SettingsFile::Input, SettingsFile::State,
        SettingsFile::Themes, SettingsFile::DllTools})
    files.append(fileSpec(file));

  // Settings files beside the exe from before the Preferences folder:
  // Not used, and not moved (Robert, 2026-12-21) -- the help says what
  // to do with them.  Logged, so a report shows them.
  const QStringList oldNames = {fileName(SettingsFile::Preferences),
                                fileName(SettingsFile::DllTools)};

  return sch::app::settings::setUp(QString::fromLatin1(Version::kProgramName),
                                   writtenBy(), files, oldNames);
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
  QSettings settings(filePath(SettingsFile::State), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  return settings.value(QStringLiteral("Last_") + kind).toString();
}

void Prefs::setLastTemplate(const QString &kind, const QString &title) {
  QSettings settings(filePath(SettingsFile::State), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  settings.setValue(QStringLiteral("Last_") + kind, title);
  settings.endGroup();
  settings.sync();
}

QString Prefs::nonDmcEditor() {
  QSettings settings(filePath(SettingsFile::Preferences), QSettings::IniFormat);
  settings.beginGroup(kCodeGenGroup);
  return settings.value(kNonDmcEditorKey).toString().trimmed();
}

void Prefs::setNonDmcEditor(const QString &editor) {
  QSettings settings(filePath(SettingsFile::Preferences), QSettings::IniFormat);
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

  QSettings settings(filePath(SettingsFile::Input), QSettings::IniFormat);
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
  QSettings settings(filePath(SettingsFile::State), QSettings::IniFormat);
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

QString Prefs::stockStartupFolder() {
  return QDir::toNativeSeparators(QDir(sch::app::settings::documentsFolder())
                                      .filePath(QStringLiteral("Projects")));
}

void Prefs::addRecentFile(const QString &path) {
  QSettings settings(filePath(SettingsFile::State), QSettings::IniFormat);
  recentFiles_ = ini::readPaths(settings, kRecentFilesGroup);
  ini::removePath(recentFiles_, path);
  recentFiles_.prepend(path);
  while (recentFiles_.size() > maxRecentFiles_) recentFiles_.removeLast();
  ini::writePaths(settings, kRecentFilesGroup, recentFiles_);
}

void Prefs::refreshRecentFiles() {
  QSettings settings(filePath(SettingsFile::State), QSettings::IniFormat);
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
  componentHotkeys_    = readShortcutGroup(settings, kComponentHotkeysGroup);
}

void Prefs::saveComponentHotkeys(
    const QMap<QString, QList<QKeySequence>> &hotkeys) {
  componentHotkeys_ = hotkeys;

  QSettings settings(filePath(SettingsFile::Input), QSettings::IniFormat);
  settings.remove(kComponentHotkeysGroup);
  settings.beginGroup(kComponentHotkeysGroup);
  for (QMap<QString, QList<QKeySequence>>::const_iterator it =
           hotkeys.constBegin();
       it != hotkeys.constEnd(); ++it)
    settings.setValue(it.key(), shortcutsText(it.value()));
  settings.endGroup();
  settings.sync();
}

void Prefs::reloadShortcutOverrides() {
  QSettings settings(filePath(SettingsFile::Input), QSettings::IniFormat);
  readShortcutOverrides(settings);
}

// The settings catalog (design notes section 2; Robert, 2026-12-21):
// Every single-value setting, one row each.  load(), writeAll(),
// importQSpiceDefaults(), storeSetting(), and the resets all go
// through it, so a new setting is one row here plus its member and
// accessors.
//
// Pages are the Preferences dialog's (PrefsDlg); "" is a setting the
// dialog doesn't show -- the registry key and the built-in symbols
// folder are for an unusual installation, Exclude Comments is
// Autogenerate Symbol's own checkbox (Robert, 2026-12-21).  Out of its
// range, a value read from the file is the default; Spacing and
// MinDevicePixels move to the nearer limit instead, as they always have.
QList<Prefs::Setting> Prefs::catalog() {
  using sch::app::settings::Def;
  using sch::app::settings::Kind;
  using sch::app::settings::OutOfRange;

  // A row's definition, by kind.
  const auto def = [](const char *section, const char *key, Kind kind,
                      const QVariant &value, const char *page) {
    Def d;
    d.section      = section;
    d.key          = key;
    d.kind         = kind;
    d.defaultValue = value;
    d.page         = page;
    return d;
  };

  // Ranges (Robert, 2026-12-21): A value outside [min, max] is the
  // default, or for `limited` the nearer limit.
  const auto ranged = [](Def d, double min, double max) {
    d.min        = min;
    d.max        = max;
    d.outOfRange = OutOfRange::UseDefault;
    return d;
  };
  const auto limited = [](Def d, double min, double max) {
    d.min        = min;
    d.max        = max;
    d.outOfRange = OutOfRange::UseLimit;
    return d;
  };

  // Modifier keys, written "Alt+Shift".
  const auto keys = [](Qt::KeyboardModifiers Prefs::*member) {
    return std::make_pair(
        std::function<QVariant(const Prefs &)>([member](const Prefs &prefs) {
          return QVariant(modsToStr(prefs.*member));
        }),
        std::function<void(Prefs &, const QVariant &)>(
            [member](Prefs &prefs, const QVariant &value) {
              prefs.*member = modsFromStr(value.toString());
            }));
  };

  using F = SettingsFile;

  const auto row = [](F file, const Def &d,
                      std::function<QVariant(const Prefs &)>         get,
                      std::function<void(Prefs &, const QVariant &)> set) {
    return Setting{file, d, std::move(get), std::move(set)};
  };
  const auto rowPair =
      [](F file, const Def &d,
         const std::pair<std::function<QVariant(const Prefs &)>,
                         std::function<void(Prefs &, const QVariant &)>>
             &access) { return Setting{file, d, access.first, access.second}; };

  Def seededWheel        = def(kMouseGroup, kReverseMouseWheelKey, Kind::Bool,
                               kDefaultReverseMouseWheel, "Mouse");
  seededWheel.qspiceSeed = "ReverseMouseWheelSense";

  // QSpice's folders the first time; independent from then on (Robert,
  // 2026-12-24).
  Def seededSymDirs =
      def(kLibraryGroup, kUserSymbolDirsKey, Kind::Text, QString(), "");
  seededSymDirs.qspiceSeed = "UserSymbolDirectories";

  return {
      // QSchEdit.ini [Display]
      row(F::Preferences,
          def(kDisplayGroup, kShowResistorOrientKey, Kind::Bool,
              kDefaultShowResistorOrient, "Display"),
          getter(&Prefs::showResistorOrient_),
          setter(&Prefs::showResistorOrient_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kNewSchViewWidthKey, Kind::Number,
                     kDefaultNewSchViewWidth, ""),
                 100.0, 1000000.0),
          getter(&Prefs::newSchViewWidth_), setter(&Prefs::newSchViewWidth_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kEdgePanBandKey, Kind::Number,
                     kDefaultEdgePanBand, "Mouse"),
                 1.0, 200.0),
          getter(&Prefs::edgePanBand_), setter(&Prefs::edgePanBand_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kEdgePanSpeedKey, Kind::Number,
                     kDefaultEdgePanSpeed, "Mouse"),
                 10.0, 5000.0),
          getter(&Prefs::edgePanSpeed_), setter(&Prefs::edgePanSpeed_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kJumperWidthKey, Kind::Number,
                     kDefaultJumperWidthPx, "Display"),
                 0.5, 20.0),
          getter(&Prefs::jumperWidthPx_), setter(&Prefs::jumperWidthPx_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kJunctionSizeKey, Kind::Number,
                     kDefaultJunctionLineWidths, "Display"),
                 0.5, 50.0),
          getter(&Prefs::junctionLineWidths_),
          setter(&Prefs::junctionLineWidths_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kProbeTipFontScaleKey, Kind::Number,
                     kDefaultProbeTipFontScale, "Display"),
                 0.1, 10.0),
          getter(&Prefs::probeTipFontScale_),
          setter(&Prefs::probeTipFontScale_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kProbeTipMaxPointsKey, Kind::Number,
                     kDefaultProbeTipMaxPoints, "Display"),
                 4.0, 72.0),
          getter(&Prefs::probeTipMaxPoints_),
          setter(&Prefs::probeTipMaxPoints_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kProbeTipMovePixelsKey, Kind::Number,
                     kDefaultProbeTipMovePixels, "Display"),
                 1.0, 100.0),
          getter(&Prefs::probeTipMovePixels_),
          setter(&Prefs::probeTipMovePixels_)),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kProbeTipDelayMsKey, Kind::Number,
                     kDefaultProbeTipDelayMs, "Display"),
                 0.0, 5000.0),
          getter(&Prefs::probeTipDelayMs_), setter(&Prefs::probeTipDelayMs_)),
      row(F::Preferences,
          def(kDisplayGroup, kScreenThemeKey, Kind::Text,
              QStringLiteral("FollowWindows"), "General"),
          getter(&Prefs::screenTheme_),
          [](Prefs &prefs, const QVariant &value) {
            prefs.screenTheme_ = sch::app::themes::choiceText(
                sch::app::themes::choiceOf(value.toString()));
          }),
      row(F::Preferences,
          ranged(def(kDisplayGroup, kNewTextSizeKey, Kind::Number,
                     kDefaultNewTextSize, "General"),
                 0.1, 100.0),
          getter(&Prefs::newTextSize_), setter(&Prefs::newTextSize_)),

      // QSchEdit.ini [Grid]
      row(F::Preferences,
          def(kGridGroup, kGridVisibleKey, Kind::Bool, kDefaultGridVisible,
              "General"),
          getter(&Prefs::gridVisible_), setter(&Prefs::gridVisible_)),
      row(F::Preferences,
          limited(def(kGridGroup, kGridMinDevicePixelsKey, Kind::Number,
                      kDefaultGridMinDevicePixels, "Display"),
                  1.0, 200.0),
          getter(&Prefs::gridMinDevicePixels_),
          setter(&Prefs::gridMinDevicePixels_)),

      // QSchEdit.ini [Selection]
      row(F::Preferences,
          ranged(def(kSelGroup, kPickRadiusKey, Kind::Number,
                     kDefaultPickRadiusPixels, "Mouse"),
                 1.0, 50.0),
          getter(&Prefs::pickRadiusPixels_), setter(&Prefs::pickRadiusPixels_)),

      // QSchEdit.ini [Zoom]
      row(F::Preferences,
          ranged(def(kZoomGroup, kMinZoomScaleKey, Kind::Number,
                     kDefaultMinZoomScale, "Display"),
                 0.001, 1.0),
          getter(&Prefs::minZoomScale_), setter(&Prefs::minZoomScale_)),
      row(F::Preferences,
          ranged(def(kZoomGroup, kMaxZoomScaleKey, Kind::Number,
                     kDefaultMaxZoomScale, "Display"),
                 1.0, 1000.0),
          getter(&Prefs::maxZoomScale_), setter(&Prefs::maxZoomScale_)),

      // QSchEdit.ini [Files]
      row(F::Preferences,
          ranged(def(kFilesGroup, kDropConfirmCountKey, Kind::Int,
                     kDefaultDropConfirmCount, "General"),
                 0.0, 999.0),
          getter(&Prefs::dropConfirmCount_), setter(&Prefs::dropConfirmCount_)),
      row(F::Preferences,
          ranged(def(kFilesGroup, kMaxRecentFilesKey, Kind::Int,
                     kDefaultMaxRecentFiles, "General"),
                 1.0, kMaxMaxRecentFiles),
          getter(&Prefs::maxRecentFiles_), setter(&Prefs::maxRecentFiles_)),
      row(F::Preferences,
          def(kFilesGroup, kStartupFolderKey, Kind::Text, stockStartupFolder(),
              "General"),
          getter(&Prefs::startupFolder_),
          [](Prefs &prefs, const QVariant &value) {
            prefs.startupFolder_ = QDir::toNativeSeparators(value.toString());
          }),
      row(F::Preferences,
          def(kFilesGroup, kAutoDeleteRawFilesKey, Kind::Bool,
              kDefaultAutoDeleteRawFiles, "General"),
          getter(&Prefs::autoDeleteRawFiles_),
          setter(&Prefs::autoDeleteRawFiles_)),
      row(F::Preferences,
          def(kFilesGroup, kConvertToPngKey, Kind::Bool, kDefaultConvertToPng,
              "General"),
          getter(&Prefs::convertToPng_), setter(&Prefs::convertToPng_)),
      row(F::Preferences,
          def(kFilesGroup, kBlendWithCanvasKey, Kind::Bool,
              kDefaultBlendWithCanvas, "General"),
          getter(&Prefs::blendWithCanvas_), setter(&Prefs::blendWithCanvas_)),
      row(F::Preferences,
          def(kSimulationGroup, kFastMathKey, Kind::Bool, kDefaultFastMath,
              "General"),
          getter(&Prefs::fastMath_), setter(&Prefs::fastMath_)),
      row(F::Preferences,
          def(kFilesGroup, kExcludeModelCommentsKey, Kind::Bool,
              kDefaultExcludeModelComments, ""),
          getter(&Prefs::excludeModelComments_),
          setter(&Prefs::excludeModelComments_)),

      // QSchEdit.ini [QSpice]: Empty is the default -- "QInstallDirKey="
      // would otherwise point everything at the registry root.
      row(F::Preferences,
          def(kQSpiceGroup, kQInstallDirKeyKey, Kind::Text,
              kDefaultQInstallDirKey, ""),
          getter(&Prefs::qInstallDirKey_),
          [](Prefs &prefs, const QVariant &value) {
            const QString key = value.toString().trimmed();
            prefs.qInstallDirKey_ =
                key.isEmpty() ? kDefaultQInstallDirKey : key;
          }),

      // QSchEdit.ini [CodeGen]
      row(F::Preferences,
          def(kCodeGenGroup, kUserTemplateDirKey, Kind::Text, QString(),
              "General"),
          getter(&Prefs::userTemplateDir_),
          [](Prefs &prefs, const QVariant &value) {
            prefs.userTemplateDir_ = value.toString().trimmed();
          }),

      // QSchEdit.ini [Library]
      row(F::Preferences,
          def(kLibraryGroup, kBuiltInsPathKey, Kind::Text, kDefaultBuiltInsPath,
              ""),
          getter(&Prefs::builtInsPath_), setter(&Prefs::builtInsPath_)),
      row(F::Preferences, seededSymDirs, getter(&Prefs::userSymbolDirs_),
          setter(&Prefs::userSymbolDirs_)),

      // QSchEdit_Input.ini [Mouse]
      rowPair(F::Input,
              def(kMouseGroup, kAddModsKey, Kind::Text,
                  modsToStr(kDefaultAddToSelMods), "Mouse"),
              keys(&Prefs::addToSelMods_)),
      rowPair(F::Input,
              def(kMouseGroup, kRemoveModsKey, Kind::Text,
                  modsToStr(kDefaultRemoveFromSelMods), "Mouse"),
              keys(&Prefs::removeFromSelMods_)),
      row(F::Input, seededWheel, getter(&Prefs::reverseMouseWheel_),
          setter(&Prefs::reverseMouseWheel_)),

      // QSchEdit_Input.ini [Mouse], step 2b.  A word not offered is the
      // default.
      row(
          F::Input,
          def(kMouseGroup, kInclusiveBandKey, Kind::Text,
              QStringLiteral("Down"), "Mouse"),
          [](const Prefs &prefs) {
            switch (prefs.inclusiveBand_) {
            case BandDirection::Up:
              return QVariant(QStringLiteral("Up"));
            case BandDirection::Left:
              return QVariant(QStringLiteral("Left"));
            case BandDirection::Right:
              return QVariant(QStringLiteral("Right"));
            case BandDirection::Down:
              break;
            }
            return QVariant(QStringLiteral("Down"));
          },
          [](Prefs &prefs, const QVariant &value) {
            const QString word = value.toString().trimmed();
            const auto    is   = [&word](const char *name) {
              return word.compare(QLatin1String(name), Qt::CaseInsensitive) ==
                     0;
            };
            prefs.inclusiveBand_ = is("Up")      ? BandDirection::Up
                                   : is("Left")  ? BandDirection::Left
                                   : is("Right") ? BandDirection::Right
                                                 : BandDirection::Down;
          }),
      row(
          F::Input,
          def(kMouseGroup, kWheelActionKey, Kind::Text, QStringLiteral("Zoom"),
              "Mouse"),
          [](const Prefs &prefs) {
            return QVariant(prefs.wheelScrolls_ ? QStringLiteral("Scroll")
                                                : QStringLiteral("Zoom"));
          },
          [](Prefs &prefs, const QVariant &value) {
            prefs.wheelScrolls_ =
                value.toString().trimmed().compare(QLatin1String("Scroll"),
                                                   Qt::CaseInsensitive) == 0;
          }),
      row(F::Input,
          def(kMouseGroup, kShiftWheelPansKey, Kind::Bool, true, "Mouse"),
          getter(&Prefs::shiftWheelPans_), setter(&Prefs::shiftWheelPans_)),
      row(F::Input,
          ranged(def(kMouseGroup, kZoomStepPercentKey, Kind::Number, 15.0,
                     "Mouse"),
                 1.0, 100.0),
          getter(&Prefs::zoomStepPercent_), setter(&Prefs::zoomStepPercent_)),
      row(
          F::Input,
          def(kMouseGroup, kZoomTowardKey, Kind::Text,
              QStringLiteral("Pointer"), "Mouse"),
          [](const Prefs &prefs) {
            return QVariant(prefs.zoomAtPointer_ ? QStringLiteral("Pointer")
                                                 : QStringLiteral("Center"));
          },
          [](Prefs &prefs, const QVariant &value) {
            prefs.zoomAtPointer_ =
                value.toString().trimmed().compare(QLatin1String("Center"),
                                                   Qt::CaseInsensitive) != 0;
          }),
      row(F::Input,
          def(kMouseGroup, kRightDragPansKey, Kind::Bool, false, "Mouse"),
          getter(&Prefs::rightDragPans_), setter(&Prefs::rightDragPans_)),
      row(F::Input,
          ranged(def(kMouseGroup, kDragThresholdKey, Kind::Int, 0, "Mouse"),
                 0.0, 50.0),
          getter(&Prefs::dragThreshold_), setter(&Prefs::dragThreshold_)),
  };
}

void Prefs::resetAll() { resetPage(QString()); }

void Prefs::resetPage(const QString &page) {
  for (const Setting &setting : catalog())
    if (page.isEmpty() || page == QLatin1String(setting.def.page))
      setting.set(*this, setting.def.defaultValue);
}

void Prefs::load() {
  QSettings settings(filePath(SettingsFile::Preferences), QSettings::IniFormat);
  QSettings input(filePath(SettingsFile::Input), QSettings::IniFormat);
  QSettings state(filePath(SettingsFile::State), QSettings::IniFormat);

  // Every single-value setting, from the catalog.
  for (const Setting &setting : catalog()) {
    QSettings &file = (setting.file == SettingsFile::Input) ? input : settings;
    setting.set(*this, sch::app::settings::read(file, setting.def));
  }

  readShortcutOverrides(input);

  // QSchEdit's own colors, from the screen's theme.
  applyThemeValues(readTheme(screenTheme()));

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

  recentFiles_ = ini::readPaths(state, kRecentFilesGroup);
  trimRecentFiles();
}

void Prefs::storeGridVisible(bool visible) {
  setGridVisible(visible);

  // Written NOW, this one key only -- see the class comment on sharing
  // the file between instances.
  storeSetting(kGridGroup, kGridVisibleKey);
}

void Prefs::storeExcludeModelComments(bool exclude) {
  excludeModelComments_ = exclude;

  // Written now, this one key only, as storeGridVisible() writes.
  storeSetting(kFilesGroup, kExcludeModelCommentsKey);
}

void Prefs::storeSetting(const char *section, const char *key) const {
  for (const Setting &setting : catalog()) {
    if (qstrcmp(setting.def.section, section) != 0 ||
        qstrcmp(setting.def.key, key) != 0)
      continue;

    QSettings file(filePath(setting.file), QSettings::IniFormat);
    sch::app::settings::write(file, setting.def, setting.get(*this));
    file.sync();
    return;
  }
}

void Prefs::writeMissingDefaults() const {
  const ini::OnlyMissing scope;
  writeAll();

  // Every theme entry too, at its shipped value, so each can be found in
  // the file.
  QSettings themes(filePath(SettingsFile::Themes), QSettings::IniFormat);
  sch::app::themes::writeMissing(themes, themeEntries());
  themes.sync();
}

sch::app::themes::ScreenChoice Prefs::screenThemeChoice() const {
  return sch::app::themes::choiceOf(screenTheme_);
}

sch::app::themes::Theme Prefs::screenTheme() const {
  return sch::app::themes::screenTheme(screenThemeChoice());
}

void Prefs::storeUserSymbolDirectoriesText(const QString &text) {
  userSymbolDirs_ = text;
  storeSetting(kLibraryGroup, kUserSymbolDirsKey);
}

const QList<sch::app::themes::Entry> &Prefs::ownThemeEntries() {
  using sch::app::themes::Entry;
  using sch::app::themes::Kind;

  // Light is the old default of each; Dark a first guess; Print as Light
  // (Robert, 2026-12-24).  Only Do Not Stuff and the anchor mark print.
  const auto own = [](const char *key, const char *label, const char *tip,
                      Kind kind, const QString &light, const char *dark,
                      bool printed) {
    Entry entry;
    entry.key     = QString::fromLatin1(key);
    entry.label   = QCoreApplication::translate("Prefs", label);
    entry.tip     = QCoreApplication::translate("Prefs", tip);
    entry.kind    = kind;
    entry.printed = printed;
    entry.shipped = {light, QString::fromLatin1(dark), light};
    return entry;
  };
  const auto hex = [](const QColor &color) {
    return sch::app::themes::textOf(color);
  };

  static const QList<Entry> entries = {
      own("SelectionHighlight", "Selection highlight",
          "The outline of selected items.", Kind::Color,
          hex(kDefaultSelHiLiteColor), "#3CDC3C", false),
      own("AttributeTether", "Attribute tether",
          "The dashed line joining a selected attribute to its symbol.",
          Kind::Color, hex(kDefaultTetherColor), "#FF5050", false),
      own("CurrentMark", "Current pin or attribute mark",
          "The mark on the pin or attribute whose Symbol Properties row is "
          "current.",
          Kind::Color, hex(kDefaultPartMarkColor), "#FF5050", false),
      own("SelectionFlash", "Selection flash",
          "The brief flash of a selected item's outline when its row is "
          "chosen in Symbol Properties.",
          Kind::Color, hex(kDefaultSelFlashColor), "#FF5050", false),
      own("DoNotStuff", "Do Not Stuff",
          "Parts marked Do Not Stuff or Stuff With Jumper: Lines, fill, and "
          "text.",
          Kind::Color, hex(kDefaultDoNotStuffColor), "#6E6E6E", true),
      own("AnchorMarkLine", "Text anchor mark outline",
          "The mark showing where a text's anchor is.", Kind::ColorOrNone,
          QStringLiteral("#000000"), "#E6E6E6", true),
      own("AnchorMarkFill", "Text anchor mark fill",
          "The inside of the anchor mark.", Kind::ColorOrNone,
          QStringLiteral("#FFFFFF"), "#1E1E24", true),
      own("ProbeTipText", "Operating-point tooltip text",
          "Automatic: The theme's net label color.", Kind::ColorOrAuto,
          sch::app::themes::autoText(), "auto", false),
      own("ProbeTipBackground", "Operating-point tooltip background",
          "Automatic: The theme's background.", Kind::ColorOrAuto,
          sch::app::themes::autoText(), "auto", false),
  };
  return entries;
}

QList<sch::app::themes::Entry> Prefs::themeEntries() {
  QList<sch::app::themes::Entry> entries = sch::app::themes::drawingEntries();
  entries.append(ownThemeEntries());
  return entries;
}

sch::app::themes::Values Prefs::readTheme(sch::app::themes::Theme theme) {
  QSettings file(filePath(SettingsFile::Themes), QSettings::IniFormat);
  return sch::app::themes::read(file, themeEntries(), theme);
}

void Prefs::applyThemeValues(const sch::app::themes::Values &values) {
  namespace themes = sch::app::themes;

  // A value missing or unreadable leaves the setting as it was.
  const auto color = [&values](const char *key, QColor &target) {
    const QString text = values.value(QString::fromLatin1(key));
    if (themes::isNone(text)) {
      target = QColor(Qt::transparent);
      return;
    }
    const QColor value = themes::colorOf(text);
    if (value.isValid()) target = value;
  };
  // Kept as text: SchView turns "auto" into the theme's colors.
  const auto colorOrAuto = [&values](const char *key, QString &target) {
    const QString text = values.value(QString::fromLatin1(key));
    if (themes::isAuto(text) || themes::colorOf(text).isValid()) target = text;
  };

  color("SelectionHighlight", selHiLiteColor_);
  color("AttributeTether", tetherColor_);
  color("CurrentMark", partMarkColor_);
  color("SelectionFlash", selFlashColor_);
  color("DoNotStuff", doNotStuffColor_);
  color("AnchorMarkLine", anchorMarkLine_);
  color("AnchorMarkFill", anchorMarkFill_);
  colorOrAuto("ProbeTipText", probeTipTextColor_);
  colorOrAuto("ProbeTipBackground", probeTipBackColor_);
}

void Prefs::importQSpiceDefaults() {
  for (const Setting &setting : catalog()) {
    if (setting.def.qspiceSeed == nullptr) continue;

    QSettings file(filePath(setting.file), QSettings::IniFormat);
    if (sch::app::settings::contains(file, setting.def)) continue;

    // QSpice's value, or the default when QSpice has none.  A yes/no is
    // "true" or anything else, as QSpice writes it.
    const QString qspice =
        sch::link::prefs::valueText(QLatin1String(setting.def.qspiceSeed))
            .trimmed();
    QVariant value = setting.def.defaultValue;
    if (!qspice.isEmpty())
      value = (setting.def.kind == sch::app::settings::Kind::Bool)
                  ? QVariant(qspice.compare(QLatin1String("true"),
                                            Qt::CaseInsensitive) == 0)
                  : QVariant(qspice);

    setting.set(*this, value);
    sch::app::settings::write(file, setting.def, setting.get(*this));
    file.sync();
  }
}

void Prefs::writeAll() const {
  QSettings settings(filePath(SettingsFile::Preferences), QSettings::IniFormat);
  QSettings input(filePath(SettingsFile::Input), QSettings::IniFormat);

  // Every single-value setting, from the catalog -- but not one whose
  // first value is QSpice's: importQSpiceDefaults() writes it, and only
  // while the file doesn't have it.
  for (const Setting &setting : catalog()) {
    if (setting.def.qspiceSeed != nullptr) continue;
    QSettings &file = (setting.file == SettingsFile::Input) ? input : settings;
    sch::app::settings::write(file, setting.def, setting.get(*this));
  }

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

  // The overrides, each set in its own section -- the schematic's moved
  // out of the section before the split.
  const QList<
      std::pair<const char *, const QMap<QString, QList<QKeySequence>> *>>
      shortcutGroups = {{kSchShortcutsGroup, &schShortcutOverrides},
                        {kSymShortcutsGroup, &symShortcutOverrides},
                        {kComponentHotkeysGroup, &componentHotkeys_}};
  for (const std::pair<const char *, const QMap<QString, QList<QKeySequence>> *>
           &group : shortcutGroups) {
    input.beginGroup(group.first);
    for (QMap<QString, QList<QKeySequence>>::const_iterator it =
             group.second->constBegin();
         it != group.second->constEnd(); ++it) {
      if (ini::onlyMissing() && input.contains(it.key())) continue;
      input.setValue(it.key(), shortcutsText(it.value()));
    }
    input.endGroup();
  }
  if (!schShortcutOverrides.isEmpty()) input.remove(kShortcutsGroup);

  // The recent list is NOT written here: it is shared, and only ever
  // changed by its own read-modify-write -- see addRecentFile().

  settings.sync();
  input.sync();
}
