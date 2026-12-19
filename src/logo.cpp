#include "logo.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

namespace app
{
namespace
{
struct Block { double x, y, w, h, opacity; const char* color; };

// The cue blocks of the mark, in its own 512 x 512 coordinates. The ruler, the blocks and the playhead
// are moved down by kDrop to centre them on the tile.
constexpr double kDrop = 26;
constexpr Block tracks[] = {
    {76, 164, 104, 40, 1, "#22D3EE"}, {196, 164, 60, 40, 1, "#22D3EE"},
    {284, 164, 60, 40, .35, "#22D3EE"}, {356, 164, 80, 40, .35, "#22D3EE"},
    {100, 234, 56, 40, 1, "#3B82F6"}, {172, 234, 92, 40, 1, "#3B82F6"},
    {280, 234, 112, 40, .35, "#3B82F6"},
    {76, 304, 40, 40, 1, "#F97316"}, {132, 304, 88, 40, 1, "#F97316"},
    {236, 304, 56, 40, .35, "#F97316"}, {308, 304, 128, 40, .35, "#F97316"}};
}

void paintLogo(QPainter& p, const QRectF& target)
{
  p.save();
  p.setRenderHint(QPainter::Antialiasing);
  const double s = target.width() / 512.;
  p.translate(target.topLeft());
  p.scale(s, s);

  // The tile and its gradient frame
  QLinearGradient frame(40, 40, 472, 472);
  frame.setColorAt(0., "#22D3EE");
  frame.setColorAt(.5, "#2563EB");
  frame.setColorAt(1., "#F97316");
  p.setBrush(QColor("#0F172A"));
  p.setPen(QPen(QBrush(frame), 12, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
  p.drawRoundedRect(QRectF(40, 40, 432, 432), 96, 96, Qt::AbsoluteSize);

  p.setPen(Qt::NoPen);
  p.translate(0, kDrop);

  // The time ruler: a tick every 60 units
  p.setBrush(QColor("#64748B"));
  for(int i = 0; i < 7; ++i)
    p.drawRoundedRect(QRectF(76 + 60 * i, 124, 4, 14), 2, 2, Qt::AbsoluteSize);

  // The sequence: solid for what has played, dimmed for what is to come
  for(const auto& b : tracks)
  {
    p.setOpacity(b.opacity);
    p.setBrush(QColor(b.color));
    p.drawRoundedRect(QRectF(b.x, b.y, b.w, b.h), 8, 8, Qt::AbsoluteSize);
  }
  p.setOpacity(1);

  // The playhead
  p.setBrush(QColor("#F8FAFC"));
  p.drawRoundedRect(QRectF(251, 150, 6, 210), 3, 3, Qt::AbsoluteSize);
  QPainterPath head;
  head.moveTo(244, 138);
  head.lineTo(264, 138);
  head.lineTo(254, 152);
  head.closeSubpath();
  p.drawPath(head);
  p.restore();
}

QPixmap appIconPixmap(int size)
{
  QPixmap px(size, size);
  px.fill(Qt::transparent);
  QPainter p(&px);
  // The macOS icon grid: the tile keeps a margin of about a tenth of the icon on each side
  const double m = size * 0.098, body = size - 2 * m;
  const double k = body / 432.; // the tile is 432 units of the 512 square
  paintLogo(p, QRectF(m - 40 * k, m - 40 * k, 512 * k, 512 * k));
  return px;
}

QIcon appIcon()
{
  QIcon i;
  for(int s : {16, 32, 48, 64, 128, 256, 512})
    i.addPixmap(appIconPixmap(s));
  return i;
}
}
