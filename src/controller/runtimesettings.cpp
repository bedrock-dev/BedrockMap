#include "controller/runtimesettings.h"

#include "base/config.h"

RuntimeSettings::RuntimeSettings(const setting::Settings& values, QObject* parent) : QObject(parent), values_(values) {}
