#include "include/ui/utils/MotionTrack.hpp"
#include "include/ui/widget/StartStopButton.hpp"

#include <cmath>
#include <QElapsedTimer>
#include <QContextMenuEvent>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QCursor>
#include <QPixmap>
#include <QPropertyAnimation>

#include "include/sys/KillSwitch.hpp"
#include "include/ui/utils/MotionPrefs.h"

StartStopButton::StartStopButton(QWidget *parent) : QToolButton(parent) {
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_hoverAnim=new QVariantAnimation(this);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim,&QVariantAnimation::valueChanged,this,[this](QVariant v){m_hover=v.toReal(); update();});
    m_morphAnim = new QPropertyAnimation(this, "morph", this);
    m_dimAnim = new QPropertyAnimation(this, "dim", this);
    m_pressAnim = new QPropertyAnimation(this, "press", this);

    m_spinAnim = new QPropertyAnimation(this, "spin", this);
    m_spinAnim->setStartValue(0.0);
    m_spinAnim->setEndValue(360.0);
    m_spinAnim->setDuration(900);
    m_spinAnim->setLoopCount(-1);
    m_spinAnim->setEasingCurve(QEasingCurve::Linear);
    // Animations can be turned off mid-spin; stop at the next lap.
    connect(m_spinAnim, &QAbstractAnimation::currentLoopChanged, this, [this] {
        if (!MotionPrefs::enabled()) updateLoops();
    });

    connect(this, &QAbstractButton::pressed, this, [this] { animate(m_pressAnim, 1.0, 110); });
    connect(this, &QAbstractButton::released, this, [this] { animate(m_pressAnim, 0.0, 160); });

    m_state = State::Disabled;
    applyState(false);
}

void StartStopButton::setLook(const Noctwade::Look &look, const QPalette &colors) {
    // The editor previews other palettes under the app-wide Qt stylesheet.
    m_accent = colors.color(QPalette::Active, QPalette::Link);
    m_base = colors.color(QPalette::Active, QPalette::Base);
    m_shape = look.shape;
    m_lunar = look.scene==Noctwade::Lake && look.shape==Noctwade::Circle && !look.outline;
    m_outline = look.outline;
    m_glyph = look.glyph;
    m_label = look.label;
    m_symbol = look.symbol;
    m_side = look.buttonSize;
    m_connectText = look.connectText;
    m_disconnectText = look.disconnectText;
    updateGeometry();
    update();
}

QSize StartStopButton::sizeHint() const {
    return Noctwade::buttonSize(m_shape, m_side);
}

void StartStopButton::setState(State s) {
    if (s == m_state) return;
    m_state = s;
    QElapsedTimer now; now.start();
    setProperty("sessionOrigin",s==State::Running ? QVariant(now.msecsSinceReference()) : QVariant());
    if(parentWidget()) parentWidget()->update();
    applyState(true);
    emit stateChanged();
}

void StartStopButton::setMode(Mode m) {
    if (m == m_mode) return;
    m_mode = m;
    update();
}

void StartStopButton::setLock(Lock l) {
    if (l == m_lock) return;
    m_lock = l;
    updateToolTip();
    update();
}

void StartStopButton::updateToolTip() {
    QString accessible;
    QString tip;
    switch (m_state) {
        case State::Disabled: accessible = tr("Turn on"); tip = tr("Select a profile to start"); break;
        case State::Idle: accessible = tip = tr("Turn on"); break;
        case State::Connecting: accessible = tr("Connecting"); tip = tr("Connecting… click to stop"); break;
        case State::Running: accessible = tip = tr("Turn off"); break;
        case State::Disconnecting: accessible = tr("Stopping"); tip = tr("Stopping…"); break;
    }
    switch (m_lock) {
        case Lock::Hidden: break;
        case Lock::Pending: tip += "\n" + tr("Kill switch: starting…"); break;
        case Lock::Blocking: tip += "\n" + tr("Kill switch: most traffic blocked while Tun is off"); break;
        case Lock::Passing: tip += "\n" + tr("Kill switch: on"); break;
        case Lock::Fault:
            tip += "\n" + (Sys::KillSwitch::instance()->failedForIdentity() ? tr("Kill switch is blocking traffic") : tr("Kill switch is not active"));
            break;
    }
    setToolTip(tip);
    setAccessibleName(accessible);
    setAccessibleDescription(tip);
}

