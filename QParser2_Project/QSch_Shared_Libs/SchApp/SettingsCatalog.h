#pragma once

#include <QVariant>

#include <limits>

class QSettings;

// One setting's definition, for a program's settings catalog (design
// notes section 2; Robert, 2026-12-21).
//
// A program lists its single-value settings in one table of these --
// where each is kept, its kind, its default, and the range it must be
// in -- and loads, saves, and resets them all through read() and
// write().  Lists and sets of values (recent files, shortcuts) are not
// single values and keep their own code.
//
// Every value is written self-documenting, through IniValues.h:
//
//     Spacing=[] // default: 10
//     PickRadiusPixels=9 // default: 7
namespace sch::app::settings {

// How the text in the file is read.
enum class Kind {
  Bool,   // "true" or "false"
  Int,    // a whole number
  Number, // a decimal number
  Text    // as written: Colors, paths, modifier keys, and the like are
          // converted by the program
};

// What happens to an Int or Number outside its range.
enum class OutOfRange {
  None,       // There is no range
  UseDefault, // The default is used
  UseLimit    // The nearest limit is used (closed limits only)
};

struct Def {
  const char *section = "";
  const char *key     = "";
  Kind        kind    = Kind::Text;

  // A bool, int, double, or QString, matching `kind`.
  QVariant defaultValue;

  // The range, for Int and Number.  An open limit excludes the value
  // itself: min 0 open is "more than 0".  A value that isn't a number
  // at all counts as out of range.
  double     min        = -std::numeric_limits<double>::infinity();
  bool       minOpen    = false;
  double     max        = std::numeric_limits<double>::infinity();
  bool       maxOpen    = false;
  OutOfRange outOfRange = OutOfRange::None;

  // The Preferences page it is meant for -- provisional until the
  // dialog exists (step 2).
  const char *page = "";

  // A QSpice setting whose value becomes this one's the first time,
  // when the file doesn't have it yet ("Seed" in the design notes), or
  // null.  Ours from then on.
  const char *qspiceSeed = nullptr;
};

// The value in `settings` -- the default when the file doesn't have it,
// it is empty or "[]", or it is out of range.  `settings` is at the top
// level; the section is entered here.
QVariant read(QSettings &settings, const Def &def);

// Writes `value` with its default as a comment ("[]" when it IS the
// default).  Leaves a key already in the file alone while an
// ini::OnlyMissing exists.
void write(QSettings &settings, const Def &def, const QVariant &value);

// Whether the file has the key at all.
bool contains(QSettings &settings, const Def &def);

} // namespace sch::app::settings
