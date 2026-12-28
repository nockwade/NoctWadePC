#pragma once
#include "include/ui/utils/MotionTrack.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QVariantAnimation>
#include "include/ui/utils/MotionPrefs.h"

// Both modes remain independent, keyboard- and screen-reader-accessible checkboxes.
class ConnectionSwitch final : public QCheckBox {
public:
    explicit ConnectionSwitch(QWidget *parent = nullptr) : QCheckBox(parent) {
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_lift.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_lift,&QVariantAnimation::valueChanged,this,[this](QVariant v){m_hover=v.toReal();update();});
        m_slide.setDuration(230);
        m_slide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_position = v.toReal();
            update();
        });
        connect(this, &QCheckBox::toggled, this, [this](bool on) {
            Noctwade::retarget(m_slide,m_position,on?1.:0.,180,this);
        });
    }
    void setScene(const QString &resource) {
        m_ink.load(resource);
        update();
    }
    void setMinimal(bool simple) { m_minimal = simple; update(); }
    void setCompact(bool compact) { m_compact = compact; updateGeometry(); update(); }
    void setCornerRadius(int radius) { m_radius = radius; update(); }
    QSize sizeHint() const override { return {240, m_compact ? 38 : qMax(66, fontMetrics().height() + 46)}; }
    QSize minimumSizeHint() const override { return {103, sizeHint().height()}; }

protected:
    void enterEvent(QEnterEvent *e) override { QCheckBox::enterEvent(e);lift(1); }
    void leaveEvent(QEvent *e) override { QCheckBox::leaveEvent(e);lift(0); }
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void paintEvent(QPaintEvent *) override {
        const qreal t = m_slide.state() == QAbstractAnimation::Running ? m_position : (isChecked() ? 1 : 0);
        const qreal hover=isEnabled()?m_hover:0;
        const bool focus = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const auto accent = palette().color(QPalette::Link);
        const auto primary = palette().color(QPalette::Text);
        const auto muted = palette().color(QPalette::PlaceholderText);
        const auto base = palette().color(QPalette::Base);
        const auto surface = mix(base, palette().color(QPalette::Window), .82);
        const auto fill = mix(surface, accent, t*.065+(isDown() ? .11 : hover*.06));
        const auto edge = mix(surface, accent, focus ? 1 : .16 + t*.48 + hover*.22);
        const auto light = mix(muted, accent, t+hover*.34*(1.-t));
        const bool rtl = isRightToLeft();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled()) p.setOpacity(.48);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5), m_radius, m_radius);
        if (m_compact || !m_minimal || focus || hover>0 || isDown()) p.fillPath(frame, fill);
        if (m_compact) {
            p.setPen(QPen(focus || hover ? accent : edge));
            p.drawPath(frame);
            p.setPen(mix(primary,accent,t));
            const QString textLine = (isChecked() ? QStringLiteral("[x]  ") : QStringLiteral("[ ]  ")) + text();
            p.drawText(rect().adjusted(10,0,-10,0),Qt::AlignVCenter|Qt::AlignLeft, fontMetrics().elidedText(textLine,Qt::ElideRight,width()-20));
            return;
        }
        if (m_minimal) {
            if (focus || hover) {
                p.setPen(QPen(edge,focus ? 2 : 1));
                p.drawPath(frame);
            }
            const QRectF track(rtl ? 14 : width()-56, height()*.5-11, 42, 22);
            p.setPen(Qt::NoPen);
            p.setBrush(mix(mix(fill,muted,.4),accent,t));
            p.drawRoundedRect(track,11,11);
            p.setBrush(mix(primary,base,t));
            p.drawEllipse(track.center()+QPointF((rtl ? -1 : 1)*(20*t-10),0),8.,8.);
            auto heading=font();
            heading.setWeight(QFont::Medium); heading.setPixelSize(14);
            p.setFont(heading); p.setPen(primary);
            const auto title=rect().adjusted(rtl ? 64 : 15,0,rtl ? -15 : -64,0);
            p.drawText(title,Qt::AlignVCenter|Qt::AlignLeading,p.fontMetrics().elidedText(text(),Qt::ElideRight,title.width()));
            return;
        }
        p.save();
        p.setClipPath(frame);
        if (rtl) {
            p.translate(width(), 0);
            p.scale(-1, 1);
        }
        // Keep the skyline at the outside edge and out of the label on compact windows.
        // At 66px or less the skyline sits below even a full-width title.
        const int labelEnd = 15 + fontMetrics().horizontalAdvance(text());
        const int besideTitle = qMax(66, (width()-labelEnd-4)*3/2);
        const int artWidth = qMin(qMin(besideTitle, qBound(0, width()-111, 108)), height()*5/3);
        if (!m_ink.isNull() && artWidth>=45) {
            const int artHeight = qRound(artWidth * qreal(m_ink.height()) / m_ink.width());
            QPixmap art = m_ink;
            QPainter tint(&art);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(art.rect(), light);
            tint.end();
            const int drift=qRound(hover*4);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(QRect(width()-artWidth-drift, height()-artHeight-drift, artWidth+drift, artHeight+drift), art);
        }
        // The small moon travels from left to right with the colour of the landscape.
        const QRectF track(15, height()/2. + 4, 30, 16);
        p.setPen(Qt::NoPen);
        p.setBrush(mix(mix(fill, muted, .36), accent, t));
        p.drawRoundedRect(track, m_radius ? 8 : 0, m_radius ? 8 : 0);
        p.setBrush(mix(primary, base, t));
        const auto knob = track.center() + QPointF(t*14-7, 0);
        if (m_radius) p.drawEllipse(knob, 5.5, 5.5);
        else p.drawRect(QRectF(knob - QPointF(5.5, 5.5), QSizeF(11, 11)));
        p.restore();
        p.setPen(QPen(edge, focus ? 2 : 1));
        p.drawPath(frame);
        const auto line = [&](int start, int y, int h) {
            return QRect(rtl ? 10 : start, y, width()-start-10, h);
        };
        const int align = Qt::AlignVCenter | Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft);
        const auto title = line(15, 2, height()/2-2);
        p.setPen(mix(primary, accent, t));
        auto heading=font();heading.setWeight(QFont::DemiBold);heading.setPixelSize(13);
        if (QFontMetrics(heading).horizontalAdvance(text())>title.width()) heading.setPixelSize(11);
        p.setFont(heading);
        p.drawText(title, align, p.fontMetrics().elidedText(text(), Qt::ElideRight, title.width()));
        QFont status(QStringLiteral("Consolas"));
        status.setPixelSize(12);
        status.setLetterSpacing(QFont::AbsoluteSpacing, .85);
        p.setFont(status);
        p.setPen(light);
        const auto label = isChecked() ? QCoreApplication::translate("ConnectionSwitch", "On")
                                       : QCoreApplication::translate("ConnectionSwitch", "Off");
        p.drawText(line(54, height()/2, 24), align, label.toUpper());
    }

private:
    static QColor mix(const QColor &a, const QColor &b, qreal t) {
        return QColor::fromRgbF(a.redF() + (b.redF()-a.redF())*t,
                                a.greenF() + (b.greenF()-a.greenF())*t,
                                a.blueF() + (b.blueF()-a.blueF())*t);
    }
    void lift(qreal end) {
        Noctwade::retarget(m_lift,m_hover,end,end?120:165,this);
    }
    QVariantAnimation m_lift;
    qreal m_hover=0;
    QPixmap m_ink;
    QVariantAnimation m_slide;
    int m_radius = 0;
    bool m_compact = false, m_minimal = false;
    qreal m_position = 0;
};
