#include "mainwindow.h"
#include "markdownviewer.h"

#include <QAction>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QStatusBar>
#include <QTextCursor>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      splitter_(new QSplitter(Qt::Horizontal, this)),
      editor_(new QPlainTextEdit(this)),
      preview_(new MarkdownViewer(this)),
      previewTimer_(new QTimer(this)),
      statusLabel_(new QLabel(this)) {
    QFont font("Consolas", 11);
    font.setStyleHint(QFont::Monospace);
    editor_->setFont(font);
    editor_->setTabStopDistance(4 * editor_->fontMetrics().horizontalAdvance(' '));

    preview_->setFont(QFont("Microsoft YaHei UI", 10));

    splitter_->addWidget(editor_);
    splitter_->addWidget(preview_);
    splitter_->setStretchFactor(0, 1);
    splitter_->setStretchFactor(1, 1);
    splitter_->setChildrenCollapsible(false);

    setCentralWidget(splitter_);
    resize(1100, 680);
    setAcceptDrops(true);

    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(120);
    connect(previewTimer_, &QTimer::timeout, this, &MainWindow::updatePreview);

    createActions();
    createMenus();
    createToolBar();
    createModeSwitcher();

    statusBar()->addPermanentWidget(statusLabel_);

    connect(editor_->document(), &QTextDocument::modificationChanged,
            this, &MainWindow::setWindowModified);
    connect(editor_->document(), &QTextDocument::contentsChanged,
            this, &MainWindow::updateStatusBar);
    connect(editor_->document(), &QTextDocument::contentsChanged,
            this, &MainWindow::schedulePreviewUpdate);
    connect(editor_, &QPlainTextEdit::cursorPositionChanged,
            this, &MainWindow::updateStatusBar);

    connect(editor_->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &MainWindow::onEditorScrolled);
    connect(preview_, &MarkdownViewer::imageCacheChanged, this, [this](int) { updateStatusBar(); });
    connect(preview_->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &MainWindow::onPreviewScrolled);

    setCurrentFile(QString());
    setViewMode(ViewMode::SplitPreview);
    updatePreview();
    updateStatusBar();
}

void MainWindow::createActions() {
    wordWrapAction_ = new QAction(tr("自动换行"), this);
    wordWrapAction_->setCheckable(true);
    wordWrapAction_->setChecked(true);
    connect(wordWrapAction_, &QAction::toggled, this, &MainWindow::toggleWordWrap);
}

void MainWindow::createMenus() {
    QMenu *fileMenu = menuBar()->addMenu(tr("文件(&F)"));

    QAction *newAct = fileMenu->addAction(tr("新建(&N)"), this, &MainWindow::newFile);
    newAct->setShortcut(QKeySequence::New);

    QAction *openAct = fileMenu->addAction(tr("打开(&O)..."), this, &MainWindow::openFile);
    openAct->setShortcut(QKeySequence::Open);

    QAction *saveAct = fileMenu->addAction(tr("保存(&S)"), this, &MainWindow::saveFile);
    saveAct->setShortcut(QKeySequence::Save);

    QAction *saveAsAct = fileMenu->addAction(tr("另存为(&A)..."), this, &MainWindow::saveFileAs);
    saveAsAct->setShortcut(QKeySequence::SaveAs);

    fileMenu->addSeparator();
    QAction *exitAct = fileMenu->addAction(tr("退出(&Q)"), this, &QWidget::close);
    exitAct->setShortcut(QKeySequence::Quit);

    QMenu *editMenu = menuBar()->addMenu(tr("编辑(&E)"));

    QAction *undoAct = editMenu->addAction(tr("撤销(&U)"), editor_, &QPlainTextEdit::undo);
    undoAct->setShortcut(QKeySequence::Undo);

    QAction *redoAct = editMenu->addAction(tr("重做(&R)"), editor_, &QPlainTextEdit::redo);
    redoAct->setShortcut(QKeySequence::Redo);

    editMenu->addSeparator();

    QAction *cutAct = editMenu->addAction(tr("剪切(&T)"), editor_, &QPlainTextEdit::cut);
    cutAct->setShortcut(QKeySequence::Cut);

    QAction *copyAct = editMenu->addAction(tr("复制(&C)"), editor_, &QPlainTextEdit::copy);
    copyAct->setShortcut(QKeySequence::Copy);

    QAction *pasteAct = editMenu->addAction(tr("粘贴(&P)"), editor_, &QPlainTextEdit::paste);
    pasteAct->setShortcut(QKeySequence::Paste);

    editMenu->addSeparator();

    QAction *selectAllAct = editMenu->addAction(tr("全选(&A)"), editor_, &QPlainTextEdit::selectAll);
    selectAllAct->setShortcut(QKeySequence::SelectAll);

    QMenu *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    viewMenu->addAction(wordWrapAction_);
    viewMenu->addSeparator();
    viewMenu->addAction(tr("清空图片缓存"), this, [this]() {
        preview_->clearImageCache();
        updatePreview();
        statusBar()->showMessage(tr("已清空图片内存缓存"), 2000);
    });
}

