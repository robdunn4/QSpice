#pragma once

class QSettings;

#include <SettingsCatalog.h>
#include <SettingsFiles.h>
#include <Themes.h>

#include <QColor>
#include <QKeySequence>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>

#include <functional>

namespace sch::render {
struct RenderStyle;
}

// User-configurable interaction preferences: which modifier keys add to or
// remove from the current selection during a rubber-band drag, per-action
// keyboard shortcut overrides, and the grid's visibility and fading.  The
// grid's spacings and look are fixed (10-unit and 100-unit dots, 1000-unit
// crosses), and so is snapping (SchViewInteract).
//
// Persisted to settings files in the Preferences folder (SchApp's
// SettingsFiles.h): QSchEdit.ini for preferences, QSchEdit_Input.ini
// for the selection modifiers, wheel direction, and shortcuts, and
// QSchEdit_State.ini for the recent list and last templates.
//
// No editing UI exists yet for the shortcut/modifier settings —
// Preferences/Color Preferences are still menu stubs — but the data model
// and load()/save() plumbing are in place now so a future preferences
// dialog only needs to read/write this object. Grid visibility IS already
// exposed directly from the View menu/toolbar (Show Grid).
class Prefs {
public:
  Qt::KeyboardModifiers addToSelMods() const noexcept { return addToSelMods_; }

  void setAddToSelMods(Qt::KeyboardModifiers mods) noexcept {
    addToSelMods_ = mods;
  }

  Qt::KeyboardModifiers removeFromSelMods() const noexcept {
    return removeFromSelMods_;
  }

  void setRemoveFromSelMods(Qt::KeyboardModifiers mods) noexcept {
    removeFromSelMods_ = mods;
  }

  // Which document's shortcuts: a schematic's and a symbol's are kept
  // FULLY SEPARATE (Robert, 2026-11-17), though the actions are shared --
  // QSpice's two editors give some commands different keys.
  enum class ShortcutSet { Schematic, Symbol };

  // Per-action shortcut overrides, keyed by QAction::objectName()
  // ("actSave") -- [SchematicShortcuts] and [SymbolShortcuts] in
  // QSchEdit_Input.ini. ([Shortcuts], from before the split, is read as
  // the schematic's until those are saved.) A command may have several
  // shortcuts, aliases of one another, separated by "; ":
  // "actPlaceTxt=T; .". An action with no entry keeps its default
  // shortcuts. An entry may also remove them: "actPrint=none" -- kept
  // here as an EMPTY list, so hasShortcutOverride() tells "none" from
  // "no entry".
  bool hasShortcutOverride(ShortcutSet set, const QString &actId) const {
    return overridesOf(set).contains(actId);
  }

  QList<QKeySequence> shortcutOverride(ShortcutSet    set,
                                       const QString &actId) const {
    return overridesOf(set).value(actId);
  }

  // Replaces every override of `set` -- here and in its section of the
  // .ini, which is rewritten to hold exactly these (other settings
  // untouched). An empty list is written "none".
  void
  saveShortcutOverrides(ShortcutSet                               set,
                        const QMap<QString, QList<QKeySequence>> &overrides);

  // Re-reads both sections, and the component hotkeys -- after another
  // instance changed them.
  void reloadShortcutOverrides();

  // [ComponentHotkeys]: A built-in file's keys where they are not its
  // default, by file name ("R.qsch=Ctrl+R" or "T.qsch=none").  Kept for
  // a file not loaded now, until Reset All (Robert, 2026-12-25).
  const QMap<QString, QList<QKeySequence>> &componentHotkeys() const {
    return componentHotkeys_;
  }

  // Replaces them all, here and in the .ini's section.
  void saveComponentHotkeys(const QMap<QString, QList<QKeySequence>> &hotkeys);

  // A command's shortcuts as the .ini writes them, and back.
  static QString shortcutsText(const QList<QKeySequence> &shortcuts);
  static QList<QKeySequence> shortcutsFromText(const QString &text);

  // How "no shortcut" is written.
  static constexpr const char *kNoShortcut = "none";

  bool gridVisible() const noexcept { return gridVisible_; }

  void setGridVisible(bool visible) noexcept { gridVisible_ = visible; }

  // Sets AND writes the one key immediately -- for the View > Grid
  // toggle, the only setting changed from the UI.
  void storeGridVisible(bool visible);

