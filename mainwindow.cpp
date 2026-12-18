#include "mainwindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTextCursor>
#include <QTextStream>
#include <QToolBar>
#include <QUrl>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      editor_(new QPlainTextEdit(this)),
      statusLabel_(new QLabel(this)) {
    QFont font("Consolas", 11);
    font.setStyleHint(QFont::Monospace);
    editor_->setFont(font);
    editor_->setTabStopDistance(4 * editor_->fontMetrics().horizontalAdvance(' '));

    setCentralWidget(editor_);
    resize(900, 620);
    setAcceptDrops(true);

    createActions();
    createMenus();
    createToolBar();

    statusBar()->addPermanentWidget(statusLabel_);

    connect(editor_->document(), &QTextDocument::modificationChanged,
            this, &MainWindow::setWindowModified);
    connect(editor_->document(), &QTextDocument::contentsChanged,
            this, &MainWindow::updateStatusBar);
    connect(editor_, &QPlainTextEdit::cursorPositionChanged,
            this, &MainWindow::updateStatusBar);

    setCurrentFile(QString());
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
    setCurrentFile(QString());
}

void MainWindow::openFile() {
    if (!maybeSave()) {
        return;
    }
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("打开文本文件"),
        QString(),
        tr("文本文件 (*.txt *.md *.log *.json *.xml *.csv *.cpp *.h *.py);;所有文件 (*.*)"));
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
        currentFile_.isEmpty() ? QStringLiteral("untitled.txt") : currentFile_,
        tr("文本文件 (*.txt);;所有文件 (*.*)"));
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

bool MainWindow::loadFile(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("打开失败"),
                             tr("无法打开文件：%1\n%2").arg(filePath, file.errorString()));
        return false;
    }
    QTextStream in(&file);
    editor_->setPlainText(in.readAll());
    setCurrentFile(filePath);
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

void MainWindow::updateWindowTitle() {
    const QString shownName = currentFile_.isEmpty()
                                  ? tr("未命名.txt")
                                  : QFileInfo(currentFile_).fileName();
    setWindowTitle(tr("%1[*] - 文本编辑器").arg(shownName));
}

void MainWindow::updateStatusBar() {
    const QTextCursor cursor = editor_->textCursor();
    const int line = cursor.blockNumber() + 1;
    const int col = cursor.columnNumber() + 1;
    const qsizetype chars = editor_->document()->characterCount() - 1;
    statusLabel_->setText(tr("行 %1, 列 %2  |  字符 %3").arg(line).arg(col).arg(chars < 0 ? 0 : chars));
}
