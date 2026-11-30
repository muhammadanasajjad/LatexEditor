#include "LatexEditor.h"

#include "LatexHighlighter.h"
#include "Theme.h"

#include <QAbstractTextDocumentLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QResizeEvent>

namespace {
class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(LatexEditor *editor)
        : QWidget(editor), m_editor(editor)
    {
    }

    QSize sizeHint() const override
    {
        return QSize(m_editor->lineNumberAreaWidth(), 0);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        m_editor->lineNumberAreaPaintEvent(event);
    }

private:
    LatexEditor *m_editor;
};
}

LatexEditor::LatexEditor(QWidget *parent)
    : QPlainTextEdit(parent),
      m_lineNumberArea(new LineNumberArea(this)),
      m_highlighter(new LatexHighlighter(document()))
{
    setFont(Theme::editorFont());
    setTabChangesFocus(false);
    setUndoRedoEnabled(true);

    connect(this, &QPlainTextEdit::blockCountChanged,
            this, &LatexEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest,
            this, &LatexEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged,
            this, &LatexEditor::highlightCurrentLine);

    updateLineNumberAreaWidth(0);
    highlightCurrentLine();
}

int LatexEditor::lineNumberAreaWidth() const
{
    int digits = 1;
    int maximum = qMax(1, blockCount());
    while (maximum >= 10) {
        maximum /= 10;
        ++digits;
    }
    return 12 + fontMetrics().horizontalAdvance(QLatin1Char('0')) * digits;
}

void LatexEditor::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), QColor(Theme::EditorBackground));

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(block.contains(textCursor().position())
                           ? QColor(Theme::PrimaryText)
                           : QColor(Theme::LineNumbers));
            painter.drawText(0, top, m_lineNumberArea->width() - 6,
                             fontMetrics().height(), Qt::AlignRight,
                             QString::number(blockNumber + 1));
        }

        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void LatexEditor::gotoLine(int line, int column)
{
    if (line < 1) {
        line = 1;
    }
    if (line > blockCount()) {
        line = blockCount();
    }

    QTextCursor cursor(document()->findBlockByLineNumber(line - 1));
    cursor.movePosition(QTextCursor::StartOfBlock);
    if (column > 1) {
        cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, column - 1);
    }
    setTextCursor(cursor);
    centerCursor();
    setFocus();
}

void LatexEditor::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect contents = contentsRect();
    m_lineNumberArea->setGeometry(QRect(contents.left(), contents.top(),
                                        lineNumberAreaWidth(), contents.height()));
}

void LatexEditor::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            cursor.removeSelectedText();
        }

        const QString line = cursor.block().text();
        const int caretColumn = cursor.position() - cursor.block().position();
        QString indentation;
        for (int i = 0; i < line.size()
             && (line.at(i) == QLatin1Char(' ') || line.at(i) == QLatin1Char('\t')); ++i) {
            indentation.append(line.at(i));
        }

        const QString trimmed = line.trimmed();
        if (trimmed.endsWith(QLatin1Char('{')) || trimmed.startsWith(QStringLiteral("\\begin{"))) {
            indentation += QStringLiteral("    ");
        }
        if (trimmed.startsWith(QStringLiteral("\\end{"))
            && caretColumn == line.size()
            && indentation.endsWith(QStringLiteral("    "))) {
            indentation.chop(4);
        }

        cursor.insertText(QStringLiteral("\n") + indentation);
        setTextCursor(cursor);
        return;
    }

    if (event->key() == Qt::Key_Tab && !event->modifiers()) {
        insertPlainText(QStringLiteral("    "));
        return;
    }

    if (event->key() == Qt::Key_Backtab) {
        QTextCursor cursor = textCursor();
        const int position = cursor.position();
        const QTextBlock block = cursor.block();
        const int blockStart = block.position();
        int removed = 0;
        while (removed < 4 && position - removed > blockStart
               && block.text().at(position - removed - blockStart - 1) == QLatin1Char(' ')) {
            ++removed;
        }
        for (int i = 0; i < removed; ++i) {
            cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor);
        }
        cursor.removeSelectedText();
        setTextCursor(cursor);
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

void LatexEditor::updateLineNumberAreaWidth(int)
{
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void LatexEditor::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy != 0) {
        m_lineNumberArea->scroll(0, dy);
    } else {
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    }
    if (rect.contains(viewport()->rect())) {
        updateLineNumberAreaWidth(0);
    }
}

void LatexEditor::highlightCurrentLine()
{
    QList<QTextEdit::ExtraSelection> selections;

    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(QColor(Theme::CurrentLine));
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        selections.append(selection);
    }

    setExtraSelections(selections);
}
