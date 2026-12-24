#pragma once

class QWidget;

namespace SchClpbrd {
struct ClipContent;
}

// DEBUG builds only: Debug > Inspect Clipboard..., and the dialog a failed
// paste shows in place of the Release one (see MainWin::onPaste()).
//
// Shows what Paste made of the clipboard (`content`, from
// SchClpbrd::readClipboard()), the whole clipboard text with the failing
// line highlighted, the clipboard's owner, and every format on it with
// its size: Qt's (an image as a PNG, since Qt gives an image no bytes),
// then Windows' own (CF_DIB, CF_ENHMETAFILE, registered formats...),
// which Qt does not list.
//
// The formats' bytes are taken when the dialog opens, so Save All writes
// what was inspected even if the clipboard changes meanwhile:
//
//   Save All...    asks for a folder (typed, made if new, or browsed
//                  to) and writes each format's exact bytes
//                  to a file of its own (an enhanced metafile as .emf, the
//                  image as .png), plus details.txt; a format with no
//                  bytes (a GDI handle) is only listed
//   Copy Details   the owner, formats, and Paste's verdict as text -- NOT
//                  the clipboard's contents, which it replaces
//
// Modal, resizable.  No Q_OBJECT -- lambdas only -- so no moc.
namespace ClipInspectDlg {

void show(QWidget *parent, const SchClpbrd::ClipContent &content);

} // namespace ClipInspectDlg