  // Registry key under which QSpice keeps its settings -- the VENDOR
  // key, one level above QSPICE. Everything QSpice-related in the
  // registry is built from it: [Preferences] for the colors, and
  // InstallDir for where QSpice is installed.
  //
  // A preference rather than a constant so a non-standard installation
  // can be pointed at without rebuilding.
  const QString &qInstallDirKey() const noexcept { return qInstallDirKey_; }

  void setQInstallDirKey(const QString &key) { qInstallDirKey_ = key; }

  static const QString kDefaultQInstallDirKey;

  // Code templates (SchCodeGen): a folder of the user's own, read after
  // the shipped CodeGen folder, so its templates survive an update and
  // replace shipped ones of the same title -- [CodeGen] UserTemplateDir.
  // Empty: none. Write the path with '/' or doubled '\\': QSettings reads
  // a single backslash as an escape.
  const QString &userTemplateDir() const noexcept { return userTemplateDir_; }

  // The template last chosen for `kind` ("cpp"), by title -- the dialog
  // opens on it. Read and written straight from and to the file
  // ([CodeGen] Last_<kind>), as the recent list is: several instances
  // share it.
  static QString lastTemplate(const QString &kind);
  static void    setLastTemplate(const QString &kind, const QString &title);

  // OBSOLETE, read once: the editor a "Don't ask again" box remembered
  // for non-Digital Mars code ([CodeGen] NonDmcEditor), before the DLL
  // tools' OtherEditor setting. DllTools::load() moves it there and
  // clears it -- setNonDmcEditor() with an empty name removes the line.
  static QString nonDmcEditor();
  static void    setNonDmcEditor(const QString &editor);

  // Folder holding the built-in symbol library -- one .qsch per hotkey.
  // See SchBuiltIns. As written: a leading kExeFolderToken not yet
  // expanded -- see expandBuiltInsPath().
  const QString &builtInsPath() const noexcept { return builtInsPath_; }

  void setBuiltInsPath(const QString &path) { builtInsPath_ = path; }

  // "[QSchEdit Folder]" -- the folder the program runs from, named
  // after the program (Version::kProgramName), so a rename carries
  // through. Readable as it stands in the ini's "default:" comment.
  static const QString kExeFolderToken;

  // [QSchEdit Folder]/Built_Ins: the folder beside the program, so an
  // installed copy finds its own library wherever it was put. A forward
  // slash, because QSettings doubles a backslash in the ini.
  static const QString kDefaultBuiltInsPath;

  // `path` with a leading kExeFolderToken replaced by programFolder(), in
  // native separators.
  static QString expandBuiltInsPath(const QString &path);

  // The QSpice installation's symbol folders the Symbols & IP browser
  // shows, in order, after Built-Ins and before the user's own folders
  // (QSpice's UserSymbolDirectories, which stay QSpice's). From
  // [SymbolBrowser] in the settings file, one per key:
  //
  //   Folder1=Behavioral | {QSpice}/Behavioral
  //   Folder2=Qorvo | {QSpice}/Qorvo
  //   Folder3=Skyworks | {QSpice}/Skyworks
  //
  // The label is what the browser shows; the path may start with
  // {QSpice}, the installation folder, or be any absolute path. Keys are
  // taken in their numeric order (Folder2 before Folder10). With no
  // Folder keys at all, stockBrowserFolders() -- which is also what
  // writeMissingDefaults() writes, so the list can be found and edited.
  struct BrowserFolder {
    QString label;
    QString path; // as written: {QSpice} not yet expanded
  };

  const QList<BrowserFolder> &browserFolders() const noexcept {
    return browserFolders_;
  }

  static QList<BrowserFolder> stockBrowserFolders();

  // `path` with a leading {QSpice} replaced by `installPath`, in native
  // separators. Empty if it needs the installation folder and that is
  // not known.
  static QString expandBrowserPath(const QString &path,
                                   const QString &installPath);

  // How many schematic units wide an EMPTY new schematic view shows.
  //
  // Only for an empty document: one with content is fitted to that
  // content instead, which is what anyone opening a file wants.
  double newSchViewWidth() const noexcept { return newSchViewWidth_; }

  void setNewSchViewWidth(double units) noexcept { newSchViewWidth_ = units; }

  static constexpr double kDefaultNewSchViewWidth = 5000.0;

