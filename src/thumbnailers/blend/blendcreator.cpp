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

#if HAVE_BLEND_ZLIB
#include <zlib.h>
#endif

#if HAVE_BLEND_ZSTD
#include <zstd.h>
#endif

namespace
{
// The preview is one of the first blocks of a .blend file, so only the
// start of the file is needed. This is far more than a preview takes.
const qsizetype MaxHeadSize = 8 * 1024 * 1024;

// A sanity limit: Blender writes previews of 128 or 256 pixels.
const int MaxPreviewSize = 2048;

#if HAVE_BLEND_ZLIB
/** The first \a maxSize bytes of the content of a gzip compressed file (Blender before 3.0). */
QByteArray inflateHead(const QByteArray &compressed, qsizetype maxSize)
{
    QByteArray out(maxSize, Qt::Uninitialized);

    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    // 16: the data has a gzip header
    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
        return QByteArray();
    }

    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(compressed.constData()));
    stream.avail_in = static_cast<uInt>(compressed.size());
    stream.next_out = reinterpret_cast<Bytef *>(out.data());
    stream.avail_out = static_cast<uInt>(out.size());

    // Stops at the end of the data, when the output is full or when the
    // (partial) input is used up. Each is fine: what was decoded is kept.
    const int result = inflate(&stream, Z_SYNC_FLUSH);
    const qsizetype size = out.size() - static_cast<qsizetype>(stream.avail_out);
    inflateEnd(&stream);

    if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR) {
        return QByteArray();
    }

    out.truncate(size);
    return out;
}
#endif

#if HAVE_BLEND_ZSTD
/** The first \a maxSize bytes of the content of a Zstandard compressed file (Blender 3.0 and later). */
QByteArray zstdHead(const QByteArray &compressed, qsizetype maxSize)
{
    QByteArray out(maxSize, Qt::Uninitialized);

    ZSTD_DStream *stream = ZSTD_createDStream();
    if (!stream) {
        return QByteArray();
    }

    ZSTD_inBuffer input = {compressed.constData(), static_cast<size_t>(compressed.size()), 0};
    ZSTD_outBuffer output = {out.data(), static_cast<size_t>(out.size()), 0};

    // Blender writes the file as several frames: continue with the next
    // frame until the output is full or the input is used up.
    while (input.pos < input.size && output.pos < output.size) {
        const size_t result = ZSTD_decompressStream(stream, &output, &input);
        if (ZSTD_isError(result)) {
            break;
        }
    }

    ZSTD_freeDStream(stream);

    out.truncate(static_cast<qsizetype>(output.pos));
    return out;
}
#endif

/**
 * The start of the content of the .blend file \a path, uncompressed.
 * Empty if the file cannot be read.
 */
QByteArray readBlendHead(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }

    // Compressed data is at most as large as its content.
    const QByteArray raw = file.read(MaxHeadSize);
    if (raw.size() < 4) {
        return QByteArray();
    }

    const auto *magic = reinterpret_cast<const uchar *>(raw.constData());

    if (magic[0] == 0x1f && magic[1] == 0x8b) {
#if HAVE_BLEND_ZLIB
        return inflateHead(raw, MaxHeadSize);
#else
        return QByteArray();
#endif
    }

    if (magic[0] == 0x28 && magic[1] == 0xb5 && magic[2] == 0x2f && magic[3] == 0xfd) {
#if HAVE_BLEND_ZSTD
        return zstdHead(raw, MaxHeadSize);
#else
        return QByteArray();
#endif
    }

    return raw;
}

/** Reads numbers of the byte order of the file from its data. */
class BlendReader
{
public:
    BlendReader(const QByteArray &data, bool bigEndian)
        : m_data(data)
        , m_bigEndian(bigEndian)
    {
    }

    bool has(qint64 pos, qint64 size) const
    {
        return pos >= 0 && size >= 0 && pos <= m_data.size() && size <= m_data.size() - pos;
    }

    qint32 int32(qint64 pos) const
    {
        const auto *p = reinterpret_cast<const uchar *>(m_data.constData() + pos);
        return m_bigEndian ? qFromBigEndian<qint32>(p) : qFromLittleEndian<qint32>(p);
    }

    qint64 int64(qint64 pos) const
    {
        const auto *p = reinterpret_cast<const uchar *>(m_data.constData() + pos);
        return m_bigEndian ? qFromBigEndian<qint64>(p) : qFromLittleEndian<qint64>(p);
    }

private:
    const QByteArray &m_data;
    const bool m_bigEndian;
};

