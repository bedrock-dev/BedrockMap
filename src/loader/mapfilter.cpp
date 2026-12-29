#include "loader/mapfilter.h"

void MapNameRules::insert(const std::string& name) {
    if (!names_.insert(name)) return;
    cache_.clear();
    if (name.find_first_of("*?[") == std::string::npos) return;

    // Actor keys omit the vanilla namespace. Match globs against full IDs
    // for both kinds of rules, including patterns such as "*:zombie".
    auto glob = QRegularExpression::fromWildcard(QString::fromStdString(MapFilter::blockName(name)), Qt::CaseSensitive,
                                                 QRegularExpression::NonPathWildcardConversion);
    if (glob.isValid()) globs_.append(glob);
}

bool MapNameRules::matchesGlob(const std::string& name) const {
    const auto id = QString::fromStdString(MapFilter::blockName(name));
    return std::any_of(globs_.cbegin(), globs_.cend(), [&](const auto& glob) { return glob.match(id).hasMatch(); });
}