void MainWindow::createToolBar() {
    QToolBar *toolbar = addToolBar(tr("常用"));
    toolbar->setMovable(false);
    toolbar->addAction(tr("新建"), this, &MainWindow::newFile);
    toolbar->addAction(tr("打开"), this, &MainWindow::openFile);
    toolbar->addAction(tr("保存"), this, &MainWindow::saveFile);
    toolbar->addSeparator();
    toolbar->addAction(tr("撤销"), editor_, &QPlainTextEdit::undo);
    toolbar->addAction(tr("重做"), editor_, &QPlainTextEdit::redo);
    toolbar->addSeparator();
    toolbar->addAction(wordWrapAction_);
}

void MainWindow::createModeSwitcher() {
    QWidget *container = new QWidget(menuBar());
    QHBoxLayout *layout = new QHBoxLayout(container);
    layout->setContentsMargins(4, 2, 6, 2);
    layout->setSpacing(2);

    modeGroup_ = new QButtonGroup(this);
    modeGroup_->setExclusive(true);

    auto makeModeBtn = [&](const QString &text, ViewMode mode) {
        QPushButton *btn = new QPushButton(text, container);
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { padding: 3px 10px; border: 1px solid #c6ccd5; border-radius: 3px; background: #f5f7fa; }"
            "QPushButton:hover { background: #e8eef7; }"
            "QPushButton:checked { background: #0067c0; color: #ffffff; border-color: #0067c0; }"
        );
        modeGroup_->addButton(btn, static_cast<int>(mode));
        layout->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, mode]() {
            setViewMode(mode);
        });
        return btn;
    };

    makeModeBtn(tr("纯文本编辑"), ViewMode::EditOnly);
    makeModeBtn(tr("实时预览"), ViewMode::SplitPreview);
    makeModeBtn(tr("渲染（仅查看）"), ViewMode::RenderOnly);

    menuBar()->setCornerWidget(container, Qt::TopRightCorner);
}

void MainWindow::setViewMode(ViewMode mode) {
    viewMode_ = mode;
    if (QAbstractButton *btn = modeGroup_->button(static_cast<int>(mode))) {
        btn->setChecked(true);
    }

    switch (mode) {
    case ViewMode::EditOnly:
        editor_->show();
        preview_->hide();
        break;
    case ViewMode::SplitPreview:
        editor_->show();
        preview_->show();
        updatePreview();
        splitter_->setSizes({width() / 2, width() / 2});
        break;
    case ViewMode::RenderOnly:
        editor_->hide();
        preview_->show();
        updatePreview();
        break;
    }
    updateStatusBar();
}

void MainWindow::schedulePreviewUpdate() {
    if (viewMode_ == ViewMode::EditOnly) {
        return;
    }
    previewTimer_->start();
}

void MainWindow::updatePreview() {
    if (viewMode_ == ViewMode::EditOnly) {
        return;
    }
    QScrollBar *pbar = preview_->verticalScrollBar();
    const int oldVal = pbar ? pbar->value() : 0;
    const int oldMax = pbar ? pbar->maximum() : 0;

    preview_->setMarkdownContent(editor_->toPlainText(), currentBaseDir());

    syncingScroll_ = true;
    if (pbar) {
        if (viewMode_ == ViewMode::SplitPreview) {
            QScrollBar *ebar = editor_->verticalScrollBar();
            if (ebar && ebar->maximum() > 0) {
                const double ratio = static_cast<double>(ebar->value()) / static_cast<double>(ebar->maximum());
                pbar->setValue(static_cast<int>(ratio * pbar->maximum()));
            }
        } else if (oldMax > 0) {
            const double ratio = static_cast<double>(oldVal) / static_cast<double>(oldMax);
            pbar->setValue(static_cast<int>(ratio * pbar->maximum()));
        } else {
            pbar->setValue(oldVal);
        }
    }
    syncingScroll_ = false;
}

void MainWindow::onEditorScrolled(int value) {
    if (syncingScroll_ || viewMode_ != ViewMode::SplitPreview) {
        return;
    }
    QScrollBar *ebar = editor_->verticalScrollBar();
    QScrollBar *pbar = preview_->verticalScrollBar();
    if (!ebar || !pbar || ebar->maximum() <= 0) {
        return;
    }
    syncingScroll_ = true;
    const double ratio = static_cast<double>(value) / static_cast<double>(ebar->maximum());
    pbar->setValue(static_cast<int>(ratio * pbar->maximum()));
    syncingScroll_ = false;
}

