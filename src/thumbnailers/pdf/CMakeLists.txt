# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

add_library(dolphinpdfthumbnail MODULE pdfcreator.cpp)

target_include_directories(dolphinpdfthumbnail PRIVATE ${PopplerQt6_INCLUDE_DIR})

target_link_libraries(dolphinpdfthumbnail PRIVATE
    ${PopplerQt6_LIBRARY}
    Qt6::Gui
    KF6::CoreAddons
    KF6::KIOGui
)

install(TARGETS dolphinpdfthumbnail DESTINATION ${KDE_INSTALL_PLUGINDIR}/kf6/thumbcreator)
