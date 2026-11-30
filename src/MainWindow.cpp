#include "MainWindow.h"

#include "CompilerManager.h"
#include "LatexEditor.h"
#include "PdfViewer.h"
#include "Theme.h"

#include <cstdlib>

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTextBrowser>
#include <QTextCursor>
#include <QToolBar>
#include <QVariant>
#include <QUrl>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_compiler(new CompilerManager(this)),
      m_editor(new LatexEditor(this)),
      m_viewer(new PdfViewer(this))
{
    setWindowTitle(QStringLiteral("Untitled[*] - LaTeX Live Editor"));
    createActions();
    createPreviewToolbar();
    createLogDock();
    createMenus();
    createStatusBar();

    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->addWidget(m_editor);

    QWidget *previewPane = new QWidget(m_splitter);
    QVBoxLayout *previewLayout = new QVBoxLayout(previewPane);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(0);
    previewLayout->addWidget(m_previewToolbar);
    previewLayout->addWidget(m_viewer);
    m_splitter->addWidget(previewPane);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes(QList<int> { 500, 500 });
    setCentralWidget(m_splitter);

    connect(m_editor, &LatexEditor::textChanged, this, &MainWindow::onTextChanged);
    connect(m_editor, &LatexEditor::cursorPositionChanged,
            this, &MainWindow::updateCursorStatus);
    connect(m_compiler, &CompilerManager::compilationStarted,
            this, &MainWindow::compilationStarted);
    connect(m_compiler, &CompilerManager::compilationFinished,
            this, &MainWindow::compilationFinished);
    connect(m_compiler, &CompilerManager::outputLine,
            this, &MainWindow::appendOutput);
    connect(m_viewer, &PdfViewer::pageChanged, this, &MainWindow::updatePageLabel);
    connect(m_viewer, &PdfViewer::zoomChanged, this, &MainWindow::updateZoomLabel);
    connect(m_viewer, &PdfViewer::documentLoaded, this, [this](bool success) {
        if (!success) {
            appendMessage(QStringLiteral("Could not open the compiled PDF."), Theme::Error);
        }
    });

    restoreSettings();
    updateTitle();
    updateCursorStatus();
    updatePageLabel(1);
    updateZoomLabel(m_viewer->zoom());
}

MainWindow::~MainWindow() = default;

bool MainWindow::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Open failed"),
                             tr("Cannot open %1:\n%2").arg(path, file.errorString()));
        return false;
    }

    const QString contents = QString::fromUtf8(file.readAll());
    {
        QSignalBlocker blocker(m_editor);
        m_editor->setPlainText(contents);
    }
    m_editor->document()->setModified(false);
    m_currentFile = QFileInfo(path).absoluteFilePath();
    m_currentPdf.clear();
    m_viewer->clear();
    m_log->clear();
    updateTitle();
    m_statusLabel->setText(tr("Opened %1").arg(QFileInfo(path).fileName()));
    build();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    saveSettings();
    event->accept();
}

void MainWindow::newDocument()
{
    if (!maybeSave()) {
        return;
    }

    m_editor->clear();
    m_editor->document()->setModified(false);
    m_currentFile.clear();
    m_currentPdf.clear();
    m_viewer->clear();
    m_log->clear();
    updateTitle();
    m_statusLabel->setText(tr("New document"));
}

void MainWindow::openDocument()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open LaTeX document"), QString(),
        tr("LaTeX documents (*.tex *.ltx);;All files (*)"));
    if (!path.isEmpty()) {
        loadFile(path);
    }
}

bool MainWindow::saveDocument()
{
    if (m_currentFile.isEmpty()) {
        return saveDocumentAs();
    }
    return writeToFile(m_currentFile);
}

bool MainWindow::saveDocumentAs()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save LaTeX document"), QStringLiteral("untitled.tex"),
        tr("LaTeX documents (*.tex);;All files (*)"));
    if (path.isEmpty()) {
        return false;
    }
    return writeToFile(path);
}