void StartStopButton::applyState(bool animated) {
    const bool interactive = (m_state == State::Idle || m_state == State::Running || m_state == State::Connecting);
    setEnabled(interactive);
    setCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor);

    updateToolTip();

    const qreal morphTarget = m_state == State::Running ? 1.0 : 0.0;
    const qreal dimTarget = (m_state == State::Disabled) ? 0.84 : 1.0;

    if (animated) {
        animate(m_morphAnim, morphTarget, 300);
        animate(m_dimAnim, dimTarget, 220);
    } else {
        m_morphAnim->stop();
        m_dimAnim->stop();
        m_morph = morphTarget;
        m_dim = dimTarget;
    }

    updateLoops();
    update();
}

void StartStopButton::animate(QPropertyAnimation *anim, const QVariant &to, int duration) {
    anim->stop();
    if (!MotionPrefs::enabled()) {
        setProperty(anim->propertyName().constData(), to);
        return;
    }
    anim->setDuration(duration);
    anim->setEasingCurve(QEasingCurve::InOutCubic);
    anim->setStartValue(property(anim->propertyName().constData()));
    anim->setEndValue(to);
    anim->start();
}

void StartStopButton::setLoopRunning(QPropertyAnimation *anim, bool running) {
    if (running) {
        if (anim->state() != QAbstractAnimation::Running) anim->start();
        return;
    }
    anim->stop();
    if (anim == m_spinAnim) m_spin = 0.0;
    update();
}


void StartStopButton::updateLoops() {
    const bool spinning = (m_state == State::Connecting || m_state == State::Disconnecting) && MotionPrefs::enabled();
    setLoopRunning(m_spinAnim, m_shown && spinning);
}

void StartStopButton::showEvent(QShowEvent *e) {
    QToolButton::showEvent(e);
    m_shown = true;
    updateLoops();
}

void StartStopButton::hideEvent(QHideEvent *e) {
    m_shown = false;
    setLoopRunning(m_spinAnim, false);
    QToolButton::hideEvent(e);
}

bool StartStopButton::event(QEvent *e) {
    if (m_hoverAnim && (e->type()==QEvent::Enter || e->type()==QEvent::Leave || e->type()==QEvent::EnabledChange)) {
        const bool over=underMouse() && isEnabled() && e->type()!=QEvent::Leave;
        Noctwade::retarget(*m_hoverAnim,m_hover,over?1.:0.,over?125:165,this);
    }
    // QWidget::event drops a disabled widget's context menu before consulting the policy, and the button is disabled when nothing can start.
    if (e->type() == QEvent::ContextMenu && !isEnabled() && contextMenuPolicy() == Qt::CustomContextMenu) {
        emit customContextMenuRequested(static_cast<QContextMenuEvent *>(e)->pos());
        return true;
    }
    // The failure kind behind a Fault can change while the lock stays Fault.
    if (e->type() == QEvent::ToolTip && m_lock == Lock::Fault) updateToolTip();
    return QToolButton::event(e);
}

void StartStopButton::changeEvent(QEvent *e) {
    switch (e->type()) {
        case QEvent::StyleChange:
        case QEvent::PaletteChange:
        case QEvent::ThemeChange:
            m_lockCache = QPixmap();
            break;
        default:
            break;
    }
    QToolButton::changeEvent(e);
}

