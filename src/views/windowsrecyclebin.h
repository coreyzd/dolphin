/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef WINDOWSRECYCLEBIN_H
#define WINDOWSRECYCLEBIN_H

#include "dolphin_export.h"

#include <QList>
#include <QUrl>

/**
 * @brief Tells which files Windows cannot move to the Recycle Bin.
 *
 * Drives without a Recycle Bin (network drives and shares, removable
 * media such as USB sticks) cannot hold deleted files. "Move to Trash"
 * on such a file deletes it for good, and KIO's trash worker does that
 * without asking. Windows Explorer asks whether the file should be
 * deleted permanently; with the functions here Dolphin does the same.
 *
 * On the other systems no file is treated this way.
 */
namespace WindowsRecycleBin
{
/**
 * @return True if moving @p url to the trash would delete it permanently:
 *         a local file on a drive without a Recycle Bin, on Windows.
 */
DOLPHIN_EXPORT bool deletesPermanently(const QUrl &url);

struct SplitUrls {
    /** Can be moved to the Recycle Bin */
    QList<QUrl> recyclable;
    /** Would be deleted permanently */
    QList<QUrl> permanent;
};

/**
 * Sorts @p urls into those that can be moved to the Recycle Bin and those
 * that would be deleted permanently. The order within each is kept.
 */
DOLPHIN_EXPORT SplitUrls split(const QList<QUrl> &urls);
}

#endif // WINDOWSRECYCLEBIN_H