  // Edge panning -- see SchView's pointer guard. While content follows
  // the pointer (a placement, a drag, a wire or shape being drawn), a
  // pointer within the band along the view's edge pans the view toward
  // that edge, slowly at the band's inner side and up to the speed at
  // the edge itself. Screen pixels, so it feels the same at any zoom.
  double edgePanBand() const noexcept { return edgePanBand_; }
  double edgePanSpeed() const noexcept { return edgePanSpeed_; }

  // LATER REVIEW: QSpice's EnableAutoPanning ([Preferences], new in a
  // recent build, "true" by default) is not read. Presumably it turns
  // QSpice's own edge panning on and off; what turning it off does in
  // QSpice has not been checked. Edge panning here is always on.

  static constexpr double kDefaultEdgePanBand  = 20.0;  // pixels
  static constexpr double kDefaultEdgePanSpeed = 300.0; // pixels per second

  // The text anchor mark's outline and fill: Part of each theme (see
  //   themeEntries()), "none" being fully transparent.
  QColor anchorMarkLine() const noexcept { return anchorMarkLine_; }
  QColor anchorMarkFill() const noexcept { return anchorMarkFill_; }

  // These colors written into `style`, the RenderStyle about to be made
  // current -- after QSpice's are.
  void applyOwnColors(sch::render::RenderStyle &style) const;

  // A color as [Colors] writes it, and back -- `fallback` for text that
  // is not one.
  static QString colorText(const QColor &color);
  static QColor  colorFromText(const QString &text, const QColor &fallback);

  // Dropping MORE than this many schematics from Explorer asks first --
  // each opens in a window of its own. 0 never asks. [Files]
  // DropConfirmCount in the settings file; no dialog edits it yet.
  int  dropConfirmCount() const noexcept { return dropConfirmCount_; }
  void setDropConfirmCount(int count) noexcept { dropConfirmCount_ = count; }

  static constexpr int kDefaultDropConfirmCount = 5;

  // Delete the .qraw and .qopraw files this window's simulations wrote
  // when the window closes -- as QSpice's own AutoDeleteRawFiles. Files
  // no run of ours wrote are never touched. [Files] AutoDeleteRawFiles;
  // no dialog edits it yet.
  bool autoDeleteRawFiles() const noexcept { return autoDeleteRawFiles_; }

  static constexpr bool kDefaultAutoDeleteRawFiles = true;

  // A BMP or TIFF picture pasted or inserted is converted to PNG: The
  // same pixels in a fraction of the bytes.  QSpice stores a picture
  // pasted there as 32-bit BMP.  [Files] ConvertToPng; no dialog edits it
  // yet.
  bool convertToPng() const noexcept { return convertToPng_; }

  static constexpr bool kDefaultConvertToPng = true;

  // A picture pasted or inserted with clear areas has them blended with
  // QSpice's canvas color, which QSpice then shows there -- it ignores
  // transparency.  [Files] BlendWithCanvas; no dialog edits it yet.
  bool blendWithCanvas() const noexcept { return blendWithCanvas_; }

  static constexpr bool kDefaultBlendWithCanvas = true;

  // Which simulator Run Simulation starts: QSPICE64.exe (64-bit math)
  // when true, QSPICE80.exe (80-bit math) when false.  QSchEdit's own
  // setting (Robert, 2026-12-23): QSpice's FastMath in the registry is
  // not read.  [Simulation] FastMath.
  bool fastMath() const noexcept { return fastMath_; }

  static constexpr bool kDefaultFastMath = true;

  // Themes (Robert, 2026-12-24): Which one the screen is drawn with --
  // Light, Dark, or Follow Windows (the default).  [Display] ScreenTheme.
  sch::app::themes::ScreenChoice screenThemeChoice() const;
  sch::app::themes::Theme        screenTheme() const;

  // The size given to new text and net labels, written into the file
  // with each.  The same in every theme.  [Display] NewTextSize.
  double newTextSize() const noexcept { return newTextSize_; }

  static constexpr double kDefaultNewTextSize = 1.0;

  // The user symbol folders, as QSpice's registry writes them (see
  // sch::link::prefs::userSymbolDirectoriesText()).  The first time,
  // QSpice's; from then on QSchEdit's own -- the two are not kept the
  // same (Robert, 2026-12-24).  [Library] UserSymbolDirectories.
  QString userSymbolDirectoriesText() const { return userSymbolDirs_; }
  void    storeUserSymbolDirectoriesText(const QString &text);

