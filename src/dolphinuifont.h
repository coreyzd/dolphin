/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef DOLPHINUIFONT_H
#define DOLPHINUIFONT_H

#include <QApplication>
#include <QFont>
#include <QFontDatabase>

namespace DolphinUiFont
{
/**
 * Use this instead of QFontDatabase::systemFont() for the fonts of the
 * user interface (not for the fixed font).
 *
 * On Windows the "fonts of the system" are always those of Windows
 * (Segoe UI, 9 pt), while Dolphin sets its own application font there
 * (see setWindowsApplicationFont() in main.cpp). So on Windows the fonts
 * are derived from the application font instead:
 *  - the smallest readable font is the application font, two points
 *    smaller (the difference between KDE's general and small font)
 *  - every other font is the application font
 *
 * On the other systems this is QFontDatabase::systemFont().
 */
inline QFont systemFont(QFontDatabase::SystemFont type)
{
#ifdef Q_OS_WIN
    QFont font = QApplication::font();
    if (type == QFontDatabase::SmallestReadableFont && font.pointSizeF() > 0) {
        font.setPointSizeF(qMax(7.0, font.pointSizeF() - 2.0));
    }
    return font;
#else
    return QFontDatabase::systemFont(type);
#endif
}
}

#endif // DOLPHINUIFONT_H
