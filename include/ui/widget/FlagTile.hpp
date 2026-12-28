#pragma once

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

namespace Noctwade {
QString nodeFlag(const QString &title, const QString &tested);
// Regional indicator pair -> grid position. The compiled atlas is shared, no per-row SVG or network access.
inline void paintFlagTile(QPainter &p, QRectF tile, const QString &flag, const QPalette &pal) {
    const qreal radius = tile.width() * .21;
    static const QImage atlas(QStringLiteral(":/noctwade/flags.png"));
    const int size=atlas.width()/26;
    QRect source;
    if (flag.size()==4 && size>0) {
        const int row=int(QChar::surrogateToUcs4(flag[0],flag[1]))-0x1f1e6;
        const int col=int(QChar::surrogateToUcs4(flag[2],flag[3]))-0x1f1e6;
        if (row>=0 && col>=0 && row<26 && col<26) source=QRect(col*size,row*size,size,size);
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto alpha=[](QColor c,int a){c.setAlpha(a);return c;};
    QPainterPath frame;
    frame.addRoundedRect(tile,radius,radius);
    p.fillPath(frame.translated(0,1.5),QColor(0,0,0,28));
    p.save();
    p.setClipPath(frame,Qt::IntersectClip);
    if (!source.isEmpty() && qAlpha(atlas.pixel(source.center()))) {
        p.drawImage(tile,atlas,source);
        QLinearGradient sheen(tile.topLeft(),tile.bottomRight());
        sheen.setColorAt(0,QColor(255,255,255,45)); sheen.setColorAt(.47,Qt::transparent);
        sheen.setColorAt(1,QColor(0,0,0,42));
        p.fillRect(tile,sheen);
    } else {
        p.fillRect(tile,alpha(pal.link().color(),26));
        p.setPen(QPen(pal.link().color(),1.25));p.setBrush(Qt::NoBrush);
        const qreal r=tile.width()*.29;
        const auto c=tile.center();
        p.drawEllipse(c,r,r); p.drawEllipse(c,r*.45,r);
        p.drawLine(c-QPointF(r,0),c+QPointF(r,0));
    }
    p.restore();
    p.setPen(QPen(alpha(pal.text().color(),48),1));p.setBrush(Qt::NoBrush);p.drawPath(frame);
    p.restore();
}
}
