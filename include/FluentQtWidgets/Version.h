#pragma once

#include <QtCore/QString>

namespace FluentQt {

#ifndef FQW_VERSION
#define FQW_VERSION "0.3.3"
#endif

inline QString libraryVersion()
{
    return QStringLiteral(FQW_VERSION);
}

} // namespace FluentQt
