#ifndef LATEXHIGHLIGHTER_H
#define LATEXHIGHLIGHTER_H

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QHash>
#include <QPair>
#include <QVector>

class QTextDocument;

class LatexHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    explicit LatexHighlighter(QTextDocument *parent = nullptr);

    static bool isMathEnvironment(const QString &name);

protected:
    void highlightBlock(const QString &text) override;

private:
    struct EnvironmentToken
    {
        int length = 0;
        QString name;
        bool isBegin = false;
    };

    void rebuildBracePairs();

    QTextCharFormat m_commandFormat;
    QTextCharFormat m_environmentFormat;
    QTextCharFormat m_mathFormat;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_braceFormat;
    QTextCharFormat m_unmatchedBraceFormat;
    QTextCharFormat m_argumentFormat;

    QHash<int, int> m_bracePairs;
    QHash<int, QVector<QPair<int, int>>> m_argumentRanges;
    int m_braceRevision = -1;
};

#endif