void MainWindow::exportPdf()
{
    if (m_currentPdf.isEmpty() || !QFile::exists(m_currentPdf)) {
        QMessageBox::information(this, tr("Export PDF"),
                                 tr("Compile the document successfully before exporting."));
        return;
    }

    const QString target = QFileDialog::getSaveFileName(
        this, tr("Export PDF"), QStringLiteral("document.pdf"),
        tr("PDF files (*.pdf);;All files (*)"));
    if (target.isEmpty()) {
        return;
    }

    QFile::remove(target);
    if (!QFile::copy(m_currentPdf, target)) {
        QMessageBox::warning(this, tr("Export failed"),
                             tr("Could not write %1.").arg(target));
        return;
    }
    m_statusLabel->setText(tr("PDF exported to %1").arg(QFileInfo(target).fileName()));
}

void MainWindow::build()
{
    if (!m_currentFile.isEmpty()) {
        writeToFile(m_currentFile);
    }
    m_compiler->compileNow(m_editor->toPlainText(), m_currentFile);
}

void MainWindow::toggleAutoCompile(bool enabled)
{
    m_statusLabel->setText(enabled ? tr("Auto-compile enabled") : tr("Auto-compile disabled"));
}

void MainWindow::selectEngine(bool checked)
{
    if (!checked) {
        return;
    }

    QAction *action = qobject_cast<QAction *>(sender());
    if (!action) {
        return;
    }

    m_engine = action->data().toString();
    m_compiler->setEngine(m_engine);
    m_statusLabel->setText(tr("Compiler: %1").arg(m_engine));
    build();
}

void MainWindow::configureProgram()
{
    bool accepted = false;
    const QString defaultValue = m_compilerProgram.isEmpty() ? m_engine : m_compilerProgram;
    const QString value = QInputDialog::getText(
        this, tr("Compiler program"),
        tr("Executable name or absolute path:"),
        QLineEdit::Normal, defaultValue, &accepted);
    if (!accepted) {
        return;
    }

    m_compilerProgram = value.trimmed();
    m_compiler->setProgram(m_compilerProgram);
    m_statusLabel->setText(tr("Compiler program set to %1")
                               .arg(m_compilerProgram.isEmpty() ? m_engine : m_compilerProgram));
}

void MainWindow::appendOutput(const QString &line, bool isError)
{
    m_log->append(CompilerManager::formatLogLine(line, isError));
}

void MainWindow::compilationStarted()
{
    m_compileAction->setEnabled(false);
    m_log->clear();
    appendMessage(tr("Compiling with %1...").arg(m_engine), Theme::LineNumbers);
    m_statusLabel->setText(tr("Compiling..."));
}

void MainWindow::compilationFinished(const CompileResult &result)
{
    m_compileAction->setEnabled(true);

    if (result.success) {
        m_currentPdf = result.pdfPath;
        m_viewer->setDocument(m_currentPdf);
        appendMessage(tr("Build succeeded."), Theme::Math);
        m_statusLabel->setText(tr("Build succeeded - %1 page(s)").arg(m_viewer->pageCount()));
    } else {
        appendMessage(tr("Build failed (exit code %1).").arg(result.exitCode),
                      Theme::Error);
        m_statusLabel->setText(tr("Build failed"));
    }
}

void MainWindow::jumpToLine(const QUrl &url)
{
    if (url.scheme() != QStringLiteral("line")) {
        return;
    }

    const QString value = url.host().isEmpty() ? url.path() : url.host();
    bool ok = false;
    const int line = value.toInt(&ok);
    if (ok && line > 0) {
        m_editor->gotoLine(line);
    }
}

void MainWindow::onTextChanged()
{
    updateTitle();
    if (m_autoCompileAction && m_autoCompileAction->isChecked()) {
        if (!m_currentFile.isEmpty()) {
            writeToFile(m_currentFile);
        }
        m_compiler->scheduleCompile(m_editor->toPlainText(), m_currentFile);
    }
}

void MainWindow::updateCursorStatus()
{
    const QTextCursor cursor = m_editor->textCursor();
    m_cursorLabel->setText(tr("Ln %1, Col %2")
                               .arg(cursor.blockNumber() + 1)
                               .arg(cursor.columnNumber() + 1));
}

void MainWindow::updatePageLabel(int page)
{
    m_pageLabel->setText(tr("%1 / %2").arg(page).arg(qMax(1, m_viewer->pageCount())));
}

void MainWindow::updateZoomLabel(double zoom)
{
    m_statusLabel->setText(tr("Zoom %1%").arg(qRound(zoom * 100.0)));
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("About LaTeX Live Editor"),
        tr("A native Qt 6 LaTeX editor with live PDF preview powered by Poppler."));
}

