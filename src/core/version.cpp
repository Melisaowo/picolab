#include "version.h"
#include <QDateTime>

namespace picolab {

QString versionString() {
    return QString("%1.%2.%3")
        .arg(PICOLAB_VERSION_MAJOR)
        .arg(PICOLAB_VERSION_MINOR)
        .arg(PICOLAB_VERSION_PATCH);
}

QString buildDate() {
    return QString(PICOLAB_BUILD_DATE);
}

QString gitCommit() {
    return QString(PICOLAB_GIT_COMMIT);
}

} // namespace picolab