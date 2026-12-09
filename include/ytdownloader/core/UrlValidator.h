#pragma once

#include <QString>

namespace ytd::UrlValidator {

/// Adds a scheme when the user omitted it and trims surrounding spaces.
QString normalized(const QString& input);

/// True only for absolute HTTP(S) URLs with a host.
bool isValidHttpUrl(const QString& input);

/// True when the URL path ends with a common media file extension.
bool looksLikeDirectMedia(const QString& url);

/// Last path component, decoded and made safe for Windows.
QString fileNameFromUrl(const QString& url);

/// Removes characters that are illegal in a Windows file name.
QString sanitizeFileName(const QString& name);

/// Returns a path that does not collide with an existing file.
QString uniqueFilePath(const QString& directory, const QString& fileName);

/// True when directory exists (or can be created) and accepts a test file.
bool isWritableDirectory(const QString& directory);

/// Creates the directory if needed; returns false when it is not writable.
bool ensureWritableDirectory(const QString& directory);

} // namespace ytd::UrlValidator
