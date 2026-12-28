#include "include/ui/widget/SessionPanel.hpp"

#include <QPainter>
#include <QApplication>
#include <QPainterPath>
#include <QRegion>
#include "include/ui/setting/ThemeManager.hpp"
#include <cmath>
#include "include/ui/utils/MotionPrefs.h"

namespace {
    qreal dialExtent(const QRect &button,const QSize &size) {
        const int room=qMin(qMin(button.top(),size.height()-button.bottom()-1),qMin(button.left(),size.width()-button.right()-1));
        return qBound(0.,qreal(room)-2.,button.width()*.19);
    }
    QColor tint(QColor c, int alpha) { c.setAlpha(alpha); return c; }
    QColor mix(const QColor &from, const QColor &to, qreal weight) {
        return QColor::fromRgbF(from.redF() + (to.redF()-from.redF())*weight,
                                from.greenF() + (to.greenF()-from.greenF())*weight,
                                from.blueF() + (to.blueF()-from.blueF())*weight);
    }

    QFont textFont(const Noctwade::Layer &layer) {
        QFont font(NoctwadeFontFamily(layer.font));
        font.setPixelSize(64);
        font.setBold(true);
        return font;
    }

    QSize textBox(const Noctwade::Layer &layer) {
        const QFontMetrics fm(textFont(layer));
        return {qMax(48,fm.horizontalAdvance(layer.text))+12, fm.height()+6};
    }

    const QList<QPoint> &mapDots() {
        static const auto dots = [] {
            // Low-resolution continental silhouettes for a stylized dot-matrix, not a location service.
            const QList<QPolygon> coastlines{
                {{4,14},{9,9},{23,5},{34,7},{39,12},{36,17},{31,19},{28,24},{25,25},{27,32},{32,35},{30,37},{23,33},{17,29},{15,23},{10,20},{4,20}},
                {{35,5},{45,3},{51,4},{48,11},{43,14},{39,12}},
                {{31,35},{37,34},{46,39},{47,45},{43,50},{40,55},{36,62},{32,56},{33,50},{29,43}},
                {{48,23},{49,19},{54,18},{56,12},{59,11},{62,15},{60,19},{64,20},{61,25},{55,25},{53,28}},
                {{49,27},{61,27},{66,32},{65,38},{61,41},{59,49},{54,54},{51,49},{50,43},{45,38},{45,33}},
                {{60,21},{64,14},{70,13},{75,9},{83,10},{91,7},{104,10},{116,11},{121,15},{115,19},{104,22},{101,28},{95,33},{87,31},{83,36},{80,41},{75,34},{71,31},{69,36},{63,36},{64,29},{60,26}},
                {{86,34},{92,36},{96,42},{104,44},{103,47},{94,45},{90,42}},
                {{100,48},{107,45},{111,47},{115,52},{111,56},{104,54},{98,55},{96,52}},
                {{118,54},{121,51},{121,56},{116,59}}, {{65,45},{67,44},{67,49},{65,51}},
                {{105,25},{107,22},{107,26},{104,29}}
            };
            QRegion mask;
            for (const auto &coast : coastlines) mask |= QRegion(coast, Qt::WindingFill);
            QList<QPoint> result;
            for (int y = 2; y <= 62; y += 2)
                for (int x = 2; x <= 122; x += 2)
                    if (mask.contains({x, y})) result.append({x, y});
            return result;
        }();
        return dots;
    }
}

SessionPanel::SessionPanel(QWidget *parent, QWidget *button) : QWidget(parent), m_button(button) {
    m_button->setParent(this);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_clock.start();
    m_tick.setInterval(40);
    connect(&m_tick, &QTimer::timeout, this, [this, lastSkyStep=qint64(-1)]() mutable {
        if (!isVisible() || window()->isMinimized()) m_tick.stop();
        if (!isVisible() || window()->isMinimized()) return;
        if (!window()->isActiveWindow() && QApplication::activeModalWidget()) return;
        if (m_look.scene==Noctwade::Lake && m_look.effect==Noctwade::NoEffect && m_look.shape!=Noctwade::Machined) {
            const int w=pictureSize().width()/7+3;
            update(QRect(width()/2-w,height()/2,w*2,height()));
        } else if (m_look.scene==Noctwade::Night && m_look.shape!=Noctwade::Machined && m_look.effect==Noctwade::NoEffect) {
            const auto moon=buttonRect();
            const int horizon=moon.center().y()+moon.height()*41/100;
            update(QRect(moon.center().x()-124,horizon-4,248,105));
            // A slower, independent cadence for the sky, which used to stay completely still.
            const auto skyStep=m_clock.elapsed()/160;
            if (skyStep!=lastSkyStep) {
                lastSkyStep=skyStep;
                update(QRect(0,0,width(),horizon*2/3+5));
            }
        } else update();
    });
}

