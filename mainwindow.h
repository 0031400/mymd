#pragma once

#include <QMainWindow>
#include <QString>

class QPlainTextEdit;
class QLabel;
class QAction;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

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
    void updateWindowTitle();
    void updateStatusBar();

private:
    void createActions();
    void createMenus();
    void createToolBar();
    bool maybeSave();
    bool loadFile(const QString &filePath);
    bool writeFile(const QString &filePath);
    void setCurrentFile(const QString &filePath);

    QPlainTextEdit *editor_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QAction *wordWrapAction_ = nullptr;
    QString currentFile_;
};
