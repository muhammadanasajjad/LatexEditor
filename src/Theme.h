#ifndef THEME_H
#define THEME_H

#include <QFont>
#include <QString>

namespace Theme {
inline const QString WindowBackground = QStringLiteral("#18181B");
inline const QString ToolbarBackground = QStringLiteral("#18181B");
inline const QString EditorBackground = QStringLiteral("#1E1E24");
inline const QString CurrentLine = QStringLiteral("#2A2A35");
inline const QString LineNumbers = QStringLiteral("#52525B");
inline const QString Borders = QStringLiteral("#27272A");
inline const QString PrimaryText = QStringLiteral("#E4E4E7");
inline const QString PdfBackdrop = QStringLiteral("#121215");
inline const QString Selection = QStringLiteral("#3B82F6");
inline const QString Commands = QStringLiteral("#60A5FA");
inline const QString Math = QStringLiteral("#34D399");
inline const QString Brackets = QStringLiteral("#FBBF24");
inline const QString Comments = QStringLiteral("#71717A");
inline const QString Arguments = QStringLiteral("#F472B6");
inline const QString ButtonBorder = QStringLiteral("#3F3F46");
inline const QString ButtonHover = QStringLiteral("#3F3F46");
inline const QString Error = QStringLiteral("#FB7185");

QString applicationStyleSheet();
QFont uiFont();
QFont editorFont();
}

#endif