  // Every theme entry: The drawing's (themes::drawingEntries()), then
  // QSchEdit's own -- the selection colors, Do Not Stuff, the text
  // anchor mark, and the operating-point tooltip.
  static QList<sch::app::themes::Entry>        themeEntries();
  static const QList<sch::app::themes::Entry> &ownThemeEntries();

  // A theme's values as QSchEdit_Themes.ini has them, shipped values
  // for any missing.
  static sch::app::themes::Values readTheme(sch::app::themes::Theme theme);

  // QSchEdit's own entries of `values` taken into these settings: The
  // selection colors and the rest.
  void applyThemeValues(const sch::app::themes::Values &values);

  // Autogenerate Symbol's Exclude Comments, as last chosen: Comments in
  // the model text are left out of the symbol, as QSpice leaves them out.
  // [Files] ExcludeModelComments, written when the dialog is answered.
  bool excludeModelComments() const noexcept { return excludeModelComments_; }
  void storeExcludeModelComments(bool exclude);

  static constexpr bool kDefaultExcludeModelComments = false;

  // The wheel zooms the other way: toward you to zoom in.
  // QSchEdit_Input.ini [Mouse] ReverseMouseWheel. Missing from the file,
  // it is taken from QSpice's ReverseMouseWheelSense -- see
  // importQSpiceDefaults() -- and from then on is ours alone.
  bool reverseMouseWheel() const noexcept { return reverseMouseWheel_; }

  static constexpr bool kDefaultReverseMouseWheel = false;

  // The rest of the mouse (step 2b; Robert, 2026-12-22), all in
  // QSchEdit_Input.ini [Mouse].

  // Which way a band is dragged to select everything it TOUCHES; the
  // opposite way selects only what it encloses.  On screen, so the
  // view's Y-flip doesn't enter into it.  InclusiveBandDirection: "Down"
  // (the default, as before), "Up", "Left", or "Right".
  enum class BandDirection { Down, Up, Left, Right };
  BandDirection inclusiveBandDirection() const noexcept {
    return inclusiveBand_;
  }

  // The wheel scrolls and Ctrl+wheel zooms, instead of the other way
  // round.  WheelAction: "Zoom" (the default) or "Scroll".
  bool wheelScrolls() const noexcept { return wheelScrolls_; }

  // Shift+wheel scrolls sideways.  ShiftWheelPans, on by default.
  bool shiftWheelPans() const noexcept { return shiftWheelPans_; }

  // How much one wheel notch zooms, in percent.  ZoomStepPercent, 1 to
  // 100; 15 as before.
  double zoomStepPercent() const noexcept { return zoomStepPercent_; }

  // The wheel zooms toward the pointer, or toward the window's center.
  // ZoomToward: "Pointer" (the default) or "Center".
  bool zoomAtPointer() const noexcept { return zoomAtPointer_; }

  // A right-drag pans the view as a middle-drag does; a right-click
  // without moving does what it always did.  RightDragPans, off by
  // default.  See InteractController.
  bool rightDragPans() const noexcept { return rightDragPans_; }

  // How far the pointer moves, in pixels, before a press becomes a drag.
  // DragThreshold: 0 (the default) is Windows' own setting, 1 to 50 a
  // distance of one's own.  Used through QApplication::startDragDistance()
  // -- see MainWin::applyDragThreshold().
  int dragThreshold() const noexcept { return dragThreshold_; }

  // The remaining defaults, named so that ONE constant feeds both the
  // member's initial value and the "default:" note written into the
  // settings file. Two copies of a default drift apart eventually, and
  // the file would then document something untrue.
  static constexpr bool   kDefaultGridVisible         = false;
  static constexpr bool   kDefaultShowResistorOrient  = true;
  static constexpr double kDefaultJumperWidthPx       = 3.0;
  static constexpr double kDefaultJunctionLineWidths  = 10.0;
  static constexpr double kDefaultGridMinDevicePixels = 20.0;
  static constexpr double kDefaultProbeTipFontScale   = 1.5;
  static constexpr double kDefaultProbeTipMovePixels  = 8.0;
  static constexpr double kDefaultProbeTipDelayMs     = 300.0;
  static constexpr double kDefaultProbeTipMaxPoints   = 12.0;