namespace {
    QPainterPath buttonPath(QRectF box, int shape) {
        using namespace Noctwade;
        QPainterPath path;
        const auto w = box.width(), h = box.height();
        if (shape == Hexagon) {
            path.addPolygon(QPolygonF{{w*.5,0},{w*.95,h*.24},{w*.95,h*.76},{w*.5,h},{w*.05,h*.76},{w*.05,h*.24}});
            path.closeSubpath();
            path.translate(box.topLeft());
        } else if (shape == Moon) {
            QPainterPath clip;
            clip.addRect(box.adjusted(0,0,0,-h*.16));
            path.addEllipse(box);
            path = path.intersected(clip);
            path.addRoundedRect(QRectF(box.left()+w*.14,box.top()+h*.86,w*.72,h*.026),2,2);
            path.addRoundedRect(QRectF(box.left()+w*.24,box.top()+h*.91,w*.52,h*.021),2,2);
        } else {
            const qreal radius = shape==Circle || shape==Sun || shape==Machined || shape==Eclipse || shape==Capsule ? h/2 : shape==Soft ? h*.17 : 0;
            path.addRoundedRect(box,radius,radius);
        }
        return path;
    }
}

bool StartStopButton::hitButton(const QPoint &pos) const {
    return buttonPath(QRectF(rect()),m_shape).contains(pos);
}

// All symbols use the same normalized stroke grid in the chooser and the live button.
void StartStopButton::drawSymbol(QPainter &p,int symbol,qreal radius,const QColor &ink) {
    using namespace Noctwade;
    p.save();
    p.scale(radius/10.,radius/10.);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink,1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    QPainterPath line;
    switch(symbol) {
    case Prompt:
        p.drawPolyline(QPolygonF{{-10,-8},{-2,0},{-10,8}}); p.drawLine(0,8,10,8); break;
    case Play: case Bolt:
        p.setPen(Qt::NoPen); p.setBrush(ink);
        p.drawPolygon(symbol==Play ? QPolygonF{{-6,-10},{10,0},{-6,10}} : QPolygonF{{2,-13},{-10,2},{-2,2},{-5,13},{10,-2},{0,-2}}); break;
    case Shield:
        line.moveTo(0,-11); line.lineTo(9,-7); line.cubicTo(9,4,8,6,0,11);
        line.cubicTo(-8,6,-9,4,-9,-7); line.closeSubpath(); p.drawPath(line); p.drawLine(0,-6,0,4); break;
    case Crescent:
        line.moveTo(0,-10); line.cubicTo(-8,0,3,7,10,1); line.cubicTo(7,17,-16,10,-10,-3); line.quadTo(-8,-9,0,-10);
        p.drawPath(line); p.drawLine(4,-6,8,-6); p.drawLine(6,-8,6,-4); break;
    case Spark:
        for (int i=0;i<4;i++) {line.moveTo(0,-11);line.quadTo(1,-1,11,0);p.drawPath(line);p.rotate(90);} break;
    case Heart:
        line.moveTo(0,-5);line.cubicTo(-7,-16,-20,-3,0,10);line.cubicTo(20,-3,7,-16,0,-5);p.drawPath(line);break;
    case Signal:
        for (int i=0;i<5;i++) {const int y=10-4*qAbs(i-2);p.drawLine(i*5-10,-y,i*5-10,y);} break;
    case Rocket:
        p.rotate(36); line.moveTo(-5,5);line.quadTo(-6,-6,0,-12);line.quadTo(6,-6,5,5);line.closeSubpath();p.drawPath(line);
        p.drawEllipse(QPointF(0,-3),1.5,1.5);p.drawLine(-5,1,-9,7);p.drawLine(5,1,9,7);p.drawLine(0,8,0,12);break;
    case Compass:
        p.drawEllipse(QPointF(),11,11);p.drawPolygon(QPolygonF{{5,-5},{2,2},{-5,5},{-2,-2}});break;
    case Leaf:
        line.moveTo(-6,7);line.cubicTo(-14,-7,2,-5,9,-11);line.cubicTo(10,0,9,10,-6,7);p.drawPath(line);p.drawLine(-10,11,3,-2);break;
    default:
        p.drawArc(QRectF(-10,-10,20,20),128*16,284*16);p.drawLine(0,-12,0,-2);break;
    }
    p.restore();
}

