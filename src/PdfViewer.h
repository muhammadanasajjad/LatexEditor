#ifndef PDFVIEWER_H
#define PDFVIEWER_H

#include <QAbstractScrollArea>
#include <QHash>
#include <QImage>
#include <QSet>
#include <QSize>
#include <QVector>

namespace Poppler {
class Document;
}

class PdfRenderTask;

class PdfViewer : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit PdfViewer(QWidget *parent = nullptr);
    ~PdfViewer() override;

    void setDocument(const QString &pdfPath);
    void clear();

    void zoomIn();
    void zoomOut();
    void fitToWidth();
    void goToPage(int page);

    int pageCount() const;
    int currentPage() const;
    double zoom() const;

signals:
    void documentLoaded(bool success);
    void pageChanged(int page);
    void zoomChanged(double zoom);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void onRenderFinished(int page, double dpi, const QImage &image, int generation);

private:
    friend class PdfRenderTask;

    void rebuildLayout();
    void updateScrollRanges();
    void updateCurrentPage();
    void queueVisiblePages();
    void queuePage(int page);
    void setZoom(double zoom);
    double viewDpi() const;
    double relativeVerticalPosition(int page) const;
    void restoreRelativeVerticalPosition(int page, double fraction);
    QRect pageRect(int page) const;

    Poppler::Document *m_document = nullptr;
    QString m_pdfPath;
    QVector<QSizeF> m_pageSizes;
    QVector<QRect> m_pageLayout;
    QHash<int, QImage> m_imageCache;
    QSet<int> m_pendingPages;
    double m_zoom = 1.0;
    int m_generation = 0;
    int m_currentPage = 1;
};

#endif