  static const QColor kDefaultDoNotStuffColor;

  static constexpr Qt::KeyboardModifiers kDefaultAddToSelMods =
      Qt::ShiftModifier;
  static constexpr Qt::KeyboardModifiers kDefaultRemoveFromSelMods =
      Qt::AltModifier | Qt::ShiftModifier;

  // Color for a component marked DO NOT STUFF or STUFF WITH JUMPER --
  // every part of it, lines, fill and text alike.
  //
  // A preference rather than a registry value: QSpice evidently has one
  // but it is not among the CAD colors in [Preferences], so there is
  // nothing to read.
  QColor doNotStuffColor() const noexcept { return doNotStuffColor_; }

  void setDoNotStuffColor(const QColor &c) { doNotStuffColor_ = c; }

  // How wide the jumper across a "stuff with jumper" component is
  // drawn, in DEVICE PIXELS.
  //
  // Wider than an ordinary wire on purpose: a link soldered across a
  // part is not the same thing as a wire that happens to run past it,
  // and the extra weight is what says so at a glance.
  double jumperWidthPx() const noexcept { return jumperWidthPx_; }

  void setJumperWidthPx(double px) noexcept { jumperWidthPx_ = px; }

  // Junction dot RADIUS, in multiples of the default line thickness
  // (CADlineWidth + 1 schematic units). The dot is in schematic units,
  // so it scales with the drawing -- see SchItemJunction::dotRadius().
  double junctionLineWidths() const noexcept { return junctionLineWidths_; }

  void setJunctionLineWidths(double n) noexcept { junctionLineWidths_ = n; }

  // The operating-point tooltip shown over a wire or component after a
  // run (see SchView::setProbeCbs()), all under [Display]:
  //
  //   ProbeTipFontScale   its text, as a multiple of a default-size net
  //                       label AT THE CURRENT ZOOM -- 1 draws it the
  //                       same size as the labels on the sheet; the
  //                       default, 1.5, half as large again
  //   ProbeTipMaxPoints   the largest that text gets, in points, however
  //                       far the drawing is zoomed in
  //   ProbeTipMovePixels  how far the cursor may drift, in screen pixels,
  //                       before it goes
  //   ProbeTipDelayMs     how long the cursor must rest before it shows
  //   ProbeTipTextColor   its text and border, and its background, as a
  //   ProbeTipBackColor   color name ("#ff0000", "red"); "auto" -- the
  //                       default -- takes the net labels' text color
  //                       and the schematic's background from QSpice
  double  probeTipFontScale() const noexcept { return probeTipFontScale_; }
  double  probeTipMaxPoints() const noexcept { return probeTipMaxPoints_; }
  double  probeTipMovePixels() const noexcept { return probeTipMovePixels_; }
  double  probeTipDelayMs() const noexcept { return probeTipDelayMs_; }
  QString probeTipTextColor() const { return probeTipTextColor_; }
  QString probeTipBackColor() const { return probeTipBackColor_; }

  static const QString kProbeTipAutoColor; // "auto"

  // Draws a small "+" beside pin 0 of every resistor, showing which way
  // round it is.  QSpice has no such mark.  On by default (Robert,
  // 2026-12-22).
  bool showResistorOrient() const noexcept { return showResistorOrient_; }

  void setShowResistorOrient(bool show) noexcept { showResistorOrient_ = show; }

  // On-screen gap (in device pixels) at which a grid tier -- the fixed
  // 10-unit dots, 100-unit dots or 1000-unit crosses -- disappears as
  // the view zooms out. Each tier fades in over the range from this to
  // twice this.
  // Display only; no effect on snapping.
  qreal gridMinDevicePixels() const noexcept { return gridMinDevicePixels_; }

  void setGridMinDevicePixels(qreal pixels) noexcept {
    gridMinDevicePixels_ = (pixels < 1.0) ? 1.0 : pixels;
  }

  // Zoom limits, as view scale factors (1.0 = one model unit per device
  // pixel). The minimum is what governs how far you can zoom OUT.
  //
  // The old fixed floor of 0.1 was far too high in practice: a typical
  // sheet already needs roughly 0.2 just to fit the viewport, so there
  // was barely a factor of two of zoom-out left beyond Zoom to Fit --
  // not enough to see a large sheet's surroundings or to work with
  // content placed well outside the current content bounds.
  qreal minZoomScale() const noexcept { return minZoomScale_; }