void StartStopButton::paintEvent(QPaintEvent *) {
    using namespace Noctwade;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool wide = m_shape == Command || m_shape == Capsule;
    const bool moon = m_shape == Moon;
    const bool busy = m_state == State::Connecting || m_state == State::Disconnecting;
    const bool sun = m_shape==Sun;
    const bool focus = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
    const auto &accent = m_accent;
    const auto &base = m_base;
    const bool dark = base.lightness() < 128;
    const auto ink = busy ? (dark ? QColor("#ffbc64") : QColor("#975111")) : accent;
    const auto fill = (m_outline ? base : ink).lighter(100+qRound(m_hover*(m_outline ? 32 : 10)));
    const auto glyph = (m_outline || m_shape==Machined || m_shape==Eclipse) ? ink : (qGray(fill.rgb()) > 144 ? QColor("#0a1110") : QColor("#ffffff"));
    const qreal inset = (m_shape==Circle ? 6 : 2) + m_press*2 - m_hover*1.25;
    const QRectF frame = QRectF(rect()).adjusted(inset,inset,-inset,-inset);
    const auto path = buttonPath(frame,m_shape);
    QLinearGradient lunar(0,frame.top(),0,frame.bottom());
    lunar.setColorAt(0, dark ? fill.lighter(136) : fill.lighter(120));
    lunar.setColorAt(.69,fill); lunar.setColorAt(1,fill.darker(120));
    p.setOpacity(m_dim);
    p.setBrush(m_outline || wide ? QBrush(fill) : QBrush(lunar));
    p.setPen(m_outline ? QPen(ink,2) : QPen(Qt::NoPen));
    if (m_shape==Eclipse) {
        // A solid, centered occluder; dim the controls, never the disc itself.
        p.setOpacity(1);
        QLinearGradient face(frame.topLeft(),frame.bottomLeft());
        face.setColorAt(0,base.lighter(115+qRound(35*m_hover)));
        face.setColorAt(1,base.darker(165));
        p.setBrush(face);
        auto edge=ink;edge.setAlpha(175+qRound(65*m_hover));
        p.setPen(QPen(edge,1.1));
    } else if (m_shape==Machined) {
        QLinearGradient face(frame.topLeft(),frame.bottomLeft());
        face.setColorAt(0,base.lighter(310+qRound(m_hover*48)));
        face.setColorAt(1,base.darker(151));
        p.setBrush(face);
        QLinearGradient rim(frame.topLeft(),frame.bottomRight());
        auto faint=ink; faint.setAlpha(44);
        rim.setColorAt(0,ink);
        rim.setColorAt(.54, faint); rim.setColorAt(1,ink);
        p.setPen(QPen(QBrush(rim),2.4));
    }
    p.drawPath(path);
    p.setOpacity(m_dim);
    const bool landscape=m_lunar && m_state==State::Disabled && property("landscapeOnly").toBool();
    if (m_lunar && !busy) {
        static const QPixmap texture(QStringLiteral(":/noctwade/lunar.jpg"));
        p.save();
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setClipPath(path);
        if (!texture.isNull()) p.drawPixmap(frame,texture,QRectF(texture.rect()));
        QLinearGradient wash(frame.topLeft(),frame.bottomLeft());
        QColor light = fill.lighter(124), shade = fill;
        light.setAlpha(126); shade.setAlpha(139);
        wash.setColorAt(0,light); wash.setColorAt(1,shade);
        if (landscape) p.fillPath(path,QColor(255,255,231,102));
        else p.fillPath(path,wash);
        p.restore();
        if (landscape) return;
    }
    if (sun && !m_outline) {
        p.save();p.setClipPath(path);
        const auto w=frame.width();
        p.setPen(Qt::NoPen);
        for(int i=0;i<34;i++) {
            auto wash=glyph; wash.setAlpha(60+i%5*20);
            p.fillRect(QRectF(frame.x()+w*((i*71)%130-20)*.01,frame.y()+w*(.755+.011*(i%19)),w*(.07+.05*(i%5)),w*(i%2?.007:.012)),wash);
        }
        p.restore();
    }
    p.setBrush(Qt::NoBrush);
    if (m_shape==Circle) {
        auto rim=ink;
        rim.setAlpha(m_lunar ? 118+qRound(95*m_hover) : 180);
        p.setPen(QPen(rim,1));
        p.drawEllipse(frame.adjusted(-5,-5,5,5));
    }
    if (focus || busy) {
        QPen ring(glyph, 1.5, busy ? Qt::DashLine : Qt::SolidLine);
        if (busy) ring.setDashOffset(m_spin/15);
        p.setPen(ring);
        p.drawPath(buttonPath(frame.adjusted(4,4,-4,-4),m_shape));
    }
    const QString text = (!busy && m_state == State::Running && !m_disconnectText.isEmpty()) ? m_disconnectText
        : (!busy && m_state != State::Running && !m_connectText.isEmpty()) ? m_connectText : m_shape==Command ? accessibleName().toUpper() : accessibleName();
    const auto h = frame.height();
    const int iconSpace = wide && m_glyph && m_label ? 23 : 0;
    qreal iconX = frame.center().x();
    if (m_label || !m_glyph) {
        QFont label = font();
        label.setPixelSize(qBound(10, width()/10, wide ? 14 : 16));
        if(m_shape==Eclipse) label.setWeight(QFont::Medium);
        else label.setWeight(QFont::DemiBold);
        p.setFont(label);
        const int half = int(frame.width() * (wide ? .42 : m_shape==Hexagon ? .37 : moon ? .39 : .42));
        QRectF box(0,0,qMax(1,2*half-iconSpace),p.fontMetrics().height()+3);
        box.moveCenter(frame.center() + QPointF(iconSpace/2., !wide && m_glyph ? h*.145 : 0));
        p.setPen(glyph);
        const auto caption = p.fontMetrics().elidedText(text,Qt::ElideRight,int(box.width()));
        if (iconSpace) iconX = box.center().x() - p.fontMetrics().horizontalAdvance(caption)*.5 - 16;
        p.drawText(box, Qt::AlignCenter | Qt::TextSingleLine | Qt::TextDontClip,caption);
    }
    if (m_glyph) {
        p.save();
        const qreal r = wide ? 7 : qBound(8.,h*(m_label ? (m_shape==Eclipse ? .102 : .125) : .18),25.);
        p.translate(iconX,
                    frame.center().y() - (wide ? 0 : m_label ? h*.108 : moon ? h*.05 : 0));
        if (busy) {
            p.rotate(m_spin);
            p.setPen(QPen(glyph,qMax(1.7,r*.19),Qt::SolidLine,Qt::RoundCap));
            p.drawArc(QRectF(-r,-r,r*2,r*2),0,254*16);
        } else {
            const auto morph = m_lunar || m_shape==Command ? 0. : m_morph;
            p.setOpacity(m_dim*(1-morph));
            drawSymbol(p,m_symbol,r*(1+.06*m_hover),glyph);
            if (morph>0) {
                p.setOpacity(m_dim*m_morph);
                p.scale(.7+.3*m_morph,.7+.3*m_morph);
                p.setPen(QPen(glyph,qMax(1.2,r*.12),Qt::SolidLine,Qt::RoundCap));
                p.drawArc(QRectF(-r,-r,2*r,2*r),90*16,qRound(5760*m_morph));
                p.setPen(QPen(glyph,qMax(1.6,r*.19),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{-.52*r,0},{-.13*r,.36*r},{.53*r,-.38*r}});
            }
        }
        p.restore();
    }
    if (m_lock != Lock::Hidden) {
        const int side = qMin(70, height()*5/6);
        paintLock(p, QRectF(width()-side-3, 0, side, side));
    }
}