void SessionPanel::setPreviewPaused(bool pause) {
    if (pause == (m_pausedAt >= 0)) return;
    if (pause) {
        m_pausedAt = m_clock.elapsed();
        m_tick.stop();
    } else {
        m_pausedDuration += m_clock.elapsed() - m_pausedAt;
        m_pausedAt = -1;
    }
    update();
}

void SessionPanel::setLook(const Noctwade::Look &look) {
    const bool sceneChanged = !m_look.surface.isValid() || look.scene != m_look.scene;
    const bool inkChanged = look.scene == Noctwade::Night && (sceneChanged || m_night.isNull() || look.accent != m_look.accent || look.surface != m_look.surface);
    if (sceneChanged || inkChanged || look.sceneOpacity != m_look.sceneOpacity || look.fit != m_look.fit ||
        look.focus != m_look.focus || look.zoom != m_look.zoom || look.background.image.cacheKey() != m_look.background.image.cacheKey() ||
        look.accent != m_look.accent || look.surface != m_look.surface || look.shape != m_look.shape ||
        look.buttonPosition != m_look.buttonPosition || look.buttonSize != m_look.buttonSize || look.glow != m_look.glow || look.vignette != m_look.vignette) m_backdrop = {};
    m_look = look;
    if (inkChanged) rebuildNight();
    if (sceneChanged) {
        static const QStringList images{"orbit", "ink", "dusk", "aurora", "lake"};
        const int index = look.scene - Noctwade::Orbit;
        m_art = index >= 0 && index < images.size() ? QPixmap(":/noctwade/" + images.at(index) + ".jpg") : QPixmap();
    }
    setMinimumHeight(94);
    positionButton();
    update();
}

QRect SessionPanel::artArea() const { return rect().adjusted(9, 9, -9, -9); }

QRect SessionPanel::place(const QSize &size, QPoint anchor) const {
    const QRect a = artArea();
    return {a.topLeft() + QPoint(qRound(qMax(0, a.width() - size.width()) * anchor.x()/100.0),
                                 qRound(qMax(0, a.height() - size.height()) * anchor.y()/100.0)), size};
}

QPoint SessionPanel::anchorFor(const QRect &area, const QSize &item, const QPoint &topLeft) {
    const auto offset = topLeft - area.topLeft();
    const auto axis = [](int travel, int v) { return travel <= 0 ? 50 : qBound(0, qRound(v * 100.0 / travel), 100); };
    return {axis(area.width() - item.width(), offset.x()), axis(area.height() - item.height(), offset.y())};
}

QRect SessionPanel::buttonRect() const {
    const auto area = artArea();
    int w = qMin(m_look.buttonSize, qMax(1, area.width()));
    if (Noctwade::buttonSize(m_look.shape, w).height() > area.height()) w = qMax(1, area.height());
    if (m_look.scene==Noctwade::Lake && m_look.shape==Noctwade::Circle) {
        if (m_button->property("landscapeOnly").toBool()) {
            const int diameter=qRound(qMin(width()*.24,height()*.256))+10;
            return place(QSize(diameter,diameter),QPoint(50,42));
        }
        // Clear the shoreline even in a short catalogue tile.
        w=qMin(w,qRound(qMin(width()*.36,height()*.39)));
    }
    if (m_look.shape==Noctwade::Machined || m_look.shape==Noctwade::Eclipse)
        w=qMin(w,qRound(qMin(width(),height())*.69));
    // Keep the sun proportionate on short or very wide landscape previews.
    if(m_look.scene==Noctwade::Ink && m_look.shape==Noctwade::Sun)
        w=qMin(w,qMax(1,qRound(qMin(height()*.395,width()*.30)*m_look.buttonSize/156.)));
    return place(Noctwade::buttonSize(m_look.shape,w),m_look.buttonPosition);
}