  void setMinZoomScale(qreal scale) noexcept {
    minZoomScale_ = (scale <= 0.0) ? kDefaultMinZoomScale : scale;
  }

  qreal maxZoomScale() const noexcept { return maxZoomScale_; }

  void setMaxZoomScale(qreal scale) noexcept {
    maxZoomScale_ = (scale <= 0.0) ? kDefaultMaxZoomScale : scale;
  }

  static constexpr qreal kDefaultMinZoomScale = 0.02;
  static constexpr qreal kDefaultMaxZoomScale = 20.0;

  // Outline color for selected elements. Applied to SelHiLiteStyle (see
  // SelHiLiteItem.h) once at startup -- the highlight is drawn from a
  // header-only template with no access to this object, so the value is
  // pushed there rather than pulled from here.
  // How close a click has to be to a connection point -- a wire
  // endpoint, a net anchor, a junction -- to pick THAT POINT rather
  // than the element under the cursor.
  //
  // In DEVICE PIXELS, converted to scene units through the current view
  // scale at pick time. A fixed scene distance would be unusably tight
  // zoomed out and absurdly loose zoomed in, since the whole point is
  // that the target should feel the same size on screen.
  qreal pickRadiusPixels() const noexcept { return pickRadiusPixels_; }

  void setPickRadiusPixels(qreal pixels) noexcept {
    pickRadiusPixels_ = (pixels <= 0.0) ? kDefaultPickRadiusPixels : pixels;
  }

  // Big enough to hit comfortably, small enough not to swallow clicks
  // meant for the wire body itself.
  static constexpr qreal kDefaultPickRadiusPixels = 7.0;

  // Color of the dashed line joining a selected attribute label to
  // its symbol. Distinct from the selection highlight: the tether says
  // "this belongs to that", not "this is selected".
  QColor tetherColor() const noexcept { return tetherColor_; }

  void setTetherColor(const QColor &color) noexcept {
    if (color.isValid()) tetherColor_ = color;
  }

  static const QColor kDefaultTetherColor;

  QColor selHiLiteColor() const noexcept { return selHiLiteColor_; }

  void setSelHiLiteColor(const QColor &color) noexcept {
    if (color.isValid()) selHiLiteColor_ = color;
  }

  static const QColor kDefaultSelHiLiteColor;

  // The mark on a pin or attribute whose Symbol Properties row is
  // current, and the brief flash of a selected one's outline when its row
  // is chosen. QSchEdit.ini only for now (Robert, 2026-12-03).
  QColor partMarkColor() const noexcept { return partMarkColor_; }
  void   setPartMarkColor(const QColor &color) noexcept {
    if (color.isValid()) partMarkColor_ = color;
  }
  QColor selFlashColor() const noexcept { return selFlashColor_; }
  void   setSelFlashColor(const QColor &color) noexcept {
    if (color.isValid()) selFlashColor_ = color;
  }

  static const QColor kDefaultPartMarkColor;
  static const QColor kDefaultSelFlashColor;

  // Most-recently-opened file paths, most recent first. At most
  // maxRecentFiles() entries: [Files] MaxRecentFiles in the settings
  // file, 1 to kMaxMaxRecentFiles, default kDefaultMaxRecentFiles. No
  // dialog edits it yet. (Not in [RecentFiles], which is rewritten
  // whole.)
  static constexpr int kDefaultMaxRecentFiles = 20;
  static constexpr int kMaxMaxRecentFiles     = 99;

  int maxRecentFiles() const noexcept { return maxRecentFiles_; }

  // The Startup folder (Robert, 2026-12-21): Each new window's working
  // folder, where its file dialogs start until it opens or saves a file
  // elsewhere -- see MainWin::workingFolder.  [Files] StartupFolder; "[]"
  // (the default) is stockStartupFolder().  Native separators.  See
  // MainWin::startupFolder() for creating it.
  const QString &startupFolder() const noexcept { return startupFolder_; }

  // Documents\QSchEdit\Projects, beside the Preferences folder -- one for
  // Debug and Release builds alike.  Documents is Windows' own, wherever
  // it has been moved (OneDrive, say).
  static QString stockStartupFolder();

  QStringList recentFiles() const noexcept { return recentFiles_; }