void MainWindow::createActions()
{
    QAction *newAction = new QAction(tr("&New"), this);
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, &MainWindow::newDocument);

    QAction *openAction = new QAction(tr("&Open..."), this);
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::openDocument);

    QAction *saveAction = new QAction(tr("&Save"), this);
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, &MainWindow::saveDocument);

    QAction *saveAsAction = new QAction(tr("Save &As..."), this);
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, &MainWindow::saveDocumentAs);

    QAction *exportAction = new QAction(tr("&Export PDF..."), this);
    exportAction->setShortcut(QKeySequence(tr("Ctrl+E")));
    connect(exportAction, &QAction::triggered, this, &MainWindow::exportPdf);

    QAction *exitAction = new QAction(tr("E&xit"), this);
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    m_newActionHolder = newAction;
    m_openActionHolder = openAction;
    m_saveActionHolder = saveAction;
    m_saveAsActionHolder = saveAsAction;
    m_exportActionHolder = exportAction;
    m_exitActionHolder = exitAction;

    QAction *undoAction = new QAction(tr("&Undo"), this);
    undoAction->setShortcut(QKeySequence::Undo);
    connect(undoAction, &QAction::triggered, m_editor, &QPlainTextEdit::undo);

    QAction *redoAction = new QAction(tr("&Redo"), this);
    redoAction->setShortcut(QKeySequence::Redo);
    connect(redoAction, &QAction::triggered, m_editor, &QPlainTextEdit::redo);

    QAction *cutAction = new QAction(tr("Cu&t"), this);
    cutAction->setShortcut(QKeySequence::Cut);
    connect(cutAction, &QAction::triggered, m_editor, &QPlainTextEdit::cut);

    QAction *copyAction = new QAction(tr("&Copy"), this);
    copyAction->setShortcut(QKeySequence::Copy);
    connect(copyAction, &QAction::triggered, m_editor, &QPlainTextEdit::copy);

    QAction *pasteAction = new QAction(tr("&Paste"), this);
    pasteAction->setShortcut(QKeySequence::Paste);
    connect(pasteAction, &QAction::triggered, m_editor, &QPlainTextEdit::paste);

    m_undoActionHolder = undoAction;
    m_redoActionHolder = redoAction;
    m_cutActionHolder = cutAction;
    m_copyActionHolder = copyAction;
    m_pasteActionHolder = pasteAction;

    m_compileAction = new QAction(tr("&Compile"), this);
    m_compileAction->setShortcut(QKeySequence(tr("Ctrl+B")));
    connect(m_compileAction, &QAction::triggered, this, &MainWindow::build);

    m_autoCompileAction = new QAction(tr("Auto-compile"), this);
    m_autoCompileAction->setCheckable(true);
    m_autoCompileAction->setChecked(true);
    connect(m_autoCompileAction, &QAction::toggled,
            this, &MainWindow::toggleAutoCompile);

    m_engineGroup = new QActionGroup(this);
    m_engineGroup->setExclusive(true);

    m_pdflatexAction = new QAction(tr("pdflatex"), this);
    m_pdflatexAction->setCheckable(true);
    m_pdflatexAction->setChecked(true);
    m_pdflatexAction->setData(QStringLiteral("pdflatex"));
    m_engineGroup->addAction(m_pdflatexAction);
    connect(m_pdflatexAction, &QAction::triggered, this, &MainWindow::selectEngine);

    m_tectonicAction = new QAction(tr("tectonic"), this);
    m_tectonicAction->setCheckable(true);
    m_tectonicAction->setData(QStringLiteral("tectonic"));
    m_engineGroup->addAction(m_tectonicAction);
    connect(m_tectonicAction, &QAction::triggered, this, &MainWindow::selectEngine);

    QAction *configureAction = new QAction(tr("Configure program..."), this);
    connect(configureAction, &QAction::triggered, this, &MainWindow::configureProgram);
    m_configureActionHolder = configureAction;

    QAction *zoomInAction = new QAction(tr("Zoom &In"), this);
    zoomInAction->setShortcut(QKeySequence(tr("Ctrl+=")));
    connect(zoomInAction, &QAction::triggered, m_viewer, &PdfViewer::zoomIn);

    QAction *zoomOutAction = new QAction(tr("Zoom &Out"), this);
    zoomOutAction->setShortcut(QKeySequence(tr("Ctrl+-")));
    connect(zoomOutAction, &QAction::triggered, m_viewer, &PdfViewer::zoomOut);

    QAction *fitAction = new QAction(tr("&Fit to Width"), this);
    fitAction->setShortcut(QKeySequence(tr("Ctrl+0")));
    connect(fitAction, &QAction::triggered, m_viewer, &PdfViewer::fitToWidth);

    QAction *previousPageAction = new QAction(tr("Previous Page"), this);
    connect(previousPageAction, &QAction::triggered, this, [this]() {
        m_viewer->goToPage(m_viewer->currentPage() - 1);
    });

    QAction *nextPageAction = new QAction(tr("Next Page"), this);
    connect(nextPageAction, &QAction::triggered, this, [this]() {
        m_viewer->goToPage(m_viewer->currentPage() + 1);
    });

    m_zoomInActionHolder = zoomInAction;
    m_zoomOutActionHolder = zoomOutAction;
    m_fitActionHolder = fitAction;
    m_previousPageActionHolder = previousPageAction;
    m_nextPageActionHolder = nextPageAction;

    QAction *aboutAction = new QAction(tr("&About"), this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
    m_aboutActionHolder = aboutAction;
}

