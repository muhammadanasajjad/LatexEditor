#include "PdfViewer.h"

#include "Theme.h"

#include <poppler-qt6.h>

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QResizeEvent>
#include <QRunnable>
#include <QScrollBar>
#include <QThreadPool>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

namespace {
constexpr double kBaseDpi = 96.0;
constexpr double kMaxRenderDpi = 1200.0;
constexpr qint64 kMaxImageCacheBytes = 512LL * 1024 * 1024;
constexpr int kPageMargin = 28;

void applyRenderHints(Poppler::Document *document)
{
    document->setRenderHint(Poppler::Document::Antialiasing, true);
    document->setRenderHint(Poppler::Document::TextAntialiasing, true);
    document->setRenderHint(Poppler::Document::TextHinting, true);
    document->setRenderHint(Poppler::Document::TextSlightHinting, true);
}
constexpr int kPageSpacing = 18;
}

class PdfRenderTask : public QRunnable
{
public:
    PdfRenderTask(QPointer<PdfViewer> viewer, const QString &path,
                  int page, double dpi, int generation)
        : m_viewer(viewer), m_path(path), m_page(page), m_dpi(dpi), m_generation(generation)
    {
    }

    void run() override
    {
        if (!m_viewer) {
            return;
        }

        auto document = Poppler::Document::load(m_path);
        if (!document || document->isLocked()) {
            return;
        }
        applyRenderHints(document.get());

        std::unique_ptr<Poppler::Page> page(document->page(m_page));
        if (!page) {
            return;
        }

        const QImage image = page->renderToImage(m_dpi, m_dpi);
        if (image.isNull()) {
            return;
        }

        QPointer<PdfViewer> viewer = m_viewer;
        QMetaObject::invokeMethod(viewer.data(), [viewer, page = m_page, dpi = m_dpi,
                                                  image, generation = m_generation]() {
            if (viewer) {
                viewer->onRenderFinished(page, dpi, image, generation);
            }
        }, Qt::QueuedConnection);
    }

private:
    QPointer<PdfViewer> m_viewer;
    QString m_path;
    int m_page;
    double m_dpi;
    int m_generation;
};

PdfViewer::PdfViewer(QWidget *parent)
    : QAbstractScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setBackgroundRole(QPalette::Window);
    viewport()->setAutoFillBackground(true);

    connect(verticalScrollBar(), &QScrollBar::valueChanged,
            this, &PdfViewer::updateCurrentPage);
    connect(verticalScrollBar(), &QScrollBar::valueChanged,
            this, &PdfViewer::queueVisiblePages);
}

PdfViewer::~PdfViewer()
{
    ++m_generation;
    delete m_document;
}

void PdfViewer::setDocument(const QString &pdfPath)
{
    const double zoomToRestore = m_zoom;
    int pageToRestore = m_currentPage;
    const double fraction = relativeVerticalPosition(pageToRestore);

    clear();
    m_zoom = zoomToRestore;

    auto document = Poppler::Document::load(pdfPath);
    if (!document || document->isLocked()) {
        emit zoomChanged(m_zoom);
        emit documentLoaded(false);
        return;
    }

    applyRenderHints(document.get());
    m_document = document.release();
    m_pdfPath = pdfPath;

    for (int i = 0; i < m_document->numPages(); ++i) {
        std::unique_ptr<Poppler::Page> page(m_document->page(i));
        m_pageSizes.append(page ? page->pageSize() : QSizeF(612, 792));
    }

    rebuildLayout();

    if (pageToRestore < 1) {
        pageToRestore = 1;
    }
    if (pageToRestore > pageCount()) {
        pageToRestore = pageCount();
    }
    m_currentPage = pageToRestore;
    restoreRelativeVerticalPosition(pageToRestore, fraction);

    queueVisiblePages();
    viewport()->update();
    emit zoomChanged(m_zoom);
    emit pageChanged(m_currentPage);
    emit documentLoaded(true);
}

void PdfViewer::clear()
{
    ++m_generation;
    m_pendingPages.clear();
    m_imageCache.clear();
    delete m_document;
    m_document = nullptr;
    m_pdfPath.clear();
    m_pageSizes.clear();
    m_pageLayout.clear();
    m_currentPage = 1;
    m_zoom = 1.0;
    updateScrollRanges();
    viewport()->update();
}

void PdfViewer::zoomIn()
{
    setZoom(m_zoom * 1.25);
}

void PdfViewer::zoomOut()
{
    setZoom(m_zoom / 1.25);
}

void PdfViewer::fitToWidth()
{
    if (pageCount() == 0 || m_pageSizes.first().width() <= 0) {
        return;
    }
    const double availableWidth = qMax(100.0, double(viewport()->width() - 2 * kPageMargin));
    setZoom(availableWidth * 72.0 / (kBaseDpi * m_pageSizes.first().width()));
}

