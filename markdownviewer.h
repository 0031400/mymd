#pragma once

#include <QHash>
#include <QImage>
#include <QSet>
#include <QString>
#include <QTextBrowser>
#include <QUrl>

class QNetworkAccessManager;

class MarkdownViewer : public QTextBrowser {
    Q_OBJECT

public:
    explicit MarkdownViewer(QWidget *parent = nullptr);

    void setMarkdownContent(const QString &markdown, const QString &baseDir);
    void clearImageCache();
    int cachedImageCount() const { return imageCache_.size(); }

signals:
    void imageCacheChanged(int count);

protected:
    QVariant loadResource(int type, const QUrl &name) override;

private:
    QUrl resolveUrl(const QUrl &name) const;
    void fetchRemoteImage(const QUrl &url, const QString &cacheKey);
    void refreshMarkdownKeepScroll();

    QNetworkAccessManager *nam_ = nullptr;
    QString baseDir_;
    QString currentMarkdown_;
    QHash<QString, QImage> imageCache_;
    QSet<QString> inFlight_;
    QSet<QString> failedUrls_;
};