void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(m_newActionHolder);
    fileMenu->addAction(m_openActionHolder);
    fileMenu->addAction(m_saveActionHolder);
    fileMenu->addAction(m_saveAsActionHolder);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exportActionHolder);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitActionHolder);

    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));
    editMenu->addAction(m_undoActionHolder);
    editMenu->addAction(m_redoActionHolder);
    editMenu->addSeparator();
    editMenu->addAction(m_cutActionHolder);
    editMenu->addAction(m_copyActionHolder);
    editMenu->addAction(m_pasteActionHolder);

    QMenu *buildMenu = menuBar()->addMenu(tr("&Build"));
    buildMenu->addAction(m_compileAction);
    buildMenu->addAction(m_autoCompileAction);
    buildMenu->addSeparator();
    QMenu *engineMenu = buildMenu->addMenu(tr("&Engine"));
    engineMenu->addAction(m_pdflatexAction);
    engineMenu->addAction(m_tectonicAction);
    buildMenu->addAction(m_configureActionHolder);

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(m_logDock->toggleViewAction());
    viewMenu->addSeparator();
    viewMenu->addAction(m_zoomInActionHolder);
    viewMenu->addAction(m_zoomOutActionHolder);
    viewMenu->addAction(m_fitActionHolder);
    viewMenu->addSeparator();
    viewMenu->addAction(m_previousPageActionHolder);
    viewMenu->addAction(m_nextPageActionHolder);

    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(m_aboutActionHolder);
}

void MainWindow::createPreviewToolbar()
{
    m_previewToolbar = new QToolBar(tr("Preview"), this);
    m_previewToolbar->setObjectName(QStringLiteral("previewToolbar"));
    m_previewToolbar->setMovable(false);
    m_previewToolbar->addAction(m_compileAction);
    m_previewToolbar->addAction(m_autoCompileAction);
    m_previewToolbar->addSeparator();
    m_previewToolbar->addAction(m_zoomOutActionHolder);
    m_previewToolbar->addAction(m_zoomInActionHolder);
    m_previewToolbar->addAction(m_fitActionHolder);
    m_previewToolbar->addSeparator();
    m_previewToolbar->addAction(m_previousPageActionHolder);
    m_previewToolbar->addAction(m_nextPageActionHolder);

    m_pageLabel = new QLabel(tr("1 / 1"), m_previewToolbar);
    m_pageLabel->setMinimumWidth(70);
    m_pageLabel->setAlignment(Qt::AlignCenter);
    m_previewToolbar->addWidget(m_pageLabel);
}

