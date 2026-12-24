#pragma once

#include <QPainter>
#include <QMouseEvent>
#include <QVariantAnimation>
#include <cmath>
#include <QPixmap>
#include <QVector>

namespace Noctwade {
// An overlay, not a blocking splash: normal startup continues underneath it.
class LaunchVeil final : public QWidget {
public:
    explicit LaunchVeil(QWidget *owner) : QWidget(owner) {
        setGeometry(owner->rect());
        owner->installEventFilter(this);
        setAttribute(Qt::WA_NoSystemBackground);
        motion.setDuration(1260);
        motion.setStartValue(0.); motion.setEndValue(1.);
        connect(&motion,&QVariantAnimation::valueChanged,this,[this](QVariant value) {
            phase=value.toDouble();
            if (phase>=burstStart) update(); else update(rect().center().x()-207,rect().center().y()-132,414,264);
        });
        connect(&motion,&QVariantAnimation::finished,this,&QObject::deleteLater);
        show();raise();motion.start();
    }
protected:
    bool eventFilter(QObject *obj,QEvent *event) override {
        if(obj==parentWidget() && event->type()==QEvent::Resize) setGeometry(parentWidget()->rect());
        if(obj==parentWidget() && event->type()==QEvent::Hide) deleteLater();
        return false;
    }
    void mousePressEvent(QMouseEvent *e) override { e->accept();deleteLater(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (phase < burstStart) {
            p.fillRect(rect(),palette().base());
            p.translate(width()/2.,height()/2.);
            drawMoon(p,phase/burstStart*.73);
            return;
        }
        if (cachedSize!=size()) prepareBurst();
        const double t=(phase-burstStart)/(1.-burstStart);
        // Opaque squares uncover the actual window through the gaps, not a crossfade.
        for (const auto &tile: tiles) {
            const double u=qBound(0.,(t-tile.delay)/(1.-tile.delay),1.);
            const int side=qRound(tile.box.width()*(1.-u*u));
            if (!side) continue;
            const auto travel=tile.velocity*(u*(.65+.35*u));
            QRect dst(tile.box.topLeft()+travel.toPoint(),QSize(side,side));
            dst.translate((tile.box.width()-side)/2,(tile.box.height()-side)/2);
            if (!rect().intersects(dst)) continue;
            if (tile.art) p.drawPixmap(dst,stamp,tile.box.translated(-stampOrigin));
            else p.fillRect(dst,palette().base());
        }
    }
private:
    static constexpr double burstStart=.56;
    struct Tile { QRect box; QPointF velocity; double delay; bool art; };
    QSize cachedSize;
    QPixmap stamp;
    QPoint stampOrigin;
    QVector<Tile> tiles;
    void prepareBurst() {
        cachedSize=size();tiles.clear();
        // Cache only the central artwork. Blank areas break into larger blocks.
        const int unit=qMax(6,qCeil(qMax(width(),height())/220.));
        const QPoint center(width()/2,height()/2);
        const int radius=((150+2*unit-1)/(2*unit))*2*unit;
        stampOrigin=center-QPoint(radius,radius);
        stamp=QPixmap(2*radius,2*radius);stamp.fill(palette().base().color());
        {QPainter art(&stamp);art.translate(radius,radius);drawMoon(art,.73);}
        const double reach=std::hypot(width(),height())*.5;
        quint32 seed=17;
        auto random=[&] {seed=1664525u*seed+1013904223u;return (seed>>8)/16777216.;};
        for(int pass=0;pass<2;++pass) {
            const bool art=pass==1;
            const int step=art ? unit : unit*2;
            const int rx=art ? radius : (center.x()/step+1)*step;
            const int ry=art ? radius : (center.y()/step+1)*step;
            for(int y=-ry;y<ry;y+=step) for(int x=-rx;x<rx;x+=step) {
                if (!art && x>=-radius && x<radius && y>=-radius && y<radius) continue;
                const QPointF d(x+step*.5,y+step*.5);
                const double r=std::hypot(d.x(),d.y());
                const double delay=.29*qMin(1.,r/reach)+.19*random();
                const double angle=std::atan2(d.y(),d.x())+(random()-.5)*.64;
                const double speed=(art ? 115. : 70.)+random()*183.;
                tiles.push_back({QRect(center+QPoint(x,y),QSize(step,step)),QPointF(std::cos(angle),std::sin(angle))*speed,delay,art});
            }
        }
    }
    void drawMoon(QPainter &p,double phase) {
        p.setRenderHint(QPainter::Antialiasing);
        const auto fade=[](double t){t=qBound(0.,t,1.);return t*t*(3-2*t);};
        const double rise=1.-std::pow(1.-qMin(1.,phase/.59),3.);
        const QColor accent=palette().link().color();
        auto glow=accent;glow.setAlpha(63);QRadialGradient halo(0,-29,97);
        halo.setColorAt(0,glow);glow.setAlpha(0);halo.setColorAt(1,glow);
        p.setOpacity(rise);p.fillRect(QRect(-100,-127,200,200),halo);
        p.save();p.setClipRect(QRect(-60,-100,120,100));
        QLinearGradient moon(0,-75,0,0);moon.setColorAt(0,accent.lighter(138));moon.setColorAt(1,accent);
        p.setBrush(moon);p.setPen(Qt::NoPen);p.drawEllipse(QPointF(0,43-70*rise),44,44);p.restore();
        p.setBrush(Qt::NoBrush);p.setPen(QPen(accent,1.6,Qt::SolidLine,Qt::RoundCap));
        for(int i=0;i<7;++i){
            const double n=fade((phase-.045*i)/.35),dx=std::sin(phase*9+i*3)*i*1.25;
            const double len=i ? (36-4*i)*n : 107*n;
            p.setOpacity(n*(1.-i*.12));p.drawLine(QPointF(dx-len,i*4+2),QPointF(dx+len,i*4+2));
        }
        auto f=font(); f.setPixelSize(21);f.setWeight(QFont::DemiBold);f.setLetterSpacing(QFont::AbsoluteSpacing,5);
        p.setFont(f);p.setPen(palette().text().color());
        const double letters=fade((phase-.12)/.35);p.setOpacity(letters);
        p.drawText(QRectF(-189,46+9*(1-letters),383,36),Qt::AlignCenter,QStringLiteral("NOCTWADE PC"));
    }
    QVariantAnimation motion;
    double phase=0;
};
}
