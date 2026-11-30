#ifndef COMPILERMANAGER_H
#define COMPILERMANAGER_H

#include <QList>
#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>

struct CompileIssue
{
    int line = 0;
    QString message;
};

using CompileIssues = QList<CompileIssue>;

struct CompileResult
{
    bool success = false;
    int exitCode = -1;
    QString pdfPath;
    QString log;
    CompileIssues issues;
};

struct CompileRequest
{
    QString sourceText;
    QString sourcePath;
    QString workDir;
    QString engine;
    QString program;
};

Q_DECLARE_METATYPE(CompileIssue)
Q_DECLARE_METATYPE(CompileIssues)
Q_DECLARE_METATYPE(CompileResult)
Q_DECLARE_METATYPE(CompileRequest)

class CompilerWorker;

class CompilerManager : public QObject
{
    Q_OBJECT

public:
    explicit CompilerManager(QObject *parent = nullptr);
    ~CompilerManager() override;

    static QString formatLogLine(const QString &line, bool isError);
    static CompileIssue parseIssue(const QString &line);

    void setEngine(const QString &engine);
    void setProgram(const QString &program);
    void setDebounceInterval(int milliseconds);

    void scheduleCompile(const QString &sourceText, const QString &sourcePath);
    void compileNow(const QString &sourceText, const QString &sourcePath);
    bool isBusy() const;

signals:
    void compilationStarted();
    void compilationFinished(const CompileResult &result);
    void outputLine(const QString &line, bool isError);
    void requestCompile(const CompileRequest &request);

private slots:
    void handleTimeout();
    void handleFinished(const CompileResult &result);

private:
    void enqueueCompile(const QString &sourceText, const QString &sourcePath);
    QString workDirectoryFor(const QString &sourcePath) const;

    QTimer m_debounceTimer;
    QThread m_workerThread;
    CompilerWorker *m_worker = nullptr;
    QString m_engine = QStringLiteral("pdflatex");
    QString m_program;
    QString m_pendingSourceText;
    QString m_pendingSourcePath;
    int m_pendingCount = 0;
};

#endif
