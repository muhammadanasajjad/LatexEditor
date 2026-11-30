#include "Theme.h"

#include <QStringList>

QString Theme::applicationStyleSheet()
{
    QString style = QStringLiteral(R"(
QWidget { background: @window@; color: @text@; font-family: "Inter", "Segoe UI", sans-serif; font-size: 13px; }
QMainWindow::separator { background: @window@; border: 0px; }
QToolBar { background: @toolbar@; border-bottom: 1px solid @border@; spacing: 4px; padding: 4px; }
QToolButton, QPushButton { background: @button@; color: @text@; border: 1px solid @buttonBorder@; border-radius: 4px; padding: 4px 8px; }
QToolButton:hover, QPushButton:hover { background: @buttonHover@; }
QToolButton:checked, QPushButton:checked { background: @buttonHover@; border-color: @commands@; }
QToolButton:disabled, QPushButton:disabled { color: @lineNumbers@; background: @button@; border-color: @border@; }
QSplitter::handle { background: @handle@; width: 3px; }
QSplitter::handle:hover { background: @commands@; }
QPlainTextEdit { background: @editor@; color: @text@; border: 0px; selection-background-color: @selection@; selection-color: #FFFFFF; }
QTextBrowser { background: @window@; color: @text@; border: 1px solid @border@; selection-background-color: @selection@; selection-color: #FFFFFF; }
QDockWidget { background: @window@; color: @text@; border: 1px solid @border@; }
QDockWidget::title { background: @toolbar@; color: @text@; border-bottom: 1px solid @border@; padding: 4px 8px; }
QMenuBar, QMenu { background: @window@; color: @text@; border: 1px solid @border@; }
QMenuBar::item:selected, QMenu::item:selected { background: @buttonHover@; color: @text@; }
QStatusBar { background: @window@; color: @text@; border-top: 1px solid @border@; }
QScrollBar:vertical { background: @window@; width: 12px; margin: 0px; }
QScrollBar::handle:vertical { background: @buttonBorder@; border-radius: 6px; min-height: 24px; }
QScrollBar::handle:vertical:hover { background: @commands@; }
QScrollBar:horizontal { background: @window@; height: 12px; margin: 0px; }
QScrollBar::handle:horizontal { background: @buttonBorder@; border-radius: 6px; min-width: 24px; }
QScrollBar::handle:horizontal:hover { background: @commands@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0px; height: 0px; }
QToolTip { background: @button@; color: @text@; border: 1px solid @buttonBorder@; }
)");

    style.replace(QStringLiteral("@window@"), WindowBackground);
    style.replace(QStringLiteral("@toolbar@"), ToolbarBackground);
    style.replace(QStringLiteral("@editor@"), EditorBackground);
    style.replace(QStringLiteral("@border@"), Borders);
    style.replace(QStringLiteral("@text@"), PrimaryText);
    style.replace(QStringLiteral("@lineNumbers@"), LineNumbers);
    style.replace(QStringLiteral("@selection@"), Selection);
    style.replace(QStringLiteral("@commands@"), Commands);
    style.replace(QStringLiteral("@button@"), Borders);
    style.replace(QStringLiteral("@buttonBorder@"), ButtonBorder);
    style.replace(QStringLiteral("@buttonHover@"), ButtonHover);
    style.replace(QStringLiteral("@handle@"), Borders);
    return style;
}

QFont Theme::uiFont()
{
    QFont font;
    font.setFamilies(QStringList { QStringLiteral("Inter"), QStringLiteral("Segoe UI"), QStringLiteral("sans-serif") });
    font.setPointSize(13);
    return font;
}

QFont Theme::editorFont()
{
    QFont font;
    font.setFamilies(QStringList { QStringLiteral("JetBrains Mono"), QStringLiteral("Fira Code"), QStringLiteral("monospace") });
    font.setPointSize(14);
    font.setStyleHint(QFont::Monospace);
    return font;
}
