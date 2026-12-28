#pragma once

#include <QPainter>
#include <QMouseEvent>
#include <QVariantAnimation>
#include <cmath>

namespace Noctwade {
// An overlay, not a blocking splash: normal startup continues underneath it.
class LaunchVeil final : public QWidget {
public:
    explicit LaunchVeil(QWidget *owner) : QWidget(owner) {
        setGeometry(owner->rect());
        owner->installEventFilter(this);
        setAttribute(Qt::WA_NoSystemBackground);
        motion.setDuration(790);
        motion.setStartValue(0.); motion.setEndValue(1.);
        connect(&motion,&QVariantAnimation::valueChanged,this,[this](QVariant value) {
            phase=value.toDouble();
            if (phase>=revealStart) update(); else update(rect().center().x()-207,rect().center().y()-132,414,264);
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
        if (phase < revealStart) {
            p.fillRect(rect(),palette().base());
            p.translate(width()/2.,height()/2.);
            drawMoon(p,phase/revealStart*.73);
            return;
        }
        // A single dissolve keeps the moon readable and avoids allocating
        // thousands of tiles on the first frame of the reveal.
        const qreal t=(phase-revealStart)/(1.-revealStart);
        const qreal fade=t*t*(3.-2.*t);
        p.setOpacity(1.-fade);
        p.fillRect(rect(),palette().base());
        p.translate(width()/2.,height()/2.-8.*fade);
        drawMoon(p,.73,1.-fade);
    }
private:
    static constexpr double revealStart=.60;
    void drawMoon(QPainter &p,double phase, double opacity=1.) {
        p.setRenderHint(QPainter::Antialiasing);
        const auto fade=[](double t){t=qBound(0.,t,1.);return t*t*(3-2*t);};
        const double rise=1.-std::pow(1.-qMin(1.,phase/.59),3.);
        const QColor accent=palette().link().color();
        auto glow=accent;glow.setAlpha(63);QRadialGradient halo(0,-29,97);
        halo.setColorAt(0,glow);glow.setAlpha(0);halo.setColorAt(1,glow);
        p.setOpacity(rise*opacity);p.fillRect(QRect(-100,-127,200,200),halo);
        p.save();p.setClipRect(QRect(-60,-100,120,100));
        QLinearGradient moon(0,-75,0,0);moon.setColorAt(0,accent.lighter(138));moon.setColorAt(1,accent);
        p.setBrush(moon);p.setPen(Qt::NoPen);p.drawEllipse(QPointF(0,43-70*rise),44,44);p.restore();
        p.setBrush(Qt::NoBrush);p.setPen(QPen(accent,1.6,Qt::SolidLine,Qt::RoundCap));
        for(int i=0;i<7;++i){
            const double n=fade((phase-.045*i)/.35),dx=std::sin(phase*9+i*3)*i*1.25;
            const double len=i ? (36-4*i)*n : 107*n;
            p.setOpacity(opacity*n*(1.-i*.12));p.drawLine(QPointF(dx-len,i*4+2),QPointF(dx+len,i*4+2));
        }
        auto f=font(); f.setPixelSize(21);f.setWeight(QFont::DemiBold);f.setLetterSpacing(QFont::AbsoluteSpacing,5);
        p.setFont(f);p.setPen(palette().text().color());
        const double letters=fade((phase-.12)/.35);p.setOpacity(letters*opacity);
        p.drawText(QRectF(-189,46+9*(1-letters),383,36),Qt::AlignCenter,QStringLiteral("NOCTWADE PC"));
    }
    QVariantAnimation motion;
    double phase=0;
};
}
