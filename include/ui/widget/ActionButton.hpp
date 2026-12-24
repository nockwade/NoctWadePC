#pragma once

#include <QElapsedTimer>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
// Keep the native button's hit area, shortcuts, accessible text, focus, and tooltips.
class ActionButton : public QToolButton {
public:
    explicit ActionButton(QWidget *parent) : QToolButton(parent) {
        glow.setEasingCurve(QEasingCurve::OutCubic);
        connect(&glow,&QVariantAnimation::valueChanged,this,[this](QVariant v){light=v.toReal();update();});
        connect(this,&QToolButton::pressed,this,[this]{setLight(1.7,75);});
        connect(this,&QToolButton::released,this,[this]{setLight(underMouse()?1:0,175);});
    }
protected:
    void enterEvent(QEnterEvent *e) override { QToolButton::enterEvent(e); setLight(1,135); }
    void leaveEvent(QEvent *e) override { QToolButton::leaveEvent(e); setLight(0,200); }
    void paintEvent(QPaintEvent *e) override {
        QToolButton::paintEvent(e);
        if (light<=0 || !isEnabled()) return;
        QPainter p(this);
        auto c=palette().link().color(); c.setAlphaF(.092*light);
        p.setPen(Qt::NoPen);p.setBrush(c);p.setRenderHint(QPainter::Antialiasing);
        const int radius=property("corner").toInt();
        p.drawRoundedRect(rect(),radius,radius);
        c.setAlphaF(qMin(1.,.85*light));
        const int len=qRound(qMin(1.,light)*width()*.48);
        p.fillRect((width()-len)/2,height()-2,len,2,c);
    }
    qreal light=0;
private:
    QVariantAnimation glow;
    void setLight(qreal level,int duration) {
        glow.stop();
        if (!MotionPrefs::enabled()) { light=level;update();return; }
        glow.setStartValue(light);glow.setEndValue(level);glow.setDuration(duration);glow.start();
    }
};

// Driven by actual TestRunner events, including tests started via menus and keyboard.
class PingButton final : public ActionButton {
public:
    explicit PingButton(QWidget *parent) : ActionButton(parent) {
        setObjectName("nwTest");setCursor(Qt::PointingHandCursor);
        setCompact(false);setIdleText();
        tick.setInterval(33);
        connect(&tick,&QTimer::timeout,this,[this]{
            if(!isVisible() || window()->isMinimized() || !MotionPrefs::enabled()) tick.stop();
            update();
        });
        settle.setSingleShot(true);
        connect(&settle,&QTimer::timeout,this,[this]{finished=false;update();});
    }
    bool active() const { return running; }
    void setCompact(bool value) {
        compact=value;
        setFixedSize(value?35:qMax(110,fontMetrics().horizontalAdvance(QStringLiteral("Пинг всех"))+43),34);
        update();
    }
    void onBatch(int count,int all,bool busy) {
        const bool start=busy && (!running || !count);
        if (start) { settle.stop();duration.restart();finished=false; }
        done=count;total=all;running=busy;
        if (running) {
            if (start) {
                setToolTip(QStringLiteral("Остановить проверку задержки"));setAccessibleName(toolTip());
                if (isVisible() && MotionPrefs::enabled()) tick.start();
            }
        } else {
            tick.stop();finished=total>0 && done==total;
            if (finished) settle.start(1050);
            setIdleText();
        }
        update();
    }
protected:
    void showEvent(QShowEvent *e) override {
        QToolButton::showEvent(e);
        if (running && MotionPrefs::enabled()) tick.start();
    }
    void hideEvent(QHideEvent *e) override {tick.stop();QToolButton::hideEvent(e);}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        auto c=palette().link().color();
        if (!isEnabled()) p.setOpacity(.48);
        auto tint=[&](int a){auto color=c;color.setAlpha(a);return color;};
        const int r=property("corner").toInt();
        const QRectF frame=QRectF(rect()).adjusted(.5,.5,-.5,-.5);
        p.setBrush(tint((running || finished?35:18)+int(21*light)));
        p.setPen(QPen(tint(hasFocus()?255:running?152:60+int(70*light)),1));p.drawRoundedRect(frame,r,r);
        const qreal x=compact ? width()*.5:19.,y=height()*.5;
        p.setBrush(Qt::NoBrush);p.setPen(QPen(c,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if (running) {
            const int a=tick.isActive()?int(duration.elapsed()%900)*5760/900:0;
            p.drawArc(QRectF(x-8,y-8,16,16),-a,262*16);
            p.fillRect(QRectF(x-3,y-3,6,6),c);
            if(total>1) p.fillRect(QRectF(5,height()-2,(width()-10)*done/qreal(total),2),c);
        } else if (finished) {
            p.drawPolyline(QPolygonF{{x-6,y},{x-2,y+4},{x+6,y-5}});
        } else {
            const auto peak=6+light*1.6;
            p.drawPolyline(QPolygonF{{x-9,y},{x-5,y},{x-2,y-peak},{x+2,y+peak},{x+5,y},{x+9,y}});
        }
        if (!compact) {
            const QString label=running ? (total>1 ? QStringLiteral("%1 / %2").arg(done).arg(total) : QStringLiteral("Замер…")) :
                (finished?QStringLiteral("Готово"):QStringLiteral("Пинг всех"));
            auto f=font(); f.setWeight(QFont::DemiBold);f.setPixelSize(12);p.setFont(f);
            const QRect textArea=rect().adjusted(31,0,-6,0);
            p.drawText(textArea,Qt::AlignCenter,p.fontMetrics().elidedText(label,Qt::ElideRight,textArea.width()));
        }
    }
private:
    void setIdleText(){setToolTip(QStringLiteral("Проверить задержку всех серверов группы"));setAccessibleName(toolTip());}
    bool running=false,finished=false,compact=false;
    int done=0,total=0;
    QElapsedTimer duration;
    QTimer tick,settle;
};
}