  // Moves path to the front of the list (removing any existing
  // occurrence first, so re-opening an already-listed file moves it up
  // rather than creating a duplicate entry), then trims to
  // maxRecentFiles().
  void addRecentFile(const QString &path);

  // Re-reads the shared list, so a menu shows files other instances
  // have added since this one started.
  void refreshRecentFiles();

  // Drops a path from the recent list -- for one that no longer exists.
  void removeRecentFile(const QString &path);

  // Loads from the INI file next to the executable, if present.
  // Values not found in the file keep their existing (default) settings.
  void load();

  // Writes the defaults that are MISSING from the INI file, so every
  // setting appears there to be found and edited.
  //
  // SEVERAL INSTANCES share this file (one document per process), so it
  // is never rewritten wholesale from one instance's memory -- that let
  // the last window to close undo everything the others had changed.
  // Instead: missing defaults are written once at startup, and each
  // runtime change writes just its own key when it happens.
  void writeMissingDefaults() const;

  // The settings whose FIRST value comes from QSpice's registry, written
  // when missing from the file: ReverseMouseWheel, from
  // ReverseMouseWheelSense (false when QSpice has none). Not done by
  // writeMissingDefaults(), which runs before the registry is read. Call
  // after sch::link::prefs::load().
  void importQSpiceDefaults();

protected:
  // Every key, through the default-marker helpers. Called only by
  // writeMissingDefaults(), which makes it skip keys already present.
  void writeAll() const;

  // Writes the catalog row for `section` and `key` alone, at once.
  void storeSetting(const char *section, const char *key) const;

  // Cuts recentFiles_ to maxRecentFiles_.
  void trimRecentFiles();

public:
  // The folder the program's own files live in -- beside the executable;
  // two levels up in a Debug build (SchApp's settings::programFolder()).
  // What kExeFolderToken stands for.
  static QString programFolder();

  // QSchEdit's settings files, all in the Preferences folder (Robert,
  // 2026-12-21).  Each has its own layout version -- see SchApp's
  // SettingsFiles.h.
  enum class SettingsFile {
    Preferences, // QSchEdit.ini: What the Preferences dialogs edit
    Input,       // QSchEdit_Input.ini: Shortcuts and mouse
    State,       // QSchEdit_State.ini: Layout, recent files, last choices
    Themes,      // QSchEdit_Themes.ini: Light, Dark, and Print
    DllTools     // QSchEdit_DllTools.ini: Compilers and editors
  };

  // "QSchEdit_Input.ini".
  static QString fileName(SettingsFile file);

  // Its name, Kind, and layout version for SchApp's SettingsFiles.
  static sch::app::settings::FileSpec fileSpec(SettingsFile file);

  // "QSchEdit 0.6.15": What a settings file's WrittenBy says.
  static QString writtenBy();

  // The file to open: In the Preferences folder, or a session copy when
  // it isn't saved -- see SchApp's settings::path().
  static QString filePath(SettingsFile file);

  // The file in the Preferences folder, for messages.
  static QString folderFilePath(SettingsFile file);

  // Once at startup, before anything is read: The Preferences folder
  // checked and each file's [File] section -- see settings::setUp().
  // Empty, or why the folder can't be written.
  static QString setUpFiles();

  // One row of the settings catalog (step 1b; Robert, 2026-12-21): Where
  // a single-value setting is kept and how (SchApp's SettingsCatalog.h),
  // and how it is taken from and put into this object.  See catalog().
  struct Setting {
    SettingsFile                                   file;
    sch::app::settings::Def                        def;
    std::function<QVariant(const Prefs &)>         get;
    std::function<void(Prefs &, const QVariant &)> set;
  };

  // Every single-value setting.  Made afresh on each call: Some defaults
  // (the Startup folder) depend on where Documents is.
  //
  // A setting with no page is in the ini file only.  The colors are among
  // them for now (Robert, 2026-12-22): The selection, Do Not Stuff, text
  // anchor mark, and operating-point tooltip colors belong with the other
  // color settings, to be shown there in step 4 (themes).  So is the new
  // schematic's width.
  static QList<Setting> catalog();

  // Every setting, or those of one Preferences page (Setting::def.page),
  // back to its default -- here only; nothing is written.  For the
  // Preferences dialog's Reset buttons (step 2).
  void resetAll();
  void resetPage(const QString &page);

