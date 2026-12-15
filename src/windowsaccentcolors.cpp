/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "windowsaccentcolors.h"

#include "windowsaccentscheme.h"

#include <KColorScheme>
#include <KConfigGroup>
#include <KSharedConfig>

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QPalette>
#include <QStandardPaths>
#include <QStyleHints>

namespace
{
// KColorSchemeManager stores the path of the active scheme in this
// property of the application; Breeze and KColorScheme read it from there.
const char SchemePathProperty[] = "KDE_COLOR_SCHEME_PATH";
}

WindowsAccentColors::WindowsAccentColors(QObject *parent)
    : QObject(parent)
{
    m_updateTimer.setSingleShot(true);
    connect(&m_updateTimer, &QTimer::timeout, this, &WindowsAccentColors::update);

    qApp->installEventFilter(this);
    update();
}

bool WindowsAccentColors::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange && watched == qApp) {
        // KDE may have activated a color scheme. Not now: the change of
        // the palette is still being delivered.
        if (!m_updateTimer.isActive()) {
            m_updateTimer.start(0);
        }
    } else if (event->type() == QEvent::ThemeChange) {
        // Windows may have a new accent color. Give Windows a moment to
        // store it. Every window gets this event: one update for all.
        m_updateTimer.start(250);
    }

    return QObject::eventFilter(watched, event);
}

void WindowsAccentColors::update()
{
    m_updateTimer.stop();

    const KConfigGroup settings(KSharedConfig::openConfig(), QStringLiteral("WindowsAppearance"));
    const bool useAccentColor = settings.readEntry("UseAccentColor", true);
    const QString folderColorName = settings.readEntry("FolderColor", QString()).trimmed();

    const QColor accent = useAccentColor ? WindowsAccentScheme::windowsAccentColor() : QColor();
    const QColor folderColor = folderColorName.isEmpty() ? QColor() : QColor(folderColorName);

    const bool haveApplied = !m_appliedPath.isEmpty();
    if (!accent.isValid() && !folderColor.isValid() && !haveApplied) {
        // Nothing to do, and nothing was done before
        return;
    }

    // Which color scheme is to be shown?
    const QString currentPath = qApp->property(SchemePathProperty).toString();
    QString basePath;
    if (haveApplied && currentPath == m_appliedPath) {
        // Still the one from here
        basePath = m_basePath;
    } else if (!currentPath.isEmpty()) {
        // KDE has activated a color scheme
        basePath = currentPath;
    } else if (haveApplied) {
        // KDE went back to "no scheme chosen". On Windows that is Breeze
        // Light or Dark, but KDE could not tell while the scheme from here
        // was set, and has set no scheme at all.
        basePath = automaticSchemePath();
    } else {
        // KDE has not set a color scheme (yet)
        return;
    }

    if (basePath.isEmpty()) {
        return;
    }

    if (haveApplied && currentPath == m_appliedPath && basePath == m_basePath && accent == m_accent && folderColor == m_folderColor) {
        // Nothing has changed
        return;
    }

    QString path = basePath;
    if (accent.isValid()) {
        path = tintedSchemePath(basePath, accent);
        if (path.isEmpty()) {
            path = basePath;
        }
    }

    m_basePath = basePath;
    m_appliedPath = path;
    m_accent = accent;
    m_folderColor = folderColor;

    // As KColorSchemeManager does it: first the property, then the palette
    qApp->setProperty(SchemePathProperty, path);

    QPalette palette = KColorScheme::createApplicationPalette(KSharedConfig::openConfig(path));
    if (folderColor.isValid()) {
        // The icons of Breeze take their accent color (the folders) from
        // this role of the palette; selections use QPalette::Highlight.
        for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            palette.setColor(group, QPalette::Accent, folderColor);
        }
    }
    qApp->setPalette(palette);
}

QString WindowsAccentColors::automaticSchemePath()
{
    const bool dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    const QString file = dark ? QStringLiteral("color-schemes/BreezeDark.colors") : QStringLiteral("color-schemes/BreezeLight.colors");
    return QStandardPaths::locate(QStandardPaths::GenericDataLocation, file);
}

QString WindowsAccentColors::tintedSchemePath(const QString &basePath, const QColor &accent)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/dolphin/accent-color-schemes");

    // A file name per scheme and color: KSharedConfig keeps the content of
    // a file that it has read, so a changed scheme needs a new name.
    const QString path = folder + QLatin1Char('/') + QFileInfo(basePath).completeBaseName() + QLatin1Char('-') + accent.name().mid(1) + QStringLiteral(".colors");

    if (m_writtenPaths.contains(path)) {
        return path;
    }

    QFile baseFile(basePath);
    if (!baseFile.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const QByteArray tinted = WindowsAccentScheme::tinted(baseFile.readAll(), accent);

    if (!QDir().mkpath(folder)) {
        return QString();
    }

    // Written once per start, also if the file exists: the scheme it was
    // made from may have changed since.
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(tinted) != tinted.size()) {
        return QString();
    }
    file.close();

    m_writtenPaths.insert(path);
    return path;
}
