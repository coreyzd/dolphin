# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

# The "filenamesearch:" KIO worker, which Dolphin's search uses when Baloo
# is not available. It belongs to kio-extras, but kio-extras does not build
# it on Windows, so Dolphin's search fails there with
# "Invalid protocol 'filenamesearch'". This is a copy of the worker from
# kio-extras 26.08.3 with small changes for Windows (see README.md).

kcoreaddons_add_plugin(kio_filenamesearch INSTALL_NAMESPACE "kf6/kio")

target_sources(kio_filenamesearch PRIVATE
    kio_filenamesearch.cpp
    kio_filenamesearch.h
    kio_filenamesearch_p.h
    udsentry_compat.h
)

target_link_libraries(kio_filenamesearch
    Qt6::Core
    KF6::KIOCore
    KF6::I18n
)

ecm_qt_declare_logging_category(kio_filenamesearch
    HEADER kio_filenamesearch_debug.h
    IDENTIFIER KIO_FILENAMESEARCH
    CATEGORY_NAME kf.kio.workers.filenamesearch
)