void PdfViewer::goToPage(int page)
{
    if (pageCount() == 0) {
        return;
    }
    page = qBound(1, page, pageCount());
    m_currentPage = page;
    const int top = pageRect(page - 1).top() - kPageMargin;
    verticalScrollBar()->setValue(qMax(0, top));
    queueVisiblePages();
    emit pageChanged(m_currentPage);
}

int PdfViewer::pageCount() const
{
    return m_pageSizes.size();
}

int PdfViewer::currentPage() const
{
    return m_currentPage;
}

double PdfViewer::zoom() const
{
    return m_zoom;
}

void PdfViewer::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(viewport());
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.fillRect(viewport()->rect(), QColor(Theme::PdfBackdrop));

    if (!m_document) {
        return;
    }

    const int dx = horizontalScrollBar()->value();
    const int dy = verticalScrollBar()->value();
    const QRect visible = viewport()->rect().adjusted(-100, -100, 100, 100).translated(dx, dy);

    painter.translate(-dx, -dy);

    for (int i = 0; i < m_pageLayout.size(); ++i) {
        const QRect rect = m_pageLayout.at(i);
        if (!rect.intersects(visible)) {
            continue;
        }

        painter.fillRect(rect.adjusted(4, 4, 4, 4), QColor(Theme::Borders));
        painter.fillRect(rect, Qt::white);
        painter.setPen(QColor(Theme::Borders));
        painter.drawRect(rect);

        const QImage image = m_imageCache.value(i);
        if (!image.isNull()) {
            const QSizeF logicalSize = QSizeF(image.size()) / image.devicePixelRatio();
            painter.drawImage(QRectF(rect.topLeft(), logicalSize), image);
        } else {
            painter.setPen(QColor(Theme::LineNumbers));
            painter.drawText(rect, Qt::AlignCenter,
                             QStringLiteral("Rendering page %1...").arg(i + 1));
        }
    }

    queueVisiblePages();
}

void PdfViewer::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);

    if (m_pageLayout.isEmpty()) {
        return;
    }

    const int page = m_currentPage;
    const double fraction = relativeVerticalPosition(page);
    rebuildLayout();
    restoreRelativeVerticalPosition(page, fraction);
    queueVisiblePages();
}

void PdfViewer::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->angleDelta().y() > 0) {
            zoomIn();
        } else if (event->angleDelta().y() < 0) {
            zoomOut();
        }
        event->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
}

void PdfViewer::mousePressEvent(QMouseEvent *event)
{
    const QPoint documentPoint = event->pos() + QPoint(horizontalScrollBar()->value(),
                                                        verticalScrollBar()->value());
    for (int i = 0; i < m_pageLayout.size(); ++i) {
        if (m_pageLayout.at(i).contains(documentPoint)) {
            if (m_currentPage != i + 1) {
                m_currentPage = i + 1;
                emit pageChanged(m_currentPage);
            }
            break;
        }
    }
    QAbstractScrollArea::mousePressEvent(event);
}

void PdfViewer::onRenderFinished(int page, double dpi, const QImage &image, int generation)
{
    if (generation != m_generation || std::abs(dpi - viewDpi()) > 1.0) {
        return;
    }

    QImage prepared = image;
    prepared.setDevicePixelRatio(qMax(1.0, dpi / (kBaseDpi * m_zoom)));
    m_imageCache.insert(page, prepared);
    m_pendingPages.remove(page);

    qint64 cachedBytes = 0;
    for (const QImage &cached : m_imageCache) {
        cachedBytes += cached.sizeInBytes();
    }
    if (cachedBytes > kMaxImageCacheBytes) {
        QSet<int> keep;
        const QRect visible = viewport()->rect()
                                  .adjusted(-100, -100, 100, 100)
                                  .translated(horizontalScrollBar()->value(),
                                              verticalScrollBar()->value());
        for (int i = 0; i < m_pageLayout.size(); ++i) {
            if (m_pageLayout.at(i).intersects(visible)) {
                keep.insert(i);
            }
        }

        for (int cachedPage : m_imageCache.keys()) {
            if (cachedBytes <= kMaxImageCacheBytes) {
                break;
            }
            if (cachedPage == page || keep.contains(cachedPage)) {
                continue;
            }
            cachedBytes -= m_imageCache.take(cachedPage).sizeInBytes();
        }
    }

    const QRect rect = pageRect(page)
                           .translated(-horizontalScrollBar()->value(),
                                       -verticalScrollBar()->value())
                           .adjusted(-4, -4, 4, 4);
    viewport()->update(rect);
}

