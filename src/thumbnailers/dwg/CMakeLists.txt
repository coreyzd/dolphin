# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

add_library(dolphindwgthumbnail MODULE dwgcreator.cpp)

target_link_libraries(dolphindwgthumbnail PRIVATE
    Qt6::Gui
    KF6::CoreAddons
    KF6::KIOGui
)

install(TARGETS dolphindwgthumbnail DESTINATION ${KDE_INSTALL_PLUGINDIR}/kf6/thumbcreator)