void MainWindow::createLogDock()
{
    m_logDock = new QDockWidget(tr("Build Log"), this);
    m_logDock->setObjectName(QStringLiteral("buildLogDock"));
    m_logDock->setFeatures(QDockWidget::DockWidgetClosable
                           | QDockWidget::DockWidgetMovable
                           | QDockWidget::DockWidgetFloatable);

    m_log = new QTextBrowser(m_logDock);
    m_log->setReadOnly(true);
    m_log->setOpenLinks(false);
    m_logDock->setWidget(m_log);

    addDockWidget(Qt::BottomDockWidgetArea, m_logDock);
    connect(m_log, &QTextBrowser::anchorClicked, this, &MainWindow::jumpToLine);
}

void MainWindow::createStatusBar()
{
    m_statusLabel = new QLabel(tr("Ready"), this);
    m_cursorLabel = new QLabel(tr("Ln 1, Col 1"), this);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_cursorLabel);
}

void MainWindow::restoreSettings()
{
    QSettings settings(QStringLiteral("LatexLive"), QStringLiteral("LatexLiveEditor"));

    restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    restoreState(settings.value(QStringLiteral("windowState")).toByteArray());

    if (settings.contains(QStringLiteral("splitterSizes"))) {
        m_splitter->setSizes(settings.value(QStringLiteral("splitterSizes")).value<QList<int>>());
    }

    const bool autoCompile = settings.value(QStringLiteral("autoCompile"), true).toBool();
    m_autoCompileAction->setChecked(autoCompile);

    const QString environmentEngine = QString::fromLocal8Bit(qgetenv("LATEX_LIVE_ENGINE"));
    const QString environmentProgram = QString::fromLocal8Bit(qgetenv("LATEX_LIVE_PROGRAM"));

    m_engine = environmentEngine.isEmpty()
                   ? settings.value(QStringLiteral("engine"), QStringLiteral("pdflatex")).toString()
                   : environmentEngine;
    if (m_engine.compare(QStringLiteral("tectonic"), Qt::CaseInsensitive) == 0) {
        m_tectonicAction->setChecked(true);
        m_engine = QStringLiteral("tectonic");
    } else {
        m_pdflatexAction->setChecked(true);
        m_engine = QStringLiteral("pdflatex");
    }

    m_compilerProgram = environmentProgram.isEmpty()
                            ? settings.value(QStringLiteral("program")).toString()
                            : environmentProgram;
    m_compiler->setEngine(m_engine);
    m_compiler->setProgram(m_compilerProgram);
    m_compiler->setDebounceInterval(800);
}

void MainWindow::saveSettings()
{
    QSettings settings(QStringLiteral("LatexLive"), QStringLiteral("LatexLiveEditor"));
    settings.setValue(QStringLiteral("geometry"), saveGeometry());
    settings.setValue(QStringLiteral("windowState"), saveState());
    settings.setValue(QStringLiteral("splitterSizes"),
                      QVariant::fromValue(m_splitter->sizes()));
    settings.setValue(QStringLiteral("autoCompile"), m_autoCompileAction->isChecked());
    settings.setValue(QStringLiteral("engine"), m_engine);
    settings.setValue(QStringLiteral("program"), m_compilerProgram);
}

bool MainWindow::maybeSave()
{
    if (!m_editor->document()->isModified()) {
        return true;
    }

    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("Unsaved changes"),
        tr("The document has unsaved changes. Save before continuing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    if (answer == QMessageBox::Save) {
        return saveDocument();
    }
    return answer == QMessageBox::Discard;
}

bool MainWindow::writeToFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Save failed"),
                             tr("Cannot write %1:\n%2").arg(path, file.errorString()));
        return false;
    }

    file.write(m_editor->toPlainText().toUtf8());
    file.close();

    m_currentFile = QFileInfo(path).absoluteFilePath();
    m_editor->document()->setModified(false);
    updateTitle();
    m_statusLabel->setText(tr("Saved %1").arg(QFileInfo(path).fileName()));
    return true;
}

void MainWindow::updateTitle()
{
    const QString name = m_currentFile.isEmpty()
                             ? tr("Untitled")
                             : QFileInfo(m_currentFile).fileName();
    setWindowTitle(QStringLiteral("%1[*] - LaTeX Live Editor").arg(name));
    setWindowModified(m_editor->document()->isModified());
}

void MainWindow::appendMessage(const QString &message, const QString &color)
{
    m_log->append(QStringLiteral("<div style=\"color:%1;\">%2</div>")
                      .arg(color, message.toHtmlEscaped()));
}
