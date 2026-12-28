#pragma once
#include <QAbstractScrollArea>
#include <QApplication>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QVariantAnimation>
#include <QWheelEvent>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
// Coalesce wheel ticks into a single bounded glide. Native trackpad pixels bypass it.
class SmoothWheel final : public QObject {
    QScrollBar *bar;
    QVariantAnimation glide;
    bool writing=false;
public:
    explicit SmoothWheel(QAbstractScrollArea *area) : QObject(area),bar(area->verticalScrollBar()) {
        area->viewport()->installEventFilter(this);
        glide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&glide,&QVariantAnimation::valueChanged,this,[this](QVariant v){
            writing=true;bar->setValue(v.toInt());writing=false;
        });
        connect(bar,&QScrollBar::valueChanged,this,[this]{if(!writing)glide.stop();});
        connect(bar,&QScrollBar::rangeChanged,&glide,&QVariantAnimation::stop);
        connect(bar,&QScrollBar::sliderPressed,&glide,&QVariantAnimation::stop);
    }
protected:
    bool eventFilter(QObject *,QEvent *event) override {
        if(event->type()==QEvent::Hide || event->type()==QEvent::MouseButtonPress) glide.stop();
        if(event->type()!=QEvent::Wheel) return false;
        auto *e=static_cast<QWheelEvent *>(event);
        const int delta=e->angleDelta().y();
        if(!MotionPrefs::enabled() || !delta || e->modifiers() || !e->pixelDelta().isNull() ||
           e->phase()!=Qt::NoScrollPhase || qAbs(e->angleDelta().x())>qAbs(delta) || bar->isSliderDown()) {
            glide.stop();return false;
        }
        const int pos=bar->value();
        const int distance=qRound(-delta/120.*qMin(bar->pageStep(),QApplication::wheelScrollLines()*bar->singleStep()));
        if(!distance)return false;
        const int pending=glide.state()==QAbstractAnimation::Running ? glide.endValue().toInt()-pos : 0;
        const bool same=(pending>0 && distance>0)||(pending<0 && distance<0);
        const int target=qBound(bar->minimum(),pos+distance+(same?pending:0),bar->maximum());
        glide.stop();
        if(pos==target)return false;
        const bool fast=same || qAbs(delta)>120;
        // Repeated ticks extend the target without moving the bar synchronously.
        // Reset the timeline silently: changing endpoints at the end of the last
        // animation can otherwise emit its stale destination for one frame.
        {
            const QSignalBlocker block(glide);
            glide.setCurrentTime(0);
            glide.setDuration(fast?105:145);
            glide.setStartValue(bar->value());
            glide.setEndValue(target);
        }
        glide.start();
        e->accept();return true;
    }
};
}