void MainWindow::onPreviewScrolled(int value) {
    if (syncingScroll_ || viewMode_ != ViewMode::SplitPreview) {
        return;
    }
    QScrollBar *ebar = editor_->verticalScrollBar();
    QScrollBar *pbar = preview_->verticalScrollBar();
    if (!ebar || !pbar || pbar->maximum() <= 0) {
        return;
    }
    syncingScroll_ = true;
    const double ratio = static_cast<double>(value) / static_cast<double>(pbar->maximum());
    ebar->setValue(static_cast<int>(ratio * ebar->maximum()));
    syncingScroll_ = false;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (maybeSave()) {
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent *event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty()) {
        return;
    }
    const QString filePath = urls.first().toLocalFile();
    if (!filePath.isEmpty() && maybeSave()) {
        loadFile(filePath);
    }
}

void MainWindow::newFile() {
    if (!maybeSave()) {
        return;
    }
    editor_->clear();
    preview_->clearImageCache();
    setCurrentFile(QString());
    updatePreview();
}

void MainWindow::openFile() {
    if (!maybeSave()) {
        return;
    }
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("打开文件"),
        QString(),
        tr("Markdown 文件 (*.md *.markdown);;文本文件 (*.txt *.log *.json *.xml *.csv *.cpp *.h *.py);;所有文件 (*.*)"));
    if (!filePath.isEmpty()) {
        loadFile(filePath);
    }
}

bool MainWindow::saveFile() {
    if (currentFile_.isEmpty()) {
        return saveFileAs();
    }
    return writeFile(currentFile_);
}

bool MainWindow::saveFileAs() {
    const QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("另存为"),
        currentFile_.isEmpty() ? QStringLiteral("untitled.md") : currentFile_,
        tr("Markdown 文件 (*.md);;文本文件 (*.txt);;所有文件 (*.*)"));
    if (filePath.isEmpty()) {
        return false;
    }
    return writeFile(filePath);
}

void MainWindow::toggleWordWrap(bool enabled) {
    editor_->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
}

bool MainWindow::maybeSave() {
    if (!editor_->document()->isModified()) {
        return true;
    }
    const auto ret = QMessageBox::warning(
        this,
        tr("未保存的更改"),
        tr("当前文档已修改，是否保存更改？"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (ret == QMessageBox::Save) {
        return saveFile();
    }
    return ret == QMessageBox::Discard;
}

bool MainWindow::openFilePath(const QString &filePath) {
    return loadFile(filePath);
}

bool MainWindow::loadFile(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("打开失败"),
                             tr("无法打开文件：%1\n%2").arg(filePath, file.errorString()));
        return false;
    }
    QTextStream in(&file);
    editor_->setPlainText(in.readAll());
    preview_->clearImageCache();
    setCurrentFile(filePath);
    updatePreview();
    statusBar()->showMessage(tr("已打开：%1").arg(filePath), 3000);
    return true;
}

bool MainWindow::writeFile(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("保存失败"),
                             tr("无法保存文件：%1\n%2").arg(filePath, file.errorString()));
        return false;
    }
    QTextStream out(&file);
    out << editor_->toPlainText();
    setCurrentFile(filePath);
    statusBar()->showMessage(tr("已保存：%1").arg(filePath), 3000);
    return true;
}

void MainWindow::setCurrentFile(const QString &filePath) {
    currentFile_ = filePath;
    editor_->document()->setModified(false);
    setWindowModified(false);
    updateWindowTitle();
}

QString MainWindow::currentBaseDir() const {
    if (currentFile_.isEmpty()) {
        return QString();
    }
    return QFileInfo(currentFile_).absolutePath();
}

void MainWindow::updateWindowTitle() {
    const QString shownName = currentFile_.isEmpty()
                                  ? tr("未命名.md")
                                  : QFileInfo(currentFile_).fileName();
    setWindowTitle(tr("%1[*] - Markdown 编辑器").arg(shownName));
}

void MainWindow::updateStatusBar() {
    const QTextCursor cursor = editor_->textCursor();
    const int line = cursor.blockNumber() + 1;
    const int col = cursor.columnNumber() + 1;
    const qsizetype chars = editor_->document()->characterCount() - 1;
    QString modeText = tr("实时预览");
    if (viewMode_ == ViewMode::EditOnly) {
        modeText = tr("纯文本编辑");
    } else if (viewMode_ == ViewMode::RenderOnly) {
        modeText = tr("渲染（仅查看）");
    }
    statusLabel_->setText(
        tr("模式: %1  |  行 %2, 列 %3  |  字符 %4  |  图片缓存: %5")
            .arg(modeText)
            .arg(line)
            .arg(col)
            .arg(chars < 0 ? 0 : chars)
            .arg(preview_->cachedImageCount()));
}