/**
 * The preview image that Blender stores in a .blend file, from the
 * (uncompressed) start \a data of the file. Null if there is none.
 *
 * A .blend file is a header followed by blocks. Each block has a block
 * header with a four letter code and the size of the data that follows.
 * The preview is the block with the code "TEST": width, height and then
 * the pixels as RGBA bytes, bottom row first.
 */
QImage blendPreview(const QByteArray &data)
{
    if (data.size() < 12 || !data.startsWith("BLENDER")) {
        return QImage();
    }

    qint64 headerSize;
    int pointerSize;
    bool bigEndian;
    bool largeBlockHeaders;

    const char kind = data.at(7);
    if (kind == '_' || kind == '-') {
        // Up to Blender 4.x: "BLENDER", pointer size, byte order, version ("BLENDER-v405")
        headerSize = 12;
        pointerSize = (kind == '-') ? 8 : 4;
        bigEndian = (data.at(8) == 'V');
        largeBlockHeaders = false;
    } else if (data.size() >= 17 && data.at(7) == '1' && data.at(8) == '7' && data.at(9) == '-') {
        // Blender 5.0 and later: "BLENDER", header size, pointer size,
        // file format version, byte order, version ("BLENDER17-01v0500")
        headerSize = 17;
        pointerSize = 8;
        bigEndian = (data.at(12) == 'V');
        largeBlockHeaders = !(data.at(10) == '0' && data.at(11) == '0');
    } else {
        return QImage();
    }

    const BlendReader reader(data, bigEndian);

    // Block header:
    //   old:   code[4], int32 size, pointer, int32 struct index, int32 count
    //   large: code[4], int32 struct index, pointer, int64 size, int64 count
    const qint64 blockHeaderSize = largeBlockHeaders ? 32 : (16 + pointerSize);

    qint64 pos = headerSize;

    // The preview follows the header, at most after a few small blocks.
    for (int block = 0; block < 32; ++block) {
        if (!reader.has(pos, blockHeaderSize)) {
            return QImage();
        }

        const QByteArray code = data.mid(pos, 4);
        const qint64 size = largeBlockHeaders ? reader.int64(pos + 16) : reader.int32(pos + 4);
        if (size < 0) {
            return QImage();
        }

        const qint64 blockData = pos + blockHeaderSize;

        if (code == "TEST") {
            if (size < 8 || !reader.has(blockData, 8)) {
                return QImage();
            }

            const qint32 width = reader.int32(blockData);
            const qint32 height = reader.int32(blockData + 4);
            if (width <= 0 || height <= 0 || width > MaxPreviewSize || height > MaxPreviewSize) {
                return QImage();
            }

            const qint64 bytesPerLine = qint64(width) * 4;
            const qint64 pixelsSize = bytesPerLine * height;
            if (size - 8 < pixelsSize || !reader.has(blockData + 8, pixelsSize)) {
                return QImage();
            }

            QImage image(width, height, QImage::Format_RGBA8888);
            if (image.isNull()) {
                return QImage();
            }

            // The rows are stored bottom to top
            const char *pixels = data.constData() + blockData + 8;
            for (int y = 0; y < height; ++y) {
                std::memcpy(image.scanLine(height - 1 - y), pixels + y * bytesPerLine, static_cast<size_t>(bytesPerLine));
            }
            return image;
        }

        if (code == "GLOB" || code == "DNA1" || code == "ENDB") {
            // The content of the file starts: it has no preview.
            return QImage();
        }

        pos = blockData + size;
    }

    return QImage();
}
}

/**
 * @brief Creates the preview of a Blender file from the preview image
 *        that Blender stores in the file when saving it.
 *
 * Files that were saved without a preview (it can be turned off in
 * Blender's preferences, and scripts that run without a window do not
 * write one) keep their icon.
 */
class BlendCreator : public KIO::ThumbnailCreator
{
    Q_OBJECT

public:
    BlendCreator(QObject *parent, const QVariantList &args)
        : KIO::ThumbnailCreator(parent, args)
    {
    }

    KIO::ThumbnailResult create(const KIO::ThumbnailRequest &request) override;
};

KIO::ThumbnailResult BlendCreator::create(const KIO::ThumbnailRequest &request)
{
    const QString path = request.url().toLocalFile();
    if (path.isEmpty()) {
        return KIO::ThumbnailResult::fail();
    }

    const QImage image = blendPreview(readBlendHead(path));
    if (image.isNull()) {
        return KIO::ThumbnailResult::fail();
    }

    return KIO::ThumbnailResult::pass(image);
}

K_PLUGIN_CLASS_WITH_JSON(BlendCreator, "blendthumbnail.json")

#include "blendcreator.moc"
