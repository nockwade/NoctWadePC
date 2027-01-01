#pragma once
#include "include/ui/utils/MotionTrack.hpp"

#include <QElapsedTimer>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QPushButton>
#include <cmath>
#include <QVariantAnimation>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
// Keep the native button's hit area, shortcuts, accessible text, focus, and tooltips.
class ActionButton : public QToolButton {
public:
    static constexpr int Side=36, CompactSide=30;
    void setRefreshing(bool busy) {
        if (refreshing==busy) return;
        refreshing=busy;
        if (busy) rotation.start();
        syncRotation();
        update();
    }
    void square(int side=Side) {
        setFixedSize(side,side);
        setIconSize(QSize(16,16));
    }
    void captioned(bool show) {
        setToolButtonStyle(show ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
        setFixedHeight(Side);
        setMinimumWidth(Side);
        setMaximumWidth(show ? QWIDGETSIZE_MAX : Side);
    }
    explicit ActionButton(QWidget *parent) : QToolButton(parent) {
        spin.setInterval(16);
        connect(&spin,&QTimer::timeout,this,[this]{syncRotation();update();});
        glow.setEasingCurve(QEasingCurve::OutCubic);
        connect(&glow,&QVariantAnimation::valueChanged,this,[this](QVariant v){light=v.toReal();update();});
        connect(this,&QToolButton::pressed,this,[this]{setLight(1.7,75);});
        connect(this,&QToolButton::released,this,[this]{setLight(underMouse()?1:0,175);});
    }
protected:
    void showEvent(QShowEvent *e) override {QToolButton::showEvent(e);syncRotation();}
    void hideEvent(QHideEvent *e) override {spin.stop();QToolButton::hideEvent(e);}
    void enterEvent(QEnterEvent *e) override { QToolButton::enterEvent(e); setLight(1,135); }
    void leaveEvent(QEvent *e) override { QToolButton::leaveEvent(e); setLight(0,200); }
    void paintEvent(QPaintEvent *e) override {
        if (toolButtonStyle()!=Qt::ToolButtonIconOnly) {
            QToolButton::paintEvent(e);
            QPainter p(this);
            paintHighlight(p);
            return;
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        paintHighlight(p);
        const bool add=objectName()=="nwAdd";
        const bool primary=add && property("corner").toInt()>0 && isEnabled();
        const auto accent=palette().link().color();
        const auto color=primary ? QColor(qGray(accent.rgb())>144 ? "#161b12" : "#ffffff") :
            (add || isChecked() || underMouse()) ? accent : palette().text().color();
        if (primary) {
            p.setPen(Qt::NoPen);
            p.setBrush(isDown() ? accent.darker(110) : accent.lighter(100+qRound(7*light)));
            p.drawRoundedRect(QRectF(rect()),property("corner").toInt(),property("corner").toInt());
        }
        if (objectName()=="nwRefresh") {
            syncRotation();
            p.translate(QRectF(rect()).center());
            if (spin.isActive()) p.rotate((rotation.elapsed()%900)*.4);
            p.setPen(QPen(refreshing ? palette().link().color() : color,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawArc(QRectF(-7,-7,14,14),45*16,285*16);
            p.drawPolyline(QPolygonF{{1.,-4.},{5.5,-4.},{5.5,-8.5}});
        } else if (add || objectName()=="nwFavorites") {
            p.translate(QRectF(rect()).center());
            p.setPen(QPen(color,add ? 1.9 : 1.55,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            if (add) {
                p.drawLine(QPointF(-6,0),QPointF(6,0));
                p.drawLine(QPointF(0,-6),QPointF(0,6));
            } else {
                QPolygonF star;
                for(int i=0;i<10;++i) {
                    const double a=i*.62831853072,r=i%2 ? 4.5 : 9.;
                    star<<QPointF(r*std::sin(a),.8-r*std::cos(a));
                }
                if(isChecked())p.setBrush(color);
                p.drawPolygon(star);
            }
        } else if (!icon().isNull()) {
            icon().paint(&p,QRect((width()-iconSize().width())/2,(height()-iconSize().height())/2,
                         iconSize().width(),iconSize().height()),Qt::AlignCenter,
                         !isEnabled()?QIcon::Disabled:underMouse()?QIcon::Active:QIcon::Normal,
                         isChecked()?QIcon::On:QIcon::Off);
        } else {
            p.setPen(color);p.drawText(rect(),Qt::AlignCenter,text());
        }
    }
    void paintHighlight(QPainter &p) const {
        if (!isEnabled()) return;
        const bool keyboard=hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const bool iconOnly=toolButtonStyle()==Qt::ToolButtonIconOnly;
        const qreal level=light+(isChecked()?1.25:0.)+(keyboard?.75:0.)+
                          (iconOnly && objectName()=="nwAdd" ? 1.1 : 0.);
        if (level<=0) return;
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF frame(rect());
        const int radius=property("corner").isValid()?property("corner").toInt():9;
        QColor ink=palette().link().color();
        QLinearGradient wash(frame.topLeft(),frame.bottomLeft());
        ink.setAlphaF(.115*level); wash.setColorAt(0,ink);
        ink.setAlphaF(.06*level); wash.setColorAt(1,ink);
        p.setPen(Qt::NoPen);p.setBrush(wash);
        p.drawRoundedRect(frame,radius,radius);
        p.restore();
    }
    qreal light=0;
private:
    QTimer spin;
    QElapsedTimer rotation;
    bool refreshing=false;
    void syncRotation() {
        if (!refreshing || !isVisible() || window()->isMinimized() || !MotionPrefs::enabled()) spin.stop();
        else if (!spin.isActive()) spin.start();
    }
    QVariantAnimation glow;
    void setLight(qreal level,int duration) {
        retarget(glow,light,level,duration,this);
    }
};

// A captioned primary tool keeps its border even when Qt auto-raises the toolbar buttons.
class StudioButton final : public ActionButton {
public:
    explicit StudioButton(QWidget *parent) : ActionButton(parent) {}
    QSize sizeHint() const override {
        return {fontMetrics().horizontalAdvance(text().trimmed())+iconSize().width()+34,Side};
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto accent=palette().link().color();
        const bool active=property("studioActive").toBool();
        const bool focus=hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        auto wash=accent;wash.setAlpha(qBound(0, qRound(9+light*19)+(active?17:0),90));
        auto edge=accent;edge.setAlpha(qBound(0,qRound(140+light*54)+(focus?55:0),255));
        p.setPen(QPen(edge,focus?1.5:1.15));p.setBrush(wash);
        p.drawRoundedRect(QRectF(rect()).adjusted(.8,.8,-.8,-.8),9,9);
        const int side=iconSize().width();
        icon().paint(&p,QRect(12,(height()-side)/2,side,side));
        p.setPen(isEnabled()?palette().text().color():palette().placeholderText().color());
        p.setFont(font());
        p.drawText(rect().adjusted(side+22,0,-10,0),Qt::AlignVCenter|Qt::AlignLeft,
                   fontMetrics().elidedText(text().trimmed(),Qt::ElideRight,width()-side-32));
    }
};

// Both markers use the same inset and centerline regardless of font or DPI.
class ServerLink final : public QPushButton {
public:
    explicit ServerLink(QWidget *parent) : QPushButton(parent) {
        setObjectName("nwTargetLink");
        setFixedHeight(ActionButton::Side);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent *event) override {
        QPushButton::paintEvent(event);
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(isRightToLeft()){p.translate(width(),0);p.scale(-1,1);}
        p.translate(0,height()*.5);
        p.setPen(QPen(palette().link().color(),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if (property("terminal").toBool()) {
            p.drawPolyline(QPolygonF{{12.,-4.},{16.,0.},{12.,4.}});p.drawLine(18,4,23,4);
        } else {
            p.drawEllipse(QPointF(18,0),6.,6.);
            p.setBrush(palette().link());p.setPen(Qt::NoPen);p.drawEllipse(QPointF(18,0),2.5,2.5);
        }
        p.translate(width()-16,0);
        p.setPen(QPen(palette().link().color(),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-2.,-4.},{2.,0.},{-2.,4.}});
    }
};

// The eye reflects visibility, while the tooltip names the next action.
class AddressButton final : public ActionButton {
public:
    explicit AddressButton(QWidget *parent) : ActionButton(parent) {
        setObjectName("nwAddressToggle");
        setCheckable(true);
        square();
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        paintHighlight(p);
        p.translate(width()*.5,height()*.5);
        const auto color=isChecked() || underMouse() ? palette().link().color() : palette().placeholderText().color();
        p.setPen(QPen(color,1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        QPainterPath eye;
        if (isChecked()) {
            eye.moveTo(-10,0); eye.cubicTo(-5,-9,5,-9,10,0);
            eye.cubicTo(5,9,-5,9,-10,0);
            p.drawEllipse(QPointF(),3.,3.);
        } else {
            eye.moveTo(-2.5,-6.4);eye.cubicTo(3,-7.7,7,-4.8,10,0);
            eye.quadTo(9,2,7,3.8);
            eye.moveTo(-6.8,-4.1);eye.quadTo(-9,-2,-10,0);
            eye.cubicTo(-6,7,1,8.5,6.6,4.2);
            eye.moveTo(-9,-9);eye.lineTo(9,9);
        }
        p.drawPath(eye);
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
        setFixedSize(value?Side:qMax(110,fontMetrics().horizontalAdvance(QStringLiteral("Пинг всех"))+43),Side);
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
