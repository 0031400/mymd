#include "markdownviewer.h"

#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextDocument>

MarkdownViewer::MarkdownViewer(QWidget *parent)
    : QTextBrowser(parent),
      nam_(new QNetworkAccessManager(this)) {
    setOpenExternalLinks(true);
    setOpenLinks(true);
}

void MarkdownViewer::setMarkdownContent(const QString &markdown, const QString &baseDir) {
    currentMarkdown_ = markdown;
    baseDir_ = baseDir;
    if (!baseDir_.isEmpty()) {
        document()->setBaseUrl(QUrl::fromLocalFile(QDir(baseDir_).absolutePath() + QLatin1Char('/')));
    } else {
        document()->setBaseUrl(QUrl());
    }

    // Pre-scan markdown for remote image URLs so async downloads start immediately
    static const QRegularExpression imgRe(QStringLiteral(R"(!\[[^\]]*\]\(\s*(https?://[^\s\)]+)[^)]*\))"));
    auto it = imgRe.globalMatch(currentMarkdown_);
    while (it.hasNext()) {
        const QString urlStr = it.next().captured(1).trimmed();
        const QUrl url(urlStr);
        if (url.isValid() && !imageCache_.contains(urlStr)) {
            fetchRemoteImage(url, urlStr);
        }
    }

    setMarkdown(currentMarkdown_);

    // Register all cached remote images on the document and force relayout if needed
    for (auto cacheIt = imageCache_.constBegin(); cacheIt != imageCache_.constEnd(); ++cacheIt) {
        const QUrl url(cacheIt.key());
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")) {
            QImage scaled = cacheIt.value();
            if (scaled.width() > 960) {
                scaled = scaled.scaledToWidth(960, Qt::SmoothTransformation);
            }
            document()->addResource(QTextDocument::ImageResource, url, scaled);
        }
    }
    document()->markContentsDirty(0, document()->characterCount());
    viewport()->update();
}

void MarkdownViewer::clearImageCache() {
    imageCache_.clear();
    failedUrls_.clear();
    emit imageCacheChanged(0);
}

QUrl MarkdownViewer::resolveUrl(const QUrl &name) const {
    if (name.scheme() == QLatin1String("http") || name.scheme() == QLatin1String("https")) {
        return name;
    }
    if (name.isLocalFile()) {
        return name;
    }
    const QString raw = name.toString();
    QFileInfo directInfo(raw);
    if (directInfo.isAbsolute()) {
        return QUrl::fromLocalFile(directInfo.absoluteFilePath());
    }
    if (!baseDir_.isEmpty()) {
        return QUrl::fromLocalFile(QDir(baseDir_).absoluteFilePath(raw));
    }
    return name;
}

QVariant MarkdownViewer::loadResource(int type, const QUrl &name) {
    if (type != QTextDocument::ImageResource) {
        return QTextBrowser::loadResource(type, name);
    }

    const QUrl resolved = resolveUrl(name);
    const QString cacheKey = resolved.toString();

    const auto cachedIt = imageCache_.constFind(cacheKey);
    if (cachedIt != imageCache_.constEnd()) {
        return cachedIt.value();
    }

    const QString rawKey = name.toString();
    const auto rawIt = imageCache_.constFind(rawKey);
    if (rawIt != imageCache_.constEnd()) {
        return rawIt.value();
    }

    if (resolved.isLocalFile()) {
        const QString localPath = resolved.toLocalFile();
        QImage img(localPath);
        if (!img.isNull()) {
            imageCache_.insert(cacheKey, img);
            emit imageCacheChanged(imageCache_.size());
            return img;
        }
        return QVariant();
    }

    if (resolved.scheme() == QLatin1String("http") || resolved.scheme() == QLatin1String("https")) {
        fetchRemoteImage(resolved, cacheKey);
        return QVariant();
    }

    return QTextBrowser::loadResource(type, name);
}

void MarkdownViewer::fetchRemoteImage(const QUrl &url, const QString &cacheKey) {
    if (inFlight_.contains(cacheKey) || failedUrls_.contains(cacheKey) || imageCache_.contains(cacheKey)) {
        return;
    }
    inFlight_.insert(cacheKey);

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) QtTextEditor/1.1");

    QNetworkReply *reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, cacheKey]() {
        inFlight_.remove(cacheKey);
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            failedUrls_.insert(cacheKey);
            return;
        }

        const QByteArray data = reply->readAll();
        QImage img;
        if (!img.loadFromData(data) || img.isNull()) {
            failedUrls_.insert(cacheKey);
            return;
        }

        if (img.width() > 960) {
            img = img.scaledToWidth(960, Qt::SmoothTransformation);
        }
        imageCache_.insert(cacheKey, img);
        emit imageCacheChanged(imageCache_.size());
        refreshMarkdownKeepScroll();
    });
}

void MarkdownViewer::refreshMarkdownKeepScroll() {
    QScrollBar *vbar = verticalScrollBar();
    const int oldVal = vbar ? vbar->value() : 0;
    const int oldMax = vbar ? vbar->maximum() : 0;

    setMarkdown(currentMarkdown_);

    for (auto cacheIt = imageCache_.constBegin(); cacheIt != imageCache_.constEnd(); ++cacheIt) {
        const QUrl url(cacheIt.key());
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")) {
            document()->addResource(QTextDocument::ImageResource, url, cacheIt.value());
        }
    }
    document()->markContentsDirty(0, document()->characterCount());
    viewport()->update();

    if (vbar) {
        if (oldMax > 0) {
            const double ratio = static_cast<double>(oldVal) / static_cast<double>(oldMax);
            vbar->setValue(static_cast<int>(ratio * vbar->maximum()));
        } else {
            vbar->setValue(oldVal);
        }
    }
}