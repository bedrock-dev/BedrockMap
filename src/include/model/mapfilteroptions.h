#pragma once

#include <QVariantMap>

#include "loader/mapfilter.h"

namespace filter_options {
    QVariantMap toMap(const MapFilter& filter);
    MapFilter fromMap(const QVariantMap& options);
}  // namespace filter_options
