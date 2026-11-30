#include "CompilerManager.h"

#include "Theme.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>

namespace {
constexpr int kCompileTimeoutMs = 180000;
constexpr int kMaxCopiedFiles = 400;
constexpr qint64 kMaxCopiedFileBytes = 25 * 1024 * 1024;

void appendLine(QString &log, const QString &line)
{
    log.append(line);
    log.append(QLatin1Char('\n'));
}
}

class CompilerWorker : public QObject
{
    Q_OBJECT

public slots:
    void compile(const CompileRequest &request)
    {
        CompileResult result;
        const QDir workDir(request.workDir);
        result.pdfPath = workDir.filePath(QStringLiteral("main.pdf"));

        if (!QDir().mkpath(request.workDir)) {
            result.log = QStringLiteral("Could not create working directory: %1").arg(request.workDir);
            emit outputLine(result.log, true);
            emit compilationFinished(result);
            return;
        }

        QFile::remove(workDir.filePath(QStringLiteral("main.pdf")));
        QFile::remove(workDir.filePath(QStringLiteral("main.aux")));
        QFile::remove(workDir.filePath(QStringLiteral("main.log")));

        QFile source(workDir.filePath(QStringLiteral("main.tex")));
        if (!source.open(QIODevice::WriteOnly | QIODevice::Text)) {
            result.log = QStringLiteral("Could not write source file in %1").arg(request.workDir);
            emit outputLine(result.log, true);
            emit compilationFinished(result);
            return;
        }
        source.write(request.sourceText.toUtf8());
        source.close();

        copySupportingFiles(request.sourcePath, request.workDir);

        const QString program = request.program.isEmpty() ? request.engine : request.program;
        QString log;
        bool succeeded = false;
        int exitCode = -1;

        if (request.engine.compare(QStringLiteral("tectonic"), Qt::CaseInsensitive) == 0) {
            const QStringList arguments {
                QStringLiteral("--keep-logs"),
                QStringLiteral("--synctex"),
                QStringLiteral("--outdir"),
                request.workDir,
                QStringLiteral("main.tex")
            };
            succeeded = runProcess(program, arguments, request.workDir, log, exitCode);

            const QString logFile = workDir.filePath(QStringLiteral("main.log"));
            if (QFile::exists(logFile)) {
                QFile file(logFile);
                if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    const QString compilerLog = QString::fromLocal8Bit(file.readAll());
                    emitTextAsLines(compilerLog, false, log);
                }
            }
        } else {
            const QStringList arguments {
                QStringLiteral("-interaction=nonstopmode"),
                QStringLiteral("-halt-on-error"),
                QStringLiteral("-file-line-error"),
                QStringLiteral("-output-directory=") + request.workDir,
                QStringLiteral("main.tex")
            };
            succeeded = runProcess(program, arguments, request.workDir, log, exitCode);
            if (succeeded) {
                succeeded = runProcess(program, arguments, request.workDir, log, exitCode);
            }
        }

        result.log = log;
        result.exitCode = exitCode;
        result.issues = issuesFromLog(log);
        result.success = succeeded && QFile::exists(result.pdfPath);
        emit compilationFinished(result);
    }

signals:
    void outputLine(const QString &line, bool isError);
    void compilationFinished(const CompileResult &result);