  // The help pages: QSchEdit_Help in programFolder().
  static QString helpFolder();

protected:
  void readShortcutOverrides(QSettings &settings);

  static QString               modsToStr(Qt::KeyboardModifiers mods);
  static Qt::KeyboardModifiers modsFromStr(const QString &txt);

  // Trailing underscore marks fields that would otherwise collide with
  // their own same-named public accessor above (e.g. gridSpacing() vs
  // a plain gridSpacing field) now that the m_ prefix is gone. Fields
  // with no such collision (schShortcutOverrides) stay plain.
  Qt::KeyboardModifiers addToSelMods_      = kDefaultAddToSelMods;
  Qt::KeyboardModifiers removeFromSelMods_ = kDefaultRemoveFromSelMods;

  QMap<QString, QList<QKeySequence>> schShortcutOverrides;
  QMap<QString, QList<QKeySequence>> symShortcutOverrides;
  QMap<QString, QList<QKeySequence>> componentHotkeys_;

  const QMap<QString, QList<QKeySequence>> &overridesOf(ShortcutSet set) const {
    return (set == ShortcutSet::Symbol) ? symShortcutOverrides
                                        : schShortcutOverrides;
  }

  qreal  pickRadiusPixels_ = kDefaultPickRadiusPixels;
  QColor tetherColor_      = kDefaultTetherColor;

  QColor selHiLiteColor_ = kDefaultSelHiLiteColor;
  QColor partMarkColor_  = kDefaultPartMarkColor;
  QColor selFlashColor_  = kDefaultSelFlashColor;

  qreal minZoomScale_ = kDefaultMinZoomScale;
  qreal maxZoomScale_ = kDefaultMaxZoomScale;

  bool    gridVisible_        = kDefaultGridVisible;
  bool    showResistorOrient_ = kDefaultShowResistorOrient;
  QColor  doNotStuffColor_    = kDefaultDoNotStuffColor;
  double  jumperWidthPx_      = kDefaultJumperWidthPx;
  double  junctionLineWidths_ = kDefaultJunctionLineWidths;
  double  probeTipFontScale_  = kDefaultProbeTipFontScale;
  double  probeTipMaxPoints_  = kDefaultProbeTipMaxPoints;
  double  probeTipMovePixels_ = kDefaultProbeTipMovePixels;
  double  probeTipDelayMs_    = kDefaultProbeTipDelayMs;
  QString probeTipTextColor_  = kProbeTipAutoColor;
  QString probeTipBackColor_  = kProbeTipAutoColor;
  double  newSchViewWidth_    = kDefaultNewSchViewWidth;
  double  edgePanBand_        = kDefaultEdgePanBand;
  double  edgePanSpeed_       = kDefaultEdgePanSpeed;
  int     dropConfirmCount_   = kDefaultDropConfirmCount;
  QColor  anchorMarkLine_     = QColor(Qt::black);
  QColor  anchorMarkFill_     = QColor(Qt::white);
  bool    autoDeleteRawFiles_ = kDefaultAutoDeleteRawFiles;
  bool    convertToPng_       = kDefaultConvertToPng;
  bool    blendWithCanvas_    = kDefaultBlendWithCanvas;
  bool          fastMath_             = kDefaultFastMath;
  QString       screenTheme_          = QStringLiteral("FollowWindows");
  double        newTextSize_          = kDefaultNewTextSize;
  QString       userSymbolDirs_;
  bool    excludeModelComments_ = kDefaultExcludeModelComments;
  bool    reverseMouseWheel_  = kDefaultReverseMouseWheel;
  BandDirection inclusiveBand_        = BandDirection::Down;
  bool          wheelScrolls_         = false;
  bool          shiftWheelPans_       = true;
  double        zoomStepPercent_      = 15.0;
  bool          zoomAtPointer_        = true;
  bool          rightDragPans_        = false;
  int           dragThreshold_        = 0;
  int     maxRecentFiles_     = kDefaultMaxRecentFiles;
  QString startupFolder_        = stockStartupFolder();

  QList<BrowserFolder> browserFolders_ = stockBrowserFolders();
  QString              builtInsPath_   = kDefaultBuiltInsPath;
  QString              qInstallDirKey_ = kDefaultQInstallDirKey;
  QString              userTemplateDir_;
  qreal                gridMinDevicePixels_ = kDefaultGridMinDevicePixels;

  QStringList recentFiles_;
};
