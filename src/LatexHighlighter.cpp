#include "LatexHighlighter.h"

#include "Theme.h"

#include <QRegularExpression>
#include <QStack>
#include <QSet>

namespace {
constexpr int InlineMathState = 1;
constexpr int DisplayMathState = 2;
constexpr int MathEnvironmentShift = 2;
constexpr int MathEnvironmentMask = 0x3FFFFFFF;
}

LatexHighlighter::LatexHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent)
{
    m_commandFormat.setForeground(QColor(Theme::Commands));
    m_commandFormat.setFontWeight(QFont::Bold);

    m_environmentFormat.setForeground(QColor(Theme::Commands));
    m_environmentFormat.setFontWeight(QFont::Bold);

    m_mathFormat.setForeground(QColor(Theme::Math));
    m_mathFormat.setFontWeight(QFont::Normal);

    m_commentFormat.setForeground(QColor(Theme::Comments));
    m_commentFormat.setFontItalic(true);

    m_braceFormat.setForeground(QColor(Theme::Brackets));
    m_braceFormat.setFontWeight(QFont::Bold);

    m_unmatchedBraceFormat.setForeground(QColor(Theme::Error));
    m_unmatchedBraceFormat.setFontWeight(QFont::Bold);
    m_unmatchedBraceFormat.setUnderlineStyle(QTextCharFormat::WaveUnderline);

    m_argumentFormat.setForeground(QColor(Theme::Arguments));
    m_argumentFormat.setFontWeight(QFont::Normal);
}

bool LatexHighlighter::isMathEnvironment(const QString &name)
{
    static const QSet<QString> mathEnvironments = {
        QStringLiteral("math"),
        QStringLiteral("displaymath"),
        QStringLiteral("equation"),
        QStringLiteral("equation*"),
        QStringLiteral("eqnarray"),
        QStringLiteral("eqnarray*"),
        QStringLiteral("align"),
        QStringLiteral("align*"),
        QStringLiteral("alignat"),
        QStringLiteral("alignat*"),
        QStringLiteral("flalign"),
        QStringLiteral("flalign*"),
        QStringLiteral("gather"),
        QStringLiteral("gather*"),
        QStringLiteral("multline"),
        QStringLiteral("multline*")
    };
    return mathEnvironments.contains(name);
}

void LatexHighlighter::rebuildBracePairs()
{
    m_bracePairs.clear();
    m_argumentRanges.clear();

    QVector<QPair<int, int>> blockRanges;
    for (QTextBlock block = document()->firstBlock(); block.isValid(); block = block.next()) {
        blockRanges.append(qMakePair(block.position(), block.text().size()));
    }

    auto registerArgumentRange = [this, &blockRanges](int start, int end) {
        if (start > end) {
            return;
        }
        for (const QPair<int, int> &blockRange : blockRanges) {
            const int blockStart = blockRange.first;
            const int blockSize = blockRange.second;
            if (blockSize <= 0) {
                continue;
            }
            const int blockEnd = blockStart + blockSize - 1;
            const int rangeStart = qMax(start, blockStart);
            const int rangeEnd = qMin(end, blockEnd);
            if (rangeStart <= rangeEnd) {
                m_argumentRanges[blockStart].append(
                    qMakePair(rangeStart - blockStart, rangeEnd - rangeStart + 1));
            }
        }
    };

    QStack<int> stack;
    QTextBlock block = document()->firstBlock();

    while (block.isValid()) {
        const QString text = block.text();
        for (int i = 0; i < text.size(); ++i) {
            const QChar ch = text.at(i);
            bool escaped = false;
            for (int j = i - 1; j >= 0 && text.at(j) == QLatin1Char('\\'); --j) {
                escaped = !escaped;
            }

            if (ch == QLatin1Char('%') && !escaped) {
                break;
            }

            if ((ch == QLatin1Char('{') || ch == QLatin1Char('}')) && !escaped) {
                const int position = block.position() + i;
                if (ch == QLatin1Char('{')) {
                    stack.push(position);
                } else if (!stack.isEmpty()) {
                    const int opening = stack.pop();
                    m_bracePairs.insert(opening, position);
                    m_bracePairs.insert(position, opening);
                    registerArgumentRange(opening + 1, position - 1);
                }
            }
        }
        block = block.next();
    }

    m_braceRevision = document()->revision();
}