QRectF StartStopButton::lockBox(const QRectF &area) const {
    const qreal D = qMin(area.width(), area.height());
    const qreal L = D * 0.31;
    const qreal margin = D * 0.01;
    return {area.right() - margin - L, area.bottom() - margin - L, L, L};
}

QColor StartStopButton::lockColor() const {
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    switch (m_lock) {
        case Lock::Pending: {
            QColor neutral = palette().color(QPalette::WindowText);
            neutral.setAlpha(255);
            return neutral;
        }
        case Lock::Blocking: return dark ? QColor(0xFF, 0xC1, 0x3B) : QColor(0xC7, 0x84, 0x00);
        case Lock::Fault: return dark ? QColor(0xFF, 0x5C, 0x5C) : QColor(0xD3, 0x2F, 0x2F);
        default: return dark ? QColor(0x4A, 0xD6, 0x7E) : QColor(0x1E, 0x8E, 0x45);
    }
}

qreal StartStopButton::lockOpacity() const {
    switch (m_lock) {
        case Lock::Pending: return 0.55;
        case Lock::Passing: return 0.75;
        default: return 1.0;
    }
}

void StartStopButton::paintLock(QPainter &p, const QRectF &area) {
    const QRectF box = lockBox(area);
    const qreal L = box.width();
    const qreal pad = L * 0.34;

    const QColor window = palette().color(QPalette::Window);
    const bool dark = window.lightness() < 128;
    const QColor fill = lockColor();

    const qreal dpr = devicePixelRatioF();
    if (m_lockCache.isNull() || m_lockKeyLock != m_lock || !qFuzzyCompare(m_lockKeySize, L) || !qFuzzyCompare(m_lockKeyDpr, dpr)) {
        const qreal side = L + 2 * pad;
        QPixmap pm(QSizeF(side * dpr, side * dpr).toSize());
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter lp(&pm);
        lp.setRenderHint(QPainter::Antialiasing, true);
        lp.translate(pad, pad);

        const qreal sw = L * 0.14;
        const QRectF body(L * 0.11, L * 0.45, L * 0.78, L * 0.55);
        const qreal r = L * 0.215;
        const qreal cx = L / 2;
        QPainterPath shackle;
        shackle.moveTo(cx - r, body.top() + sw / 2);
        shackle.lineTo(cx - r, sw / 2 + r);
        shackle.arcTo(QRectF(cx - r, sw / 2, 2 * r, 2 * r), 180, -180);
        shackle.lineTo(cx + r, body.top() + sw / 2);
        QPainterPathStroker stroker;
        stroker.setWidth(sw);
        stroker.setCapStyle(Qt::FlatCap);
        stroker.setJoinStyle(Qt::RoundJoin);
        QPainterPath bodyPath;
        bodyPath.addRoundedRect(body, L * 0.12, L * 0.12);
        const QPainterPath outer = stroker.createStroke(shackle).united(bodyPath);

        QPainterPath mark;
        mark.setFillRule(Qt::WindingFill);
        if (m_lock == Lock::Blocking) {
            const qreal w = L * 0.09;
            mark.addRoundedRect(QRectF(cx - w / 2, body.top() + body.height() * 0.16, w, body.height() * 0.44), w / 2, w / 2);
            mark.addEllipse(QPointF(cx, body.top() + body.height() * 0.78), w * 0.62, w * 0.62);
        } else {
            const QPointF hole(cx, body.top() + body.height() * 0.40);
            mark.addEllipse(hole, L * 0.08, L * 0.08);
            mark.addRect(QRectF(cx - L * 0.035, hole.y(), L * 0.07, body.height() * 0.32));
        }

        // A cut-out in the window colour keeps the lock apart from the ring and its glow underneath.
        QColor cutout = window;
        cutout.setAlpha(255);
        lp.setPen(QPen(cutout, qMax(1.0, L * 0.08) * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        lp.setBrush(cutout);
        lp.drawPath(outer);

        lp.setPen(Qt::NoPen);
        lp.setBrush(fill);
        lp.drawPath(outer.subtracted(mark));

        if (m_lock == Lock::Fault) {
            lp.setPen(QPen(dark ? QColor(255, 255, 255, 220) : QColor(0x5A, 0x00, 0x00), qMax(1.0, L * 0.06),
                           Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            lp.setBrush(Qt::NoBrush);
            lp.drawPath(outer);
        }
        lp.end();

        m_lockCache = pm;
        m_lockKeyLock = m_lock;
        m_lockKeySize = L;
        m_lockKeyDpr = dpr;
    }

    p.setOpacity(lockOpacity());
    p.drawPixmap(box.topLeft() - QPointF(pad, pad), m_lockCache);
}