private:
    static void copySupportingFiles(const QString &sourcePath, const QString &workDir)
    {
        if (sourcePath.isEmpty()) {
            return;
        }

        const QFileInfo sourceInfo(sourcePath);
        const QDir sourceDir(sourceInfo.absolutePath());
        if (!sourceDir.exists()) {
            return;
        }

        const QStringList nameFilters {
            QStringLiteral("*.tex"),
            QStringLiteral("*.bib"),
            QStringLiteral("*.cls"),
            QStringLiteral("*.sty"),
            QStringLiteral("*.bst"),
            QStringLiteral("*.eps"),
            QStringLiteral("*.pdf"),
            QStringLiteral("*.png"),
            QStringLiteral("*.jpg"),
            QStringLiteral("*.jpeg"),
            QStringLiteral("*.bmp"),
            QStringLiteral("*.tif"),
            QStringLiteral("*.tiff"),
            QStringLiteral("*.svg"),
            QStringLiteral("*.lua"),
            QStringLiteral("*.mp")
        };

        QDirIterator iterator(sourceDir.absolutePath(), nameFilters,
                              QDir::Files, QDirIterator::Subdirectories);
        int copied = 0;

        while (iterator.hasNext() && copied < kMaxCopiedFiles) {
            const QString filePath = iterator.next();
            const QFileInfo fileInfo(filePath);
            if (fileInfo.absoluteFilePath() == sourceInfo.absoluteFilePath()
                || fileInfo.size() > kMaxCopiedFileBytes) {
                continue;
            }

            const QString relativePath = sourceDir.relativeFilePath(filePath);
            const bool reservedName = relativePath.compare(QStringLiteral("main.tex"), Qt::CaseInsensitive) == 0
                                      || relativePath.compare(QStringLiteral("main.pdf"), Qt::CaseInsensitive) == 0
                                      || relativePath.compare(QStringLiteral("main.aux"), Qt::CaseInsensitive) == 0
                                      || relativePath.compare(QStringLiteral("main.log"), Qt::CaseInsensitive) == 0;
            if (relativePath.startsWith(QStringLiteral("..")) || reservedName) {
                continue;
            }

            const QString targetPath = QDir(workDir).filePath(relativePath);
            QDir().mkpath(QFileInfo(targetPath).absolutePath());
            if (QFile::copy(filePath, targetPath)) {
                ++copied;
            }
        }
    }

    static CompileIssues issuesFromLog(const QString &log)
    {
        CompileIssues issues;
        QSet<QString> seen;

        const QStringList lines = log.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const CompileIssue issue = CompilerManager::parseIssue(line);
            if (issue.line > 0) {
                const QString key = QStringLiteral("%1:%2").arg(issue.line).arg(issue.message);
                if (!seen.contains(key)) {
                    seen.insert(key);
                    issues.append(issue);
                }
            }
        }
        return issues;
    }

    void emitTextAsLines(const QString &text, bool isError, QString &log)
    {
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::KeepEmptyParts);
        for (const QString &line : lines) {
            if (!line.isEmpty()) {
                emit outputLine(line, isError);
                appendLine(log, line);
            }
        }
    }

    bool runProcess(const QString &program, const QStringList &arguments,
                    const QString &workingDirectory, QString &log, int &exitCode)
    {
        QProcess process;
        process.setWorkingDirectory(workingDirectory);

        QByteArray pendingStdout;
        QByteArray pendingStderr;

        auto drain = [this, &process, &pendingStdout, &pendingStderr, &log]() {
            auto read = [this, &log](QByteArray &pending, const QByteArray &chunk, bool isError) {
                pending.append(chunk);
                int newline = pending.indexOf('\n');
                while (newline >= 0) {
                    QString line = QString::fromLocal8Bit(pending.left(newline));
                    pending.remove(0, newline + 1);
                    while (line.endsWith(QLatin1Char('\r'))) {
                        line.chop(1);
                    }
                    emit outputLine(line, isError);
                    appendLine(log, line);
                    newline = pending.indexOf('\n');
                }
            };

            read(pendingStdout, process.readAllStandardOutput(), false);
            read(pendingStderr, process.readAllStandardError(), true);
        };

        process.start(program, arguments);
        if (!process.waitForStarted(10000)) {
            const QString message = QStringLiteral("Failed to start %1: %2")
                                        .arg(program, process.errorString());
            emit outputLine(message, true);
            appendLine(log, message);
            return false;
        }

        QElapsedTimer elapsed;
        elapsed.start();

        while (process.state() != QProcess::NotRunning) {
            process.waitForReadyRead(100);
            drain();
            if (elapsed.hasExpired(kCompileTimeoutMs)) {
                emit outputLine(QStringLiteral("Compilation timed out."), true);
                appendLine(log, QStringLiteral("Compilation timed out."));
                process.kill();
                process.waitForFinished(2000);
                drain();
                break;
            }
        }

        process.waitForFinished(1000);
        drain();

        if (!pendingStdout.isEmpty()) {
            const QString line = QString::fromLocal8Bit(pendingStdout).trimmed();
            if (!line.isEmpty()) {
                emit outputLine(line, false);
                appendLine(log, line);
            }
        }
        if (!pendingStderr.isEmpty()) {
            const QString line = QString::fromLocal8Bit(pendingStderr).trimmed();
            if (!line.isEmpty()) {
                emit outputLine(line, true);
                appendLine(log, line);
            }
        }

        exitCode = process.exitCode();
        return process.exitStatus() == QProcess::NormalExit && exitCode == 0;
    }
};

