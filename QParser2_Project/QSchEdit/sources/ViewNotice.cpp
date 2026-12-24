#include "ViewNotice.h"

#include <QLabel>
#include <QTimer>
#include <QWidget>

namespace {

const char *const kNoticeName = "viewNotice";
const char *const kTimerName  = "viewNoticeTimer";

} // namespace

void showViewNotice(QWidget *host, const QString &text) {
  if (host == nullptr || text.isEmpty()) return;

  QLabel *label = host->findChild<QLabel *>(QString::fromLatin1(kNoticeName),
                                            Qt::FindDirectChildrenOnly);
  if (label == nullptr) {
    label = new QLabel(host);
    label->setObjectName(QString::fromLatin1(kNoticeName));
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral(
        "QLabel { background-color: rgba(40, 40, 40, 215); color: white;"
        " border-radius: 6px; padding: 10px 18px; font-weight: bold; }"));

    QTimer *timer = new QTimer(label);
    timer->setObjectName(QString::fromLatin1(kTimerName));
    timer->setSingleShot(true);
    QObject::connect(timer, &QTimer::timeout, label, &QLabel::hide);
  }

  label->setText(text);
  label->adjustSize();
  label->move((host->width() - label->width()) / 2,
              (host->height() - label->height()) / 2);
  label->show();
  label->raise();

  if (QTimer *timer = label->findChild<QTimer *>(
          QString::fromLatin1(kTimerName), Qt::FindDirectChildrenOnly))
    timer->start(kViewNoticeMs);
}
