#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class QAction;
class QActionGroup;
class QCloseEvent;
class QDockWidget;
class QLabel;
class QSplitter;
class QTextBrowser;
class QToolBar;
class QUrl;
struct CompileResult;
class CompilerManager;
class LatexEditor;
class PdfViewer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool loadFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void newDocument();
    void openDocument();
    bool saveDocument();
    bool saveDocumentAs();
    void exportPdf();

    void build();
    void toggleAutoCompile(bool enabled);
    void selectEngine(bool checked);
    void configureProgram();

    void appendOutput(const QString &line, bool isError);
    void compilationStarted();
    void compilationFinished(const CompileResult &result);
    void jumpToLine(const QUrl &url);

    void onTextChanged();
    void updateCursorStatus();
    void updatePageLabel(int page);
    void updateZoomLabel(double zoom);
    void showAbout();

private:
    void createActions();
    void createMenus();
    void createPreviewToolbar();
    void createLogDock();
    void createStatusBar();
    void restoreSettings();
    void saveSettings();

    bool maybeSave();
    bool writeToFile(const QString &path);
    void updateTitle();
    void appendMessage(const QString &message, const QString &color);

    LatexEditor *m_editor = nullptr;
    PdfViewer *m_viewer = nullptr;
    CompilerManager *m_compiler = nullptr;
    QSplitter *m_splitter = nullptr;
    QDockWidget *m_logDock = nullptr;
    QTextBrowser *m_log = nullptr;
    QToolBar *m_previewToolbar = nullptr;
    QLabel *m_pageLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_cursorLabel = nullptr;
    QActionGroup *m_engineGroup = nullptr;

    QAction *m_compileAction = nullptr;
    QAction *m_autoCompileAction = nullptr;
    QAction *m_pdflatexAction = nullptr;
    QAction *m_tectonicAction = nullptr;

    QAction *m_newActionHolder = nullptr;
    QAction *m_openActionHolder = nullptr;
    QAction *m_saveActionHolder = nullptr;
    QAction *m_saveAsActionHolder = nullptr;
    QAction *m_exportActionHolder = nullptr;
    QAction *m_exitActionHolder = nullptr;
    QAction *m_undoActionHolder = nullptr;
    QAction *m_redoActionHolder = nullptr;
    QAction *m_cutActionHolder = nullptr;
    QAction *m_copyActionHolder = nullptr;
    QAction *m_pasteActionHolder = nullptr;
    QAction *m_configureActionHolder = nullptr;
    QAction *m_zoomInActionHolder = nullptr;
    QAction *m_zoomOutActionHolder = nullptr;
    QAction *m_fitActionHolder = nullptr;
    QAction *m_previousPageActionHolder = nullptr;
    QAction *m_nextPageActionHolder = nullptr;
    QAction *m_aboutActionHolder = nullptr;

    QString m_currentFile;
    QString m_currentPdf;
    QString m_engine = QStringLiteral("pdflatex");
    QString m_compilerProgram;
};

#endif
