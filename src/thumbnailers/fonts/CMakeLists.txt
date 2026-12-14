# SPDX-FileCopyrightText: 2026 Corey Holt
#
# SPDX-License-Identifier: BSD-2-Clause

# Fonts for the previews of text files.
#
# KDE's thumbnail worker runs Qt with the "offscreen" platform. On Windows
# that platform does not use the fonts of the system: it only loads the
# font files in <Qt libraries>/fonts (or QT_QPA_FONTDIR). Without any,
# every character of a text preview is drawn as an empty box.
#
# The worker asks for a font family that does not exist on Windows, so Qt
# uses the family that comes first by name among the fonts in that folder.
# Keep that in mind before adding a font here: a family that sorts before
# "Roboto Mono" would become the font of all text previews.
#
# Roboto Mono 3.001 from https://github.com/googlefonts/RobotoMono (OFL-1.1)
install(FILES
    RobotoMono-Regular.ttf
    RobotoMono-Bold.ttf
    RobotoMono-Italic.ttf
    RobotoMono-BoldItalic.ttf
    DESTINATION ${KDE_INSTALL_LIBDIR}/fonts
)
