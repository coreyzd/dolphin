/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef WINDOWSACCENTCOLORS_H
#define WINDOWSACCENTCOLORS_H

#include <QColor>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

/**
 * @brief Makes Dolphin use the accent color of Windows, and optionally a
 *        color of its own for the folder icons.
 *
 * On Windows the colors of a KDE application come from a KDE color scheme
 * (Breeze Light or Breeze Dark, or the one chosen in the menu "Window
 * Color Scheme") and not from Windows, so selections and highlights are
 * the blue of Breeze. Other Qt applications use the accent color that is
 * set in the Windows settings.
 *
 * This class keeps a copy of the active color scheme in which the accent
 * color of Windows is the accent color, and makes it the color scheme of
 * the application. It does so again whenever KDE activates a color scheme
 * (at startup, from the menu, when Windows changes between light and
 * dark) and when the accent color of Windows changes.
 *
 * The folder icons of Breeze have the accent color of the palette, so
 * they follow as well. A different color for them can be set.
 *
 * Settings, in the group [WindowsAppearance] of dolphinrc:
 *  - UseAccentColor (true): whether the accent color of Windows is used
 *  - FolderColor (empty): a color for the folder icons, e.g. #f5c211.
 *    Empty: the accent color.
 */
class WindowsAccentColors : public QObject
{
public:
    explicit WindowsAccentColors(QObject *parent = nullptr);

    /**
     * Applies the colors now if that is needed. This happens by itself
     * after changes; call it to not wait for the event loop.
     */
    void update();

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /** The color scheme that KDE uses on Windows when none was chosen. */
    static QString automaticSchemePath();

    /**
     * Writes the scheme @p basePath with @p accent as accent color to a
     * file of its own.
     * @return The path of that file, empty if it could not be written.
     */
    QString tintedSchemePath(const QString &basePath, const QColor &accent);

private:
    // What is applied at the moment
    QString m_basePath;
    QString m_appliedPath;
    QColor m_accent;
    QColor m_folderColor;

    QSet<QString> m_writtenPaths;
    QTimer m_updateTimer;
};

#endif // WINDOWSACCENTCOLORS_H