QSize SessionPanel::layerSize(int index) const {
    const auto &layer = m_look.layers.at(index);
    const auto area = artArea();
    const QSize box(qMax(1, area.width()*layer.size/100), qMax(1, area.height()*layer.size/100));
    const auto source = layer.isText() ? textBox(layer) : layer.art.image.size();
    const auto size = source.scaled(box, Qt::KeepAspectRatio).expandedTo({1,1});
    const auto rotated = QTransform().rotate(layer.angle).mapRect(QRectF({},size)).size();
    const qreal factor = qMin(1., qMin(area.width()/rotated.width(), area.height()/rotated.height()));
    return (size * qMax(0.,factor)).expandedTo({1,1});
}

QRect SessionPanel::layerRect(int index) const {
    const auto &layer = m_look.layers.at(index);
    const auto box = QTransform().rotate(layer.angle).mapRect(QRectF({},layerSize(index)));
    return place(box.size().toSize(), layer.position);
}

void SessionPanel::showSelection(int index) { m_selection = index; update(); }

void SessionPanel::positionButton() { m_button->setGeometry(buttonRect()); }
void SessionPanel::resizeEvent(QResizeEvent *) { positionButton(); }

void SessionPanel::rebuildNight() {
    QImage ink(QStringLiteral(":/noctwade/night.png"));
    if (ink.isNull()) return;
    ink = ink.convertToFormat(QImage::Format_Grayscale8);
    QList<QRgb> ramp;
    const auto sky = mix(QColor("#83b1c7"), m_look.accent, .24);
    for (int i = 0; i < 256; ++i) ramp << mix(m_look.surface, sky, qMin(1.0, i * .0068)).rgb();
    ink.reinterpretAsFormat(QImage::Format_Indexed8);
    ink.setColorTable(ramp);
    m_night = QPixmap::fromImage(ink.convertToFormat(QImage::Format_RGB32));
}

bool SessionPanel::editable(int index) const {
    return index<0 || (index<m_look.layers.size() && !m_look.layers.at(index).hidden && !m_look.layers.at(index).locked);
}

QSize SessionPanel::pictureSize() const {
    const QSize source=m_art.isNull() ? m_look.background.image.size() : m_art.size();
    if (source.isEmpty()) return size();
    if (m_look.scene==Noctwade::Lake && m_look.fit==Noctwade::Cover) {
        const int h=qMax(height(),qRound(width()*.55));
        return QSize(qMax(width(),qRound(h*1.14)),h)*(m_look.zoom/100.);
    }
    return (m_look.fit == Noctwade::Stretch ? size()
        : source.scaled(size(), m_look.fit == Noctwade::Cover ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio)) * (m_look.zoom / 100.);
}

QPoint SessionPanel::panOffset(QPoint pixels) const {
    const auto travel=size()-pictureSize();
    return {travel.width() ? qRound(100.*pixels.x()/travel.width()) : 0,
            travel.height() ? qRound(100.*pixels.y()/travel.height()) : 0};
}

