/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "windowsrecyclebin.h"

#ifdef Q_OS_WIN
#include <QDir>

#include <qt_windows.h>
#endif

bool WindowsRecycleBin::deletesPermanently(const QUrl &url)
{
#ifdef Q_OS_WIN
    if (!url.isLocalFile()) {
        return false;
    }

    const QString path = QDir::toNativeSeparators(url.toLocalFile());

    // A share that is opened by its network path (\\server\share\...)
    if (path.startsWith(QLatin1String("\\\\"))) {
        return true;
    }

    // A drive letter: network drives and removable media have no Recycle Bin
    if (path.length() < 2 || path.at(1) != QLatin1Char(':')) {
        return false;
    }

    const QString root = path.left(2) + QLatin1Char('\\');
    const UINT driveType = GetDriveTypeW(reinterpret_cast<LPCWSTR>(root.utf16()));
    return driveType == DRIVE_REMOTE || driveType == DRIVE_REMOVABLE;
#else
    Q_UNUSED(url)
    return false;
#endif
}

WindowsRecycleBin::SplitUrls WindowsRecycleBin::split(const QList<QUrl> &urls)
{
    SplitUrls result;
    for (const QUrl &url : urls) {
        if (deletesPermanently(url)) {
            result.permanent.append(url);
        } else {
            result.recyclable.append(url);
        }
    }
    return result;
}