void LatexHighlighter::highlightBlock(const QString &text)
{
    if (m_braceRevision != document()->revision()) {
        rebuildBracePairs();
    }

    for (const QPair<int, int> &range : m_argumentRanges.value(currentBlock().position())) {
        setFormat(range.first, range.second, m_argumentFormat);
    }

    int state = previousBlockState();
    if (state < 0) {
        state = 0;
    }

    bool inlineMath = (state & InlineMathState) != 0;
    bool displayMath = (state & DisplayMathState) != 0;
    int environmentDepth = (state >> MathEnvironmentShift) & MathEnvironmentMask;

    auto isEscaped = [&text](int index) {
        bool escaped = false;
        for (int j = index - 1; j >= 0 && text.at(j) == QLatin1Char('\\'); --j) {
            escaped = !escaped;
        }
        return escaped;
    };

    int commentStart = -1;
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) == QLatin1Char('%') && !isEscaped(i)) {
            commentStart = i;
            break;
        }
    }
    const int codeEnd = commentStart < 0 ? text.size() : commentStart;
    const QString code = text.left(codeEnd);

    static const QRegularExpression environmentPattern(
        QStringLiteral("\\\\(begin|end)\\s*\\{([^{}]*)\\}"));
    static const QRegularExpression commandPattern(QStringLiteral("\\\\(?:[A-Za-z@]+|.)"));

    QHash<int, EnvironmentToken> environmentTokens;
    QRegularExpressionMatchIterator environmentMatches = environmentPattern.globalMatch(code);
    while (environmentMatches.hasNext()) {
        const QRegularExpressionMatch match = environmentMatches.next();
        EnvironmentToken token;
        token.length = match.capturedLength();
        token.name = match.captured(2);
        token.isBegin = match.captured(1) == QStringLiteral("begin");
        environmentTokens.insert(match.capturedStart(), token);
    }

    auto mathActive = [&inlineMath, &displayMath, &environmentDepth]() {
        return inlineMath || displayMath || environmentDepth > 0;
    };

    auto updateMathRange = [this, &mathActive](int start, int end, bool wasActive, int &mathStart) {
        const bool nowActive = mathActive();
        if (wasActive && !nowActive && mathStart >= 0) {
            setFormat(mathStart, end - mathStart, m_mathFormat);
            mathStart = -1;
        } else if (!wasActive && nowActive && mathStart < 0) {
            mathStart = start;
        }
    };

    int mathStart = mathActive() ? 0 : -1;
    int i = 0;

    while (i < codeEnd) {
        if (environmentTokens.contains(i)) {
            const EnvironmentToken token = environmentTokens.value(i);
            const bool wasActive = mathActive();
            if (isMathEnvironment(token.name)) {
                if (token.isBegin) {
                    ++environmentDepth;
                } else if (environmentDepth > 0) {
                    --environmentDepth;
                }
            }
            updateMathRange(i, i + token.length, wasActive, mathStart);
            setFormat(i, token.length, m_environmentFormat);
            i += token.length;
            continue;
        }

        const QRegularExpressionMatch commandMatch = commandPattern.match(text, i);
        if (commandMatch.hasMatch() && commandMatch.capturedStart() == i) {
            const int length = commandMatch.capturedLength();
            setFormat(i, length, m_commandFormat);
            i += length;
            continue;
        }

        if (!isEscaped(i)) {
            const QString pair = text.mid(i, 2);
            int delimiterLength = 0;
            const bool wasActive = mathActive();

            if (pair == QStringLiteral("\\[")) {
                displayMath = true;
                delimiterLength = 2;
            } else if (pair == QStringLiteral("\\]")) {
                displayMath = false;
                delimiterLength = 2;
            } else if (pair == QStringLiteral("\\(")) {
                inlineMath = true;
                delimiterLength = 2;
            } else if (pair == QStringLiteral("\\)")) {
                inlineMath = false;
                delimiterLength = 2;
            } else if (text.at(i) == QLatin1Char('$') && !displayMath) {
                inlineMath = !inlineMath;
                delimiterLength = 1;
            }

            if (delimiterLength > 0) {
                updateMathRange(i, i + delimiterLength, wasActive, mathStart);
                setFormat(i, delimiterLength, m_mathFormat);
                i += delimiterLength;
                continue;
            }

            if (text.at(i) == QLatin1Char('{') || text.at(i) == QLatin1Char('}')) {
                const int position = currentBlock().position() + i;
                if (m_bracePairs.contains(position)) {
                    setFormat(i, 1, m_braceFormat);
                } else {
                    setFormat(i, 1, m_unmatchedBraceFormat);
                }
                ++i;
                continue;
            }
        }

        ++i;
    }

    if (mathStart >= 0 && mathStart < codeEnd) {
        setFormat(mathStart, codeEnd - mathStart, m_mathFormat);
    }

    if (commentStart >= 0) {
        setFormat(commentStart, text.size() - commentStart, m_commentFormat);
    }

    const int newState = (inlineMath ? InlineMathState : 0)
                         | (displayMath ? DisplayMathState : 0)
                         | ((environmentDepth & MathEnvironmentMask) << MathEnvironmentShift);
    setCurrentBlockState(newState);
}
