#include "markdownviewer.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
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
    setMarkdown(currentMarkdown_);
}

void MarkdownViewer::clearImageCache() {
    imageCache_.clear();
    failedUrls_.clear();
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

    if (resolved.isLocalFile()) {
        const QString localPath = resolved.toLocalFile();
        QImage img(localPath);
        if (!img.isNull()) {
            imageCache_.insert(cacheKey, img);
            return img;
        }
        return QVariant();
    }

    if (resolved.scheme() == QLatin1String("http") || resolved.scheme() == QLatin1String("https")) {
        fetchRemoteImage(resolved, cacheKey);
        // Return a tiny placeholder until async download completes.
        return QVariant();
    }

    return QTextBrowser::loadResource(type, name);
}

void MarkdownViewer::fetchRemoteImage(const QUrl &url, const QString &cacheKey) {
    if (inFlight_.contains(cacheKey) || failedUrls_.contains(cacheKey)) {
        return;
    }
    inFlight_.insert(cacheKey);

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("User-Agent", "QtTextEditor/1.1");

    QNetworkReply *reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, cacheKey]() {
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

        imageCache_.insert(cacheKey, img);
        refreshMarkdownKeepScroll();
    });
}

void MarkdownViewer::refreshMarkdownKeepScroll() {
    QScrollBar *vbar = verticalScrollBar();
    const int oldVal = vbar ? vbar->value() : 0;
    const int oldMax = vbar ? vbar->maximum() : 0;

    setMarkdown(currentMarkdown_);

    if (vbar) {
        if (oldMax > 0) {
            const double ratio = static_cast<double>(oldVal) / static_cast<double>(oldMax);
            vbar->setValue(static_cast<int>(ratio * vbar->maximum()));
        } else {
            vbar->setValue(oldVal);
        }
    }
}