void SessionPanel::paintScenery(QPainter &p) {
    p.fillRect(rect(), m_look.surface);
    const auto accent = m_look.accent;
    p.save();
    p.setOpacity(m_look.sceneOpacity / 100.0);
    const auto button = buttonRect();
    if (m_look.scene == Noctwade::Night && !m_night.isNull()) {
        const int horizon = button.center().y() + button.height()*41/100;
        const int h = qMax(240, qRound(width()*.65));
        const QRect view(0, horizon-h*228/360, width(), h);
        p.drawPixmap(view, m_night);
        QLinearGradient fade(0, view.top(), 0, view.bottom());
        fade.setColorAt(0, m_look.surface); fade.setColorAt(.21, tint(m_look.surface,0));
        fade.setColorAt(.83, tint(m_look.surface,0)); fade.setColorAt(1, m_look.surface);
        p.fillRect(view, fade);
    } else if (m_look.scene == Noctwade::Grid || m_look.scene == Noctwade::Scanlines) {
        const bool lines = m_look.scene == Noctwade::Scanlines;
        const int step = lines ? 4 : 20;
        p.setPen(tint(accent, lines ? 33 : 37));
        for (int y = step; y < height(); y += step) p.drawLine(0,y,width(),y);
        if (!lines) for (int x = step; x < width(); x += step) p.drawLine(x,0,x,height());
        QLinearGradient fade(0, 0, 0, height());
        fade.setColorAt(0, tint(accent, 0)); fade.setColorAt(1, tint(accent, lines ? 28 : 23));
        p.fillRect(rect(), fade);
    } else if (m_look.scene == Noctwade::Map) {
        // Leave the command its own row, without drawing the continents through it.
        auto area = artArea();
        if (button.top() > height()/2) area.setBottom(button.top()-7);
        else if (button.bottom() < height()/2) area.setTop(button.bottom()+7);
        const qreal scale = qMin(area.width()/124.0, area.height()/64.0);
        p.translate(area.center().x() - 62*scale, area.center().y() - 32*scale);
        p.scale(scale, scale);
        for (const auto &dot : mapDots()) {
            const int brightness = 134 + (dot.x()*53 + dot.y()*31) % 87;
            p.fillRect(QRectF(dot.x(), dot.y(), .87, .87), tint(accent, brightness));
        }
        // Keep the phosphor point aligned to the original map grid.
        p.fillRect(QRectF(53.8,17.8,5.4,5.4), tint(accent,39));
        p.fillRect(QRectF(55,19,3,3), accent);
    } else if (!m_art.isNull() || (m_look.scene == Noctwade::Image && !m_look.background.image.isNull())) {
        const auto &art = m_look.background.image;
        const QSize fit=pictureSize();
        const QRect target(QPoint((width()-fit.width())*m_look.focus.x()/100, (height()-fit.height())*m_look.focus.y()/100), fit);
        if (m_art.isNull()) p.drawImage(target, art);
        else {
            p.drawPixmap(target, m_art);
            QLinearGradient fade(0,0,0,height());
            fade.setColorAt(0,m_look.surface);
            fade.setColorAt(.15,tint(m_look.surface,0));
            fade.setColorAt(.81,tint(m_look.surface,0));
            fade.setColorAt(1,m_look.surface);
            p.fillRect(rect(),fade);
        }
    }
    p.restore();
    if (m_look.vignette) {
        QRadialGradient edge(QRectF(rect()).center(),qMax(width(),height())*.69);
        edge.setColorAt(.27,tint(m_look.surface,0)); edge.setColorAt(.78,tint(m_look.surface,86));
        edge.setColorAt(1,tint(m_look.surface,170));
        p.fillRect(rect(),edge);
    }
    if (m_look.shape==Noctwade::Machined) {
        p.save();
        p.translate(QRectF(button).center());
        const qreal radius=button.width()*.5;
        const qreal extent=dialExtent(button,size());
        if (extent>7) {
            p.setPen(QPen(tint(accent,45),.8));
            p.drawEllipse(QPointF(),radius+extent*.35,radius+extent*.35);
            for(int i=0;i<60;++i) {
                p.setPen(QPen(tint(accent,i%5 ? 74 : 193),i%5 ? .85 : 1.4));
                p.drawLine(QPointF(0,-radius-extent*(i%5 ? .79 : .55)),QPointF(0,-radius-extent));
                p.rotate(6);
            }
        }
        p.restore();
    }
    if (m_look.glow && m_look.shape==Noctwade::Eclipse) {
        const qreal r=button.width()*.5-2;
        QRadialGradient corona(QRectF(button).center(),r*1.6);
        corona.setColorAt(0,tint(accent,0));
        corona.setColorAt(.60,tint(accent,0));
        corona.setColorAt(.625,tint(accent,178));
        corona.setColorAt(.644,tint(accent,87));
        corona.setColorAt(.70,tint(accent,37));
        corona.setColorAt(.82,tint(accent,12));
        corona.setColorAt(1,tint(accent,0));
        p.fillRect(rect(),corona);
    } else if (m_look.glow) {
        const auto r = qMax(button.width(),button.height())*.86;
        QRadialGradient halo(button.center(), r);
        halo.setColorAt(0, tint(accent,90)); halo.setColorAt(.56, tint(accent,45)); halo.setColorAt(1, tint(accent,0));
        p.fillRect(rect(),halo);
        if (m_look.scene==Noctwade::Night && button.top()<r*.55) {
            QLinearGradient feather(0,0,0,qMax(3,qMin(button.top(),30)));
            feather.setColorAt(0,m_look.surface);feather.setColorAt(1,tint(m_look.surface,0));
            p.fillRect(rect(),feather);
        }
    }
}

