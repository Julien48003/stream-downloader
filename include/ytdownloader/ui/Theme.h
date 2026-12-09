#pragma once

#include <QString>

namespace ytd::Theme {

/// Application-wide style sheet. Kept intentionally small: Qt's native
/// Windows style draws buttons, inputs and group boxes; only the surfaces that
/// need a consistent, quiet look are adjusted.
QString applicationStyleSheet();

} // namespace ytd::Theme
