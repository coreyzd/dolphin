# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

# Thumbnail plugins for file types that have no thumbnailer on Windows.
# They are found by KIO in <plugins>/kf6/thumbcreator like all the others.

# PDF: on Linux the PDF previews come from kdegraphics-thumbnailers, which
# needs Ghostscript. Here Poppler is used instead.
find_path(PopplerQt6_INCLUDE_DIR NAMES poppler-qt6.h PATH_SUFFIXES poppler/qt6)
find_library(PopplerQt6_LIBRARY NAMES poppler-qt6)

if(PopplerQt6_INCLUDE_DIR AND PopplerQt6_LIBRARY)
    message(STATUS "Poppler Qt6 found: building the PDF thumbnailer")
    add_subdirectory(pdf)
else()
    message(WARNING "Poppler Qt6 not found. The PDF thumbnailer will not be built.")
endif()

# Blender: the preview image that Blender stores in its files. Compressed
# files need zlib (before Blender 3.0) or Zstandard (Blender 3.0 and later).
find_package(ZLIB)
find_package(zstd CONFIG)

set(BlendThumbnail_ZSTD_TARGET "")
if(TARGET zstd::libzstd)
    set(BlendThumbnail_ZSTD_TARGET zstd::libzstd)
elseif(TARGET zstd::libzstd_shared)
    set(BlendThumbnail_ZSTD_TARGET zstd::libzstd_shared)
elseif(TARGET zstd::libzstd_static)
    set(BlendThumbnail_ZSTD_TARGET zstd::libzstd_static)
endif()

if(NOT ZLIB_FOUND)
    message(WARNING "zlib not found. Blender files compressed by Blender 2.x will have no preview.")
endif()
if(NOT BlendThumbnail_ZSTD_TARGET)
    message(WARNING "Zstandard not found. Blender files compressed by Blender 3.0 and later will have no preview.")
endif()

message(STATUS "Building the Blender thumbnailer")
add_subdirectory(blend)

# AutoCAD drawings (DWG): the preview image that is stored in the drawing.
message(STATUS "Building the DWG thumbnailer")
add_subdirectory(dwg)

# Fonts that the thumbnail worker needs to draw the previews of text files.
add_subdirectory(fonts)