void PdfViewer::rebuildLayout()
{
    m_pageLayout.clear();

    if (m_pageSizes.isEmpty()) {
        updateScrollRanges();
        return;
    }

    const double logicalDpi = kBaseDpi * m_zoom;
    int y = kPageMargin;

    for (const QSizeF &size : m_pageSizes) {
        const int width = qMax(1, int(std::round(size.width() * logicalDpi / 72.0)));
        const int height = qMax(1, int(std::round(size.height() * logicalDpi / 72.0)));
        int x = (viewport()->width() - width) / 2;
        x = qMax(kPageMargin, x);
        m_pageLayout.append(QRect(x, y, width, height));
        y += height + kPageSpacing;
    }

    updateScrollRanges();
}

void PdfViewer::updateScrollRanges()
{
    int contentWidth = 2 * kPageMargin;
    int contentHeight = 2 * kPageMargin;

    for (const QRect &rect : m_pageLayout) {
        contentWidth = qMax(contentWidth, rect.right() + kPageMargin);
        contentHeight = qMax(contentHeight, rect.bottom() + kPageMargin);
    }

    horizontalScrollBar()->setRange(0, qMax(0, contentWidth - viewport()->width()));
    verticalScrollBar()->setRange(0, qMax(0, contentHeight - viewport()->height()));
}

void PdfViewer::updateCurrentPage()
{
    if (pageCount() == 0) {
        return;
    }

    const int centerY = verticalScrollBar()->value() + viewport()->height() / 2;
    int nearest = 0;
    int nearestDistance = std::numeric_limits<int>::max();

    for (int i = 0; i < m_pageLayout.size(); ++i) {
        const QRect rect = m_pageLayout.at(i);
        if (centerY >= rect.top() && centerY <= rect.bottom()) {
            nearest = i;
            break;
        }
        const int distance = std::min(std::abs(centerY - rect.top()),
                                      std::abs(centerY - rect.bottom()));
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearest = i;
        }
    }

    if (nearest + 1 != m_currentPage) {
        m_currentPage = nearest + 1;
        emit pageChanged(m_currentPage);
    }
}

void PdfViewer::queueVisiblePages()
{
    if (!m_document) {
        return;
    }

    const QRect visible = viewport()->rect()
                              .adjusted(-100, -100, 100, 100)
                              .translated(horizontalScrollBar()->value(),
                                          verticalScrollBar()->value());

    for (int i = 0; i < m_pageLayout.size(); ++i) {
        if (m_pageLayout.at(i).intersects(visible)) {
            queuePage(i);
        }
    }
}

void PdfViewer::queuePage(int page)
{
    if (page < 0 || page >= pageCount()
        || m_imageCache.contains(page) || m_pendingPages.contains(page)) {
        return;
    }

    m_pendingPages.insert(page);
    auto *task = new PdfRenderTask(this, m_pdfPath, page, viewDpi(), m_generation);
    QThreadPool::globalInstance()->start(task);
}

void PdfViewer::setZoom(double zoom)
{
    zoom = qBound(0.25, zoom, 6.0);
    if (std::abs(zoom - m_zoom) < 0.001 || pageCount() == 0) {
        return;
    }

    const int page = m_currentPage;
    const double fraction = relativeVerticalPosition(page);

    ++m_generation;
    m_pendingPages.clear();
    m_imageCache.clear();
    m_zoom = zoom;

    rebuildLayout();
    restoreRelativeVerticalPosition(page, fraction);
    queueVisiblePages();
    viewport()->update();
    emit zoomChanged(m_zoom);
}

double PdfViewer::viewDpi() const
{
    return qMin(kMaxRenderDpi,
                qMax(1.0, kBaseDpi * m_zoom * viewport()->devicePixelRatioF()));
}

double PdfViewer::relativeVerticalPosition(int page) const
{
    if (page < 1 || page > m_pageLayout.size()) {
        return 0.0;
    }
    const QRect rect = m_pageLayout.at(page - 1);
    const int scroll = verticalScrollBar()->value();
    return qBound(0.0, double(scroll - rect.top()) / qMax(1, rect.height()), 1.0);
}

void PdfViewer::restoreRelativeVerticalPosition(int page, double fraction)
{
    if (page < 1 || page > m_pageLayout.size()) {
        return;
    }
    const QRect rect = m_pageLayout.at(page - 1);
    const int target = int(rect.top() + fraction * rect.height()) - kPageMargin;
    verticalScrollBar()->setValue(qMax(0, target));
}

QRect PdfViewer::pageRect(int page) const
{
    if (page < 0 || page >= m_pageLayout.size()) {
        return {};
    }
    return m_pageLayout.at(page);
}