void SessionPanel::paintEffect(QPainter &p, qreal seconds) {
    using namespace Noctwade;
    const auto accent = m_look.accent;
    if (m_look.scene == Lake && m_look.fit==Cover && m_look.zoom==100 && m_look.focus==QPoint(50,50)) {
        // Reflection belongs to the photograph, not to the draggable button.
        const auto size=pictureSize();
        const qreal shore=height()*.5+size.height()*.11;
        p.save();
        p.setOpacity(m_look.sceneOpacity*.01);
        p.setPen(Qt::NoPen);
        for (int i=0;i<83;++i) {
            const qreal depth=((i*43)%83)/83.;
            const qreal phase=i*2.7+seconds*(1.1+.08*(i%9));
            const qreal dx=(((i*97)%113)/113.-.5)*.19 + .009*std::sin(phase);
            const qreal alpha=(1.-depth)*(.5+.5*std::cos(phase));
            p.setBrush(tint(accent,qRound(99*alpha)));
            p.drawEllipse(QPointF(width()*.5+size.width()*dx,shore+depth*size.height()*.23),
                          size.width()*(.003+.013*alpha),.62);
        }
        p.restore();
    }
    if (m_look.scene == Night) {
        const auto button = buttonRect();
        const int horizon = button.center().y()+button.height()*41/100;
        const auto moon = button.center();
        p.setOpacity(m_look.sceneOpacity / 100.);
        for (int i = 0; i < 128; ++i) {
            const int x = (i*193+i*i*31+79) % width();
            const int y = (i*149+i*i*9+31) % qMax(1,horizon*2/3);
            const int bright = 48 + int(29 * std::sin(i*1.71 + seconds * (.45+.07*(i%9))));
            p.setPen(tint(accent,bright));
            p.drawPoint(x,y);
            if (i%9 == 0) {
                p.drawLine(x-2,y,x+2,y); p.drawLine(x,y-2,x,y+2);
                p.setPen(tint(accent,bright+90)); p.drawPoint(x,y);
            }
        }
        for (int i = 0; i < 113; ++i) {
            const int depth = (i*i*23 + 31*i + 5) % 89;
            const double phase = i * 1.917 + seconds * (1.1 + (i%3)*.1);
            const double x = moon.x() + ((i*73+3)%101 - 50) * (1.13 + depth*.006) + 4*std::sin(phase);
            const double amount = (1-std::abs(x-moon.x())/96.) * (1-depth/91.) * (.55+.45*std::cos(phase));
            p.setPen(tint(accent,int(191*amount)));
            const int len = 2 + int(16*amount);
            p.drawLine(int(x)-len, horizon+depth, int(x)+len, horizon+depth);
        }
        p.setOpacity(1);
    }
    if (m_look.effect == NoEffect) return;
    p.setOpacity(m_look.intensity/100.);
    if (m_look.effect == Waves) {
        // Hermite spans share position and slope at every join, even in a wide window.
        const qreal time=seconds*m_look.waveSpeed/100.;
        const qreal center=QRectF(buttonRect()).center().y();
        const qreal amplitude=qMin(height()*.26,width()*.16);
        constexpr int spans=12;
        const qreal dx=width()/qreal(spans);
        p.setBrush(Qt::NoBrush);
        for (int i=0;i<32;++i) {
            const qreal phase=i/31.-.5;
            const qreal offset=phase*.83+.16*std::sin(time*.53);
            p.setPen(QPen(tint(accent,104+qRound(60*std::abs(phase))),.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            QPainterPath ribbon;
            QPointF previous;
            for(int j=0;j<=spans;++j) {
                const qreal u=j/qreal(spans);
                const qreal a=u*8.4-time*.83+offset;
                const qreal b=u*5.2+time*.49;
                const qreal y=center+amplitude*(.31*std::sin(b)+phase*1.6*std::sin(a));
                const qreal tangent=amplitude*(.31*5.2*std::cos(b)+phase*1.6*8.4*std::cos(a))/(3*spans);
                const QPointF point(j*dx,y),handle(dx/3,tangent);
                if(j==0)ribbon.moveTo(point);
                else ribbon.cubicTo(previous,point-handle,point);
                previous=point+handle;
            }
            p.drawPath(ribbon);
        }
        p.setOpacity(1);
        return;
    }
    if (m_look.effect == Meteors && seconds>0) {
        // Stagger the streaks so a new one appears roughly every two seconds.
        for (int i=0;i<5;++i) {
            const double cycle=seconds/9.7+i*.2;
            const double t=(cycle-std::floor(cycle))*(5.2+i*.35);
            if (t>=1) continue;
            const int seed=(i*41+int(cycle)*71)%101;
            const QPointF head(width()*(.56+.006*seed-.62*t),height()*(.045+.004*((seed*37)%101)+.38*t));
            const QPointF tail=head+QPointF(width()*.24,-height()*.147);
            p.setOpacity(m_look.intensity*.01*std::sin(t*3.141593));
            QLinearGradient trail(head,tail);
            trail.setColorAt(0,Qt::white); trail.setColorAt(.28,tint(accent,180)); trail.setColorAt(1,tint(accent,0));
            p.setPen(QPen(QBrush(trail),1.6)); p.drawLine(tail,head);
            QRadialGradient flare(head,10); flare.setColorAt(0,Qt::white); flare.setColorAt(.26,tint(accent,159)); flare.setColorAt(1,tint(accent,0));
            p.setPen(Qt::NoPen); p.setBrush(flare); p.drawEllipse(head,10,10);
            p.setBrush(Qt::white); p.drawEllipse(head,1.9,1.9);
        }
        p.setOpacity(m_look.intensity/100.);
    }
    if (m_look.effect == Raster) {
        p.setPen(tint(Qt::black,170));
        for (int y = 0; y < height(); y += 3) p.drawLine(0,y,width(),y);
    } else {
        const bool rain = m_look.effect == Rain;
        for (int i=0; i<128; ++i) {
            const double phase = i*5.7 + seconds*.8;
            const auto travel = (m_look.effect == Stardust || m_look.effect == Meteors) ? 0. : seconds * (rain ? 220 : 18) * (1+.17*(i%7));
            const auto y = std::fmod((i*797+23)%1009 / 1009. * height()+travel, height()+16.)-8;
            const auto x = (i*179+131)%997 / 997. * width() + (rain ? -y*.27 : 6*std::sin(phase));
            const QPointF pt(x<0 ? x+width() : x, y);
            const qreal size = rain ? .6+.28*(i%5) : .42+.16*(i%5);
            const auto color = tint((m_look.effect == Stardust || m_look.effect == Meteors) ? accent : QColor(Qt::white), 137+int(103*std::cos(phase)));
            if (rain) { p.setPen(color); p.drawLine(pt,pt+QPointF(-2.7*size,10*size)); }
            else { p.setPen(Qt::NoPen); p.setBrush(color); p.drawEllipse(pt,size,size); }
        }
    }
    p.setOpacity(1);
}

void SessionPanel::paintImages(QPainter &p) {
    for (int i = 0; i < m_look.layers.size(); ++i) {
        const auto &layer = m_look.layers.at(i);
        if (layer.hidden) continue;
        p.save();
        p.setOpacity(layer.opacity / 100.0);
        p.translate(QRectF(layerRect(i)).center());
        p.rotate(layer.angle);
        if (layer.mirror) p.scale(-1,1);
        QRectF box({},layerSize(i));
        box.moveCenter({});
        if (layer.isText()) {
            const auto natural = textBox(layer);
            p.scale(box.width()/natural.width(),box.height()/natural.height());
            QRectF line({},natural);
            line.moveCenter({});
            p.setFont(textFont(layer));
            p.setPen(QColor(0,0,0,145));
            if (layer.shadow) p.drawText(line.translated(1,3),Qt::AlignCenter|Qt::TextSingleLine,layer.text);
            p.setPen(layer.color);
            p.drawText(line,Qt::AlignCenter|Qt::TextSingleLine,layer.text);
        } else p.drawImage(box, layer.art.image);
        p.restore();
    }
}

void SessionPanel::paintEvent(QPaintEvent *) {
    if (size().isEmpty()) return;
    const auto dpr = devicePixelRatioF();
    if (m_backdrop.isNull() || m_backdrop.size()!=size()*dpr || m_backdrop.devicePixelRatio()!=dpr) {
        m_backdrop = QPixmap(size()*dpr);
        m_backdrop.setDevicePixelRatio(dpr);
        QPainter ink(&m_backdrop);
        ink.setRenderHint(QPainter::Antialiasing);
        ink.setRenderHint(QPainter::SmoothPixmapTransform);
        paintScenery(ink);
    }
    const auto origin=m_button->property("sessionOrigin");
    const bool timing=m_look.shape==Noctwade::Machined && origin.isValid();
    const bool motion = MotionPrefs::enabled() && !window()->isMinimized() && (timing || m_look.scene==Noctwade::Night ||
        (m_look.scene==Noctwade::Lake && m_look.fit==Noctwade::Cover && m_look.zoom==100 && m_look.focus==QPoint(50,50)) ||
        (m_look.effect != Noctwade::NoEffect && m_look.effect != Noctwade::Raster && m_look.intensity));
    if (m_pausedAt < 0 && isVisible() && !window()->isMinimized() && (motion || timing)) {
        const int interval=!motion ? 1000 : m_look.effect==Noctwade::Waves ? 16 : 40;
        if (m_tick.interval()!=interval) m_tick.setInterval(interval);
        if (!m_tick.isActive()) m_tick.start();
    } else m_tick.stop();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (!m_embedded && m_look.radius) {
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()), m_look.radius, m_look.radius);
        p.setClipPath(frame);
    }
    p.drawPixmap(0,0,m_backdrop);
    const qint64 paused = m_pausedDuration + (m_pausedAt < 0 ? 0 : m_clock.elapsed() - m_pausedAt);
    paintEffect(p,motion ? (m_clock.elapsed()-paused)/1000. : 0.);
    if (timing) {
        const auto button=buttonRect();
        const auto extent=dialExtent(button,size());
        const auto radius=button.width()*.5;
        const auto track=radius+extent*.35;
        QElapsedTimer now;now.start();
        const auto ms=qMax<qint64>(0,now.msecsSinceReference()-origin.toLongLong()-paused);
        const qreal degrees=(motion ? ms%60000*.006 : (ms/1000)%60*6.);
        p.save();
        p.translate(QRectF(button).center());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(tint(m_look.accent,184),1.6,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(-track,-track,track*2,track*2),90*16,-qRound(degrees*16));
        p.rotate(degrees);
        p.setPen(QPen(m_look.accent,2.4,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(0,-track),QPointF(0,-radius-extent));
        p.setBrush(m_look.accent);p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0,-track),3.,3.);
        p.restore();
    }
    paintImages(p);
    if (m_look.frameArt) {
        p.setBrush(Qt::NoBrush);
        p.setPen(tint(m_look.accent,98));
        const int radius=qMax(0,m_look.radius-3);
        p.drawRoundedRect(QRectF(rect()).adjusted(4,4,-4,-4),radius,radius);
        const auto corner=[&](int x,int y,int dx,int dy) {
            p.fillRect(QRect(x+(dx<0 ? -12 : 0),y,13,1),tint(m_look.accent,205));
            p.fillRect(QRect(x,y+(dy<0 ? -12 : 0),1,13),tint(m_look.accent,205));
        };
        corner(9,9,1,1); corner(width()-10,9,-1,1); corner(9,height()-10,1,-1); corner(width()-10,height()-10,-1,-1);
    }
    if (m_selection == -1 || (m_selection >= 0 && m_selection < m_look.layers.size() && editable(m_selection))) {
        const auto area = (m_selection == -1 ? buttonRect() : layerRect(m_selection)).adjusted(-3,-3,3,3);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(tint(m_look.accent,150),1,Qt::DashLine));
        if(m_selection==-1 && (m_look.shape==Noctwade::Sun || m_look.shape==Noctwade::Circle || m_look.shape==Noctwade::Machined || m_look.shape==Noctwade::Eclipse)) p.drawEllipse(area);
        else p.drawRect(area);
        for (const auto corner : {area.topLeft(), area.topRight(), area.bottomLeft(), area.bottomRight()}) {
            p.fillRect(QRect(corner-QPoint(3,3), QSize(7,7)), QColor("#ffffff"));
        }
    }
}
