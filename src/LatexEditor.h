#ifndef LATEXEDITOR_H
#define LATEXEDITOR_H

#include <QPlainTextEdit>

class LatexHighlighter;

class LatexEditor : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit LatexEditor(QWidget *parent = nullptr);

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);
    void gotoLine(int line, int column = 1);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void updateLineNumberAreaWidth(int newBlockCount);
    void updateLineNumberArea(const QRect &rect, int dy);
    void highlightCurrentLine();

private:
    QWidget *m_lineNumberArea;
    LatexHighlighter *m_highlighter;
};

#endif