CompilerManager::CompilerManager(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<CompileIssue>("CompileIssue");
    qRegisterMetaType<CompileIssues>("CompileIssues");
    qRegisterMetaType<CompileResult>("CompileResult");
    qRegisterMetaType<CompileRequest>("CompileRequest");

    m_debounceTimer.setSingleShot(true);
    connect(&m_debounceTimer, &QTimer::timeout, this, &CompilerManager::handleTimeout);

    m_worker = new CompilerWorker;
    m_worker->moveToThread(&m_workerThread);

    connect(&m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(this, &CompilerManager::requestCompile,
            m_worker, &CompilerWorker::compile, Qt::QueuedConnection);
    connect(m_worker, &CompilerWorker::outputLine,
            this, &CompilerManager::outputLine, Qt::QueuedConnection);
    connect(m_worker, &CompilerWorker::compilationFinished,
            this, &CompilerManager::handleFinished, Qt::QueuedConnection);

    m_workerThread.start();
}

CompilerManager::~CompilerManager()
{
    m_debounceTimer.stop();
    m_workerThread.quit();
    m_workerThread.wait();
}

CompileIssue CompilerManager::parseIssue(const QString &line)
{
    static const QRegularExpression fileLine(
        QStringLiteral("^(?:.*[/\\\\])?([^/\\\\]+\\.tex):(\\d+):\\s*(.*)$"));
    const QRegularExpressionMatch fileMatch = fileLine.match(line);
    if (fileMatch.hasMatch()) {
        CompileIssue issue;
        issue.line = fileMatch.captured(2).toInt();
        issue.message = fileMatch.captured(3).trimmed();
        return issue;
    }

    static const QRegularExpression logLine(QStringLiteral("^\\s*l\\.(\\d+)\\s+(.*)$"));
    const QRegularExpressionMatch logMatch = logLine.match(line);
    if (logMatch.hasMatch()) {
        CompileIssue issue;
        issue.line = logMatch.captured(1).toInt();
        issue.message = logMatch.captured(2).trimmed();
        return issue;
    }

    return {};
}

QString CompilerManager::formatLogLine(const QString &line, bool isError)
{
    const CompileIssue issue = parseIssue(line);
    const bool looksLikeError = isError || line.startsWith(QStringLiteral("! "));
    const QString color = looksLikeError ? Theme::Error : Theme::PrimaryText;

    QString prefix;
    if (issue.line > 0) {
        prefix = QStringLiteral("<a href=\"line://%1\" style=\"color:%2;\">[line %1]</a> ")
                     .arg(issue.line)
                     .arg(Theme::Commands);
    } else {
        prefix.clear();
    }

    return QStringLiteral("<div style=\"color:%1;white-space:pre;\">%2%3</div>")
        .arg(color, prefix, line.toHtmlEscaped());
}

void CompilerManager::setEngine(const QString &engine)
{
    m_engine = engine;
}

void CompilerManager::setProgram(const QString &program)
{
    m_program = program;
}

void CompilerManager::setDebounceInterval(int milliseconds)
{
    m_debounceTimer.setInterval(qMax(100, milliseconds));
}

void CompilerManager::scheduleCompile(const QString &sourceText, const QString &sourcePath)
{
    m_pendingSourceText = sourceText;
    m_pendingSourcePath = sourcePath;
    m_debounceTimer.start();
}

void CompilerManager::compileNow(const QString &sourceText, const QString &sourcePath)
{
    m_debounceTimer.stop();
    enqueueCompile(sourceText, sourcePath);
}

bool CompilerManager::isBusy() const
{
    return m_pendingCount > 0;
}

void CompilerManager::handleTimeout()
{
    enqueueCompile(m_pendingSourceText, m_pendingSourcePath);
}

void CompilerManager::handleFinished(const CompileResult &result)
{
    m_pendingCount = qMax(0, m_pendingCount - 1);
    emit compilationFinished(result);
}

void CompilerManager::enqueueCompile(const QString &sourceText, const QString &sourcePath)
{
    CompileRequest request;
    request.sourceText = sourceText;
    request.sourcePath = sourcePath;
    request.workDir = workDirectoryFor(sourcePath);
    request.engine = m_engine;
    request.program = m_program;

    ++m_pendingCount;
    emit compilationStarted();
    emit requestCompile(request);
}

QString CompilerManager::workDirectoryFor(const QString &sourcePath) const
{
    const QString key = sourcePath.isEmpty()
                            ? QStringLiteral("untitled")
                            : QFileInfo(sourcePath).absoluteFilePath();
    const QByteArray hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256)
                                .toHex()
                                .left(16);
    return QDir(QDir::tempPath()).filePath(
        QStringLiteral("latex-live-%1").arg(QString::fromLatin1(hash)));
}

#include "CompilerManager.moc"
