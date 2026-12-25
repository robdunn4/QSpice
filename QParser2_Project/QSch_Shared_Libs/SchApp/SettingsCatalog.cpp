#include "SettingsCatalog.h"

#include "IniValues.h"

#include <QSettings>

namespace sch::app::settings {

namespace {

// Whether `value` is within the range.  False for NaN: Every comparison
// with it fails.
bool inRange(const Def &def, double value) {
  const bool aboveMin = def.minOpen ? value > def.min : value >= def.min;
  const bool belowMax = def.maxOpen ? value < def.max : value <= def.max;
  return aboveMin && belowMax;
}

// `value` checked against the range: The default or the nearest limit
// when it is outside.
double ranged(const Def &def, double value, double defValue) {
  if (def.outOfRange == OutOfRange::None || inRange(def, value)) return value;
  if (def.outOfRange == OutOfRange::UseDefault) return defValue;
  return value < def.min ? def.min : def.max;
}

// Enters the section for as long as it exists.
class InSection {
public:
  InSection(QSettings &settings, const char *section) : file(settings) {
    file.beginGroup(QLatin1String(section));
  }
  ~InSection() { file.endGroup(); }

  InSection(const InSection &)            = delete;
  InSection &operator=(const InSection &) = delete;

protected:
  QSettings &file;
};

} // namespace

QVariant read(QSettings &settings, const Def &def) {
  const InSection section(settings, def.section);

  switch (def.kind) {
  case Kind::Bool:
    return ini::prefBool(settings, def.key, def.defaultValue.toBool());

  case Kind::Number: {
    const double defValue = def.defaultValue.toDouble();
    return ranged(def, ini::prefDouble(settings, def.key, defValue), defValue);
  }

  case Kind::Int: {
    const int defValue = def.defaultValue.toInt();
    bool      ok       = false;
    const int value =
        ini::prefValue(settings, def.key, QString::number(defValue)).toInt(&ok);
    if (!ok) return defValue;
    return static_cast<int>(ranged(def, value, defValue));
  }

  case Kind::Text:
    break;
  }
  return ini::prefValue(settings, def.key, def.defaultValue.toString());
}

void write(QSettings &settings, const Def &def, const QVariant &value) {
  const InSection section(settings, def.section);

  switch (def.kind) {
  case Kind::Bool:
    ini::setPrefBool(settings, def.key, value.toBool(),
                     def.defaultValue.toBool());
    return;

  case Kind::Number:
    ini::setPrefDouble(settings, def.key, value.toDouble(),
                       def.defaultValue.toDouble());
    return;

  case Kind::Int:
    ini::setPrefValue(settings, def.key, QString::number(value.toInt()),
                      QString::number(def.defaultValue.toInt()));
    return;

  case Kind::Text:
    break;
  }
  ini::setPrefValue(settings, def.key, value.toString(),
                    def.defaultValue.toString());
}

bool contains(QSettings &settings, const Def &def) {
  const InSection section(settings, def.section);
  return settings.contains(QLatin1String(def.key));
}

} // namespace sch::app::settings
