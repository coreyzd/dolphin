/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "windowsaccentscheme.h"

#include <QList>
#include <QtMath>

#ifdef Q_OS_WIN
#include <QSettings>
#endif

namespace
{
/**
 * The lines of a color scheme file, with access to the entries by group
 * and key. Only the lines that are set change; comments, translations
 * and the order of everything else stay as they are.
 */
class SchemeText
{
public:
    explicit SchemeText(const QByteArray &text)
    {
        const QList<QByteArray> lines = text.split('\n');
        for (QByteArray line : lines) {
            if (line.endsWith('\r')) {
                line.chop(1);
            }
            m_lines.append(line);
        }
        // The text ends with a line break: no empty last line
        while (!m_lines.isEmpty() && m_lines.last().isEmpty()) {
            m_lines.removeLast();
        }
    }

    QColor color(const QByteArray &group, const QByteArray &key) const
    {
        const int index = find(group, key);
        if (index < 0) {
            return QColor();
        }

        const QByteArray value = m_lines.at(index).mid(m_lines.at(index).indexOf('=') + 1);
        const QList<QByteArray> parts = value.split(',');
        if (parts.size() < 3) {
            return QColor();
        }

        bool redOk = false;
        bool greenOk = false;
        bool blueOk = false;
        const int red = parts.at(0).trimmed().toInt(&redOk);
        const int green = parts.at(1).trimmed().toInt(&greenOk);
        const int blue = parts.at(2).trimmed().toInt(&blueOk);
        if (!redOk || !greenOk || !blueOk) {
            return QColor();
        }
        return QColor(qBound(0, red, 255), qBound(0, green, 255), qBound(0, blue, 255));
    }

    void setColor(const QByteArray &group, const QByteArray &key, const QColor &color)
    {
        const QByteArray line = key + '=' + QByteArray::number(color.red()) + ',' + QByteArray::number(color.green()) + ',' + QByteArray::number(color.blue());

        const int index = find(group, key);
        if (index >= 0) {
            m_lines[index] = line;
            return;
        }

        const int groupEnd = lastLineOf(group);
        if (groupEnd >= 0) {
            m_lines.insert(groupEnd + 1, line);
            return;
        }

        m_lines.append(QByteArray());
        m_lines.append('[' + group + ']');
        m_lines.append(line);
    }

    bool hasGroup(const QByteArray &group) const
    {
        return lastLineOf(group) >= 0;
    }

    QByteArray text() const
    {
        return m_lines.join('\n') + '\n';
    }

private:
    /** The name of the group that starts at @p line; null if no group starts there. */
    static QByteArray groupAt(const QByteArray &line)
    {
        const QByteArray trimmed = line.trimmed();
        if (trimmed.size() >= 2 && trimmed.startsWith('[') && trimmed.endsWith(']')) {
            // "[Colors:Header][Inactive]" is the group "Colors:Header][Inactive"
            return trimmed.mid(1, trimmed.size() - 2);
        }
        return QByteArray();
    }

    int find(const QByteArray &group, const QByteArray &key) const
    {
        const QByteArray prefix = key + '=';
        bool inGroup = false;
        for (int i = 0; i < m_lines.size(); ++i) {
            const QByteArray name = groupAt(m_lines.at(i));
            if (!name.isNull()) {
                inGroup = (name == group);
            } else if (inGroup && m_lines.at(i).startsWith(prefix)) {
                return i;
            }
        }
        return -1;
    }

    /** The last line with content of @p group (its header if it is empty), -1 if there is no such group. */
    int lastLineOf(const QByteArray &group) const
    {
        int last = -1;
        bool inGroup = false;
        for (int i = 0; i < m_lines.size(); ++i) {
            const QByteArray name = groupAt(m_lines.at(i));
            if (!name.isNull()) {
                if (inGroup) {
                    break;
                }
                inGroup = (name == group);
                if (inGroup) {
                    last = i;
                }
            } else if (inGroup && !m_lines.at(i).trimmed().isEmpty()) {
                last = i;
            }
        }
        return last;
    }

