/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef WINDOWSACCENTSCHEME_H
#define WINDOWSACCENTSCHEME_H

#include <QByteArray>
#include <QColor>

/**
 * @brief The parts of the Windows accent color support that only need Qt:
 *        reading the accent color of Windows and putting an accent color
 *        into the text of a KDE color scheme. See WindowsAccentColors.
 */
namespace WindowsAccentScheme
{
/**
 * @return The accent color that is set in the Windows settings
 *         (Personalization > Colors). Invalid if it cannot be found out,
 *         and on other systems.
 */
QColor windowsAccentColor();

/**
 * @return The KDE color scheme @p scheme (the content of a .colors file)
 *         with @p accent as its accent color: the color of selections,
 *         of the focus and hover decoration of all controls and of
 *         "active" text. Everything else is kept as it is.
 *
 * This is what Plasma does to a color scheme when an accent color is
 * chosen in its settings. Text colors are adjusted where the accent
 * color would be hard to read: text on a selection becomes dark or light
 * depending on the accent color, and "active" text is made lighter or
 * darker until it stands out from its background.
 */
QByteArray tinted(const QByteArray &scheme, const QColor &accent);
}

#endif // WINDOWSACCENTSCHEME_H
