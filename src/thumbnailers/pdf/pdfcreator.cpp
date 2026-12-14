/*
 * SPDX-FileCopyrightText: 2026 Corey Holt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <KIO/ThumbnailCreator>
#include <KPluginFactory>

#include <QImage>
#include <QSizeF>
#include <QUrl>

#include <poppler-qt6.h>

#include <memory>

/**
 * @brief Creates the preview of a PDF document: its first page, rendered with Poppler.
 */
class PdfCreator : public KIO::ThumbnailCreator
{
    Q_OBJECT

public:
    PdfCreator(QObject *parent, const QVariantList &args)
        : KIO::ThumbnailCreator(parent, args)
    {
    }

    KIO::ThumbnailResult create(const KIO::ThumbnailRequest &request) override;
};

KIO::ThumbnailResult PdfCreator::create(const KIO::ThumbnailRequest &request)
{
    const QString path = request.url().toLocalFile();
    if (path.isEmpty()) {
        return KIO::ThumbnailResult::fail();
    }

    const std::unique_ptr<Poppler::Document> document = Poppler::Document::load(path);
    // A document that needs a password has no preview.
    if (!document || document->isLocked() || document->numPages() < 1) {
        return KIO::ThumbnailResult::fail();
    }

    document->setRenderHint(Poppler::Document::Antialiasing, true);
    document->setRenderHint(Poppler::Document::TextAntialiasing, true);

    const std::unique_ptr<Poppler::Page> page = document->page(0);
    if (!page) {
        return KIO::ThumbnailResult::fail();
    }

    // The page size is in points (1/72 inch). Choose the resolution at which
    // the page just fits the requested size, so that no more is rendered
    // than needed, whatever the size of the sheet.
    const QSizeF pageSize = page->pageSizeF();
    const QSizeF targetSize = request.targetSize();
    if (pageSize.isEmpty() || targetSize.isEmpty()) {
        return KIO::ThumbnailResult::fail();
    }

    const qreal scale = qMin(targetSize.width() / pageSize.width(), targetSize.height() / pageSize.height());
    const qreal resolution = qMax<qreal>(1.0, 72.0 * scale);

    const QImage image = page->renderToImage(resolution, resolution);
    if (image.isNull()) {
        return KIO::ThumbnailResult::fail();
    }

    return KIO::ThumbnailResult::pass(image);
}

K_PLUGIN_CLASS_WITH_JSON(PdfCreator, "pdfthumbnail.json")

#include "pdfcreator.moc"
