/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <KIO/ThumbnailCreator>
#include <KPluginFactory>

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QUrl>
#include <QtEndian>

#include <cstring>

namespace
{
// A sanity limit for the size of the stored preview. Previews are small:
// a few kilobytes up to a few hundred for the largest setting.
const qint64 MaxPreviewBytes = 32 * 1024 * 1024;

// The preview section starts with these 16 bytes.
const uchar PreviewSentinel[16] = {0x1F, 0x25, 0x6D, 0x07, 0xD4, 0x36, 0x28, 0x28, 0x9D, 0x57, 0xCA, 0x3F, 0x9D, 0x44, 0x10, 0x2B};

// Kinds of entries in the preview section
const int EntryBmp = 2;
const int EntryPng = 6;

quint32 readUInt32(const QByteArray &data, qsizetype pos)
{
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(data.constData() + pos));
}

quint16 readUInt16(const QByteArray &data, qsizetype pos)
{
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(data.constData() + pos));
}

/** \a size bytes of \a file at \a offset. Empty if they cannot be read. */
QByteArray readAt(QFile &file, qint64 offset, qint64 size)
{
    if (offset < 0 || size <= 0 || size > MaxPreviewBytes || offset > file.size() || size > file.size() - offset) {
        return QByteArray();
    }
    if (!file.seek(offset)) {
        return QByteArray();
    }
    const QByteArray data = file.read(size);
    return data.size() == size ? data : QByteArray();
}

/**
 * The image of a preview that is stored as a bitmap. The drawing has the
 * bitmap without the 14 bytes that start a .bmp file; they are put in
 * front so that the image can be loaded as one.
 */
QImage imageFromDib(const QByteArray &dib)
{
    // BITMAPINFOHEADER, the common form, has 40 bytes
    if (dib.size() < 40) {
        return QImage();
    }

    const quint32 headerSize = readUInt32(dib, 0);
    if (headerSize < 40 || headerSize > quint32(dib.size())) {
        return QImage();
    }

    const quint16 bitCount = readUInt16(dib, 14);
    const quint32 compression = readUInt32(dib, 16);
    quint32 colorCount = readUInt32(dib, 32);
    if (bitCount <= 8) {
        if (colorCount == 0 || colorCount > (1u << bitCount)) {
            colorCount = 1u << bitCount;
        }
    } else {
        colorCount = 0;
    }

    // The pixels follow the header, the color table and, for the
    // "bitfields" form with a 40 byte header, three color masks.
    quint32 pixelOffset = 14 + headerSize + colorCount * 4;
    if (compression == 3 && headerSize == 40) {
        pixelOffset += 12;
    }

    QByteArray bmp(14, '\0');
    bmp[0] = 'B';
    bmp[1] = 'M';
    qToLittleEndian<quint32>(quint32(14 + dib.size()), reinterpret_cast<uchar *>(bmp.data() + 2));
    qToLittleEndian<quint32>(pixelOffset, reinterpret_cast<uchar *>(bmp.data() + 10));
    bmp += dib;

    QImage image;
    image.loadFromData(bmp, "BMP");
    return image;
}

/**
 * The preview image that is stored in the drawing \a path. Null if the
 * file has none or is not a drawing in a known form.
 *
 * Drawings of AutoCAD R13 and later ("AC1012" and up) have, at byte 13 of
 * the file, the position of a preview section. The section lists its
 * entries with their kind, position and size. The preview is a bitmap
 * and, since AutoCAD 2013, usually also a PNG image.
 */
QImage dwgPreview(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QImage();
    }

    const QByteArray header = file.read(17);
    if (header.size() < 17 || !header.startsWith("AC10")) {
        return QImage();
    }

    bool isNumber = false;
    const int version = QByteArray(header.constData() + 2, 4).toInt(&isNumber);
    if (!isNumber || version < 1012) {
        // Older than R13: no preview section
        return QImage();
    }

    const qint64 sectionOffset = readUInt32(header, 13);
    if (sectionOffset == 0) {
        return QImage();
    }

    // Sentinel (16), size of the section (4), number of entries (1)
    const QByteArray sectionStart = readAt(file, sectionOffset, 21);
    if (sectionStart.isEmpty() || std::memcmp(sectionStart.constData(), PreviewSentinel, sizeof(PreviewSentinel)) != 0) {
        return QImage();
    }

    const int entryCount = static_cast<uchar>(sectionStart.at(20));
    if (entryCount == 0) {
        return QImage();
    }

    // Each entry: kind (1), position in the file (4), size (4)
    const QByteArray entries = readAt(file, sectionOffset + 21, qint64(entryCount) * 9);
    if (entries.isEmpty()) {
        return QImage();
    }

    qint64 bmpOffset = 0;
    qint64 bmpSize = 0;
    qint64 pngOffset = 0;
    qint64 pngSize = 0;

    for (int i = 0; i < entryCount; ++i) {
        const qsizetype pos = qsizetype(i) * 9;
        const int kind = static_cast<uchar>(entries.at(pos));
        const qint64 offset = readUInt32(entries, pos + 1);
        const qint64 size = readUInt32(entries, pos + 5);

        if (kind == EntryPng && size > 0) {
            pngOffset = offset;
            pngSize = size;
        } else if (kind == EntryBmp && size > 0) {
            bmpOffset = offset;
            bmpSize = size;
        }
    }

    // The PNG image has more colors than the bitmap usually has
    if (pngSize > 0) {
        QImage image;
        if (image.loadFromData(readAt(file, pngOffset, pngSize), "PNG") && !image.isNull()) {
            return image;
        }
    }

    if (bmpSize > 0) {
        return imageFromDib(readAt(file, bmpOffset, bmpSize));
    }

    return QImage();
}
}

/**
 * @brief Creates the preview of an AutoCAD drawing (DWG) from the preview
 *        image that is stored in the drawing when it is saved.
 *
 * Drawings that were saved without a preview keep their icon.
 */
class DwgCreator : public KIO::ThumbnailCreator
{
    Q_OBJECT

public:
    DwgCreator(QObject *parent, const QVariantList &args)
        : KIO::ThumbnailCreator(parent, args)
    {
    }

    KIO::ThumbnailResult create(const KIO::ThumbnailRequest &request) override;
};

KIO::ThumbnailResult DwgCreator::create(const KIO::ThumbnailRequest &request)
{
    const QString path = request.url().toLocalFile();
    if (path.isEmpty()) {
        return KIO::ThumbnailResult::fail();
    }

    const QImage image = dwgPreview(path);
    if (image.isNull()) {
        return KIO::ThumbnailResult::fail();
    }

    return KIO::ThumbnailResult::pass(image);
}

K_PLUGIN_CLASS_WITH_JSON(DwgCreator, "dwgthumbnail.json")

#include "dwgcreator.moc"