    QList<QByteArray> m_lines;
};

/** Relative luminance of @p color as defined by WCAG, 0 (black) to 1 (white). */
qreal luminance(const QColor &color)
{
    const auto linear = [](qreal channel) {
        return channel <= 0.04045 ? channel / 12.92 : qPow((channel + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

/** Contrast ratio of two colors as defined by WCAG, 1 (none) to 21. */
qreal contrast(const QColor &first, const QColor &second)
{
    const qreal lighter = qMax(luminance(first), luminance(second));
    const qreal darker = qMin(luminance(first), luminance(second));
    return (lighter + 0.05) / (darker + 0.05);
}

QColor mix(const QColor &first, const QColor &second, qreal amountOfSecond)
{
    const qreal a = qBound<qreal>(0.0, amountOfSecond, 1.0);
    return QColor::fromRgbF(first.redF() * (1.0 - a) + second.redF() * a,
                            first.greenF() * (1.0 - a) + second.greenF() * a,
                            first.blueF() * (1.0 - a) + second.blueF() * a);
}

/**
 * @p color, made lighter (on a dark background) or darker (on a light
 * one) until text in it can be read on @p background.
 */
QColor readableOn(const QColor &color, const QColor &background)
{
    // WCAG asks for 4.5 for body text. "Active" text is an accent in an
    // interface, where the colors of Breeze themselves are near 4.
    const qreal wantedContrast = 4.0;

    const bool lighten = luminance(background) < 0.5;
    QColor result = color;
    for (int step = 0; step < 40 && contrast(result, background) < wantedContrast; ++step) {
        float hue;
        float saturation;
        float lightness;
        result.getHslF(&hue, &saturation, &lightness);
        const float changed = qBound(0.0f, lightness + (lighten ? 0.025f : -0.025f), 1.0f);
        if (qFuzzyCompare(changed, lightness)) {
            break;
        }
        result = QColor::fromHslF(hue, saturation, changed);
    }
    return result;
}
}

QColor WindowsAccentScheme::windowsAccentColor()
{
#ifdef Q_OS_WIN
    // The color is stored as 0xAABBGGRR.
    const auto fromAbgr = [](const QVariant &value) {
        bool ok = false;
        const qlonglong number = value.toLongLong(&ok);
        if (!value.isValid() || !ok) {
            return QColor();
        }
        const quint32 abgr = static_cast<quint32>(number & 0xffffffff);
        return QColor(abgr & 0xff, (abgr >> 8) & 0xff, (abgr >> 16) & 0xff);
    };

    const QSettings dwm(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\DWM"), QSettings::NativeFormat);
    QColor color = fromAbgr(dwm.value(QStringLiteral("AccentColor")));
    if (color.isValid()) {
        return color;
    }

    const QSettings explorer(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent"), QSettings::NativeFormat);
    color = fromAbgr(explorer.value(QStringLiteral("AccentColorMenu")));
    if (color.isValid()) {
        return color;
    }
#endif
    return QColor();
}

QByteArray WindowsAccentScheme::tinted(const QByteArray &scheme, const QColor &accent)
{
    if (!accent.isValid()) {
        return scheme;
    }

    SchemeText text(scheme);

    static const QByteArray selection = QByteArrayLiteral("Colors:Selection");
    static const QList<QByteArray> otherSets = {
        QByteArrayLiteral("Colors:View"),
        QByteArrayLiteral("Colors:Window"),
        QByteArrayLiteral("Colors:Button"),
        QByteArrayLiteral("Colors:Tooltip"),
        QByteArrayLiteral("Colors:Complementary"),
        QByteArrayLiteral("Colors:Header"),
        QByteArrayLiteral("Colors:Header][Inactive"),
    };

    // Not a color scheme: leave it alone
    if (!text.hasGroup(selection)) {
        return scheme;
    }

    for (const QByteArray &set : otherSets) {
        if (!text.hasGroup(set)) {
            continue;
        }

        text.setColor(set, "DecorationFocus", accent);
        text.setColor(set, "DecorationHover", accent);

        const QColor background = text.color(set, "BackgroundNormal");
        if (background.isValid()) {
            text.setColor(set, "ForegroundActive", readableOn(accent, background));
        }
    }

    // Text on a selection: whichever of the light and the dark text color
    // of Breeze can be read better on the accent color.
    const QColor lightText(252, 252, 252);
    const QColor darkText(35, 38, 41);
    const QColor selectedText = contrast(lightText, accent) >= contrast(darkText, accent) ? lightText : darkText;

    QColor viewBackground = text.color("Colors:View", "BackgroundNormal");
    if (!viewBackground.isValid()) {
        viewBackground = QColor(Qt::white);
    }

    text.setColor(selection, "BackgroundNormal", accent);
    text.setColor(selection, "BackgroundAlternate", mix(accent, viewBackground, 0.5));
    text.setColor(selection, "DecorationFocus", accent);
    text.setColor(selection, "DecorationHover", accent);
    text.setColor(selection, "ForegroundNormal", selectedText);
    text.setColor(selection, "ForegroundActive", selectedText);
    text.setColor(selection, "ForegroundInactive", mix(selectedText, accent, 0.4));

    return text.text();
}
