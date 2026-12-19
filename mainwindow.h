#pragma once

#include <QMainWindow>
#include <QString>

class QPlainTextEdit;
class QLabel;
class QAction;
class QSplitter;
class QTimer;
class QButtonGroup;
class MarkdownViewer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class ViewMode {
        EditOnly = 0,
        SplitPreview = 1,
        RenderOnly = 2
    };

    explicit MainWindow(QWidget *parent = nullptr);
    bool openFilePath(const QString &filePath);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void newFile();
    void openFile();
    bool saveFile();
    bool saveFileAs();
    void toggleWordWrap(bool enabled);
    void setViewMode(ViewMode mode);
    void schedulePreviewUpdate();
    void updatePreview();
    void onEditorScrolled(int value);
    void onPreviewScrolled(int value);
    void updateWindowTitle();
    void updateStatusBar();

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createModeSwitcher();
    bool maybeSave();
    bool loadFile(const QString &filePath);
    bool writeFile(const QString &filePath);
    void setCurrentFile(const QString &filePath);
    QString currentBaseDir() const;

    QSplitter *splitter_ = nullptr;
    QPlainTextEdit *editor_ = nullptr;
    MarkdownViewer *preview_ = nullptr;
    QTimer *previewTimer_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QAction *wordWrapAction_ = nullptr;
    QButtonGroup *modeGroup_ = nullptr;
    QString currentFile_;
    ViewMode viewMode_ = ViewMode::SplitPreview;
    bool syncingScroll_ = false;
};