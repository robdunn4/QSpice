#pragma once

#include <QString>

class QWidget;

// The Autogenerate Symbol dialog: Asked when SPICE model text is pasted
// or a file of it is dropped, as QSpice asks.  Shows the text, and
// answers Yes (make a symbol), No (place the text as a comment), or
// Cancel.  In the symbol editor, only Yes or No: There, No abandons it
// (Robert, 2026-12-13).
//
// No moc.
namespace AutoSymbolDlg {

enum class Answer { Cancel, No, Yes };

// `fileName`: The dropped file's name, or empty for the clipboard.
// `offerEntire`: Whether to offer Include entire file, for a file that
// holds a subcircuit; `entireText` is its answer, false when not offered.
// `excludeComments`: Exclude Comments, as it starts and as it is left
// (unchanged on Cancel).  `symbolEditor`: Yes and No only, No answered as
// Cancel.
Answer ask(QWidget *parent, const QString &text, const QString &fileName,
           bool offerEntire, bool &entireText, bool &excludeComments,
           bool symbolEditor);

} // namespace AutoSymbolDlg
