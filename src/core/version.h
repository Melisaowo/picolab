#pragma once

#include <QString>

namespace picolab {

QString versionString();
QString buildDate();
QString gitCommit();

} // namespace picolab

// Include generated version info (macros)
#include "version_gen.h"