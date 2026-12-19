#pragma once
#include <QIcon>
#include <QPixmap>
#include <QRectF>

class QPainter;

namespace app
{
//! The Qlock mark (resources/qlock.svg), painted into `target` as its 512 x 512 square.
//! A sequence of cue blocks on three tracks along a time ruler, the played ones solid and the ones to come dimmed,
//! with the playhead crossing them, on a dark rounded tile framed in the Krumb gradient.
void paintLogo(QPainter& p, const QRectF& target);
//! The application icon: the mark on the macOS icon grid, `size` pixels square.
QPixmap appIconPixmap(int size);
QIcon appIcon();
}
