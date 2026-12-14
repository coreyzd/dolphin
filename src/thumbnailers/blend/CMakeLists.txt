# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

add_library(dolphinblendthumbnail MODULE blendcreator.cpp)

target_link_libraries(dolphinblendthumbnail PRIVATE
    Qt6::Gui
    KF6::CoreAddons
    KF6::KIOGui
)

# Blender can save its files compressed: with gzip before Blender 3.0,
# with Zstandard since. Each is supported when its library is available.
if(ZLIB_FOUND)
    target_compile_definitions(dolphinblendthumbnail PRIVATE HAVE_BLEND_ZLIB=1)
    target_link_libraries(dolphinblendthumbnail PRIVATE ZLIB::ZLIB)
endif()

if(BlendThumbnail_ZSTD_TARGET)
    target_compile_definitions(dolphinblendthumbnail PRIVATE HAVE_BLEND_ZSTD=1)
    target_link_libraries(dolphinblendthumbnail PRIVATE ${BlendThumbnail_ZSTD_TARGET})
endif()

install(TARGETS dolphinblendthumbnail DESTINATION ${KDE_INSTALL_PLUGINDIR}/kf6/thumbcreator)
