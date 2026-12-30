#include "include/ui/widget/SessionDial.hpp"
#include "include/ui/widget/ThemeWorkspace.hpp"
#include "include/ui/widget/ConnectionSwitch.hpp"
#include "include/ui/widget/ElidingLabel.hpp"
#include "include/ui/widget/SessionPanel.hpp"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/setting/ThemeManager.hpp"
#include <QCoreApplication>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QToolTip>
#include <QTimer>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
void SessionDial::paintEvent(QPaintEvent *) {
    QPainter p(this);
    draw(p,rect(),text(),face,pixels,ink,accent,alignment().testFlag(Qt::AlignLeft));
}

void SessionDial::draw(QPainter &p,QRect area,const QString &value,int face,int pixels,QColor ink,QColor accent,bool left) {
    if (area.isEmpty() || value.isEmpty()) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    if ((face==SerifDial || face==OrbitDial) && value.count(':')==2) {
        // Stable digit slots, including sessions longer than 99 hours.
        const bool paper=face==SerifDial;
        const auto hours=value.section(':',0,0);
        const double width=(hours.size()+2)*61.+34+(paper ? 125 : 132);
        const double scale=std::min({pixels/100.,area.height()/110.,(area.width()-4)/width});
        if (scale<=0) {p.restore();return;}
        p.translate(area.x()+(left ? 2 : (area.width()-width*scale)/2),area.y()+area.height()/2.);
        p.scale(scale,scale);
        QFont font(paper ? QStringLiteral("Cambria") : NoctwadeFontFamily(Sans));
        font.setWeight(paper ? QFont::Normal : QFont::Medium);
        auto number=[&](const QString &text,int size,double step,double centerY,QColor color) {
            font.setPixelSize(size);
            p.setFont(font);p.setPen(color);
            const QFontMetricsF metrics(font);
            const double baseline=centerY-metrics.tightBoundingRect("0").center().y();
            for (auto digit:text) {
                p.drawText(QPointF((step-metrics.horizontalAdvance(digit))/2,baseline),QString(digit));
                p.translate(step,0);
            }
        };
        number(hours,98,61,0,ink);
        p.setPen(Qt::NoPen);p.setBrush(accent);
        for (int y:{-16,16}) {
            if (paper) p.drawPolygon(QPolygonF{{17.,y-7.},{23.,double(y)},{17.,y+7.},{11.,double(y)}});
            else p.drawEllipse(QPointF(17,y),5.,5.);
        }
        p.translate(34,0);
        number(value.section(':',1,1),98,61,0,ink);
        const auto seconds=value.right(2);
        if (paper) {
            // A small vermilion seconds register with a moving rule.
            p.translate(27,0);
            auto faint=accent;faint.setAlpha(63);
            p.fillRect(QRectF(0,34,94,4),faint);
            p.fillRect(QRectF(0,34,94.*seconds.toInt()/60,4),accent);
            number(seconds,76,47,-8,accent);
        } else {
            p.translate(75,0);
            auto haze=accent;haze.setAlpha(28);
            auto track=accent;track.setAlpha(62);
            p.setPen(QPen(track,4));p.setBrush(haze);p.drawEllipse(QPointF(),48,48);
            const int tick=seconds.toInt();
            p.setBrush(Qt::NoBrush);p.setPen(QPen(accent,5,Qt::SolidLine,Qt::RoundCap));
            p.drawArc(QRectF(-48,-48,96,96),90*16,-tick*96);
            p.save();p.rotate(tick*6);p.setPen(Qt::NoPen);p.setBrush(ink);
            p.drawEllipse(QPointF(0,-48),6,6);p.restore();
            p.translate(-32,0);number(seconds,49,32,0,accent);
        }
        p.restore();return;
    }
    const int digits=int(value.size())-value.count(':');
    const double units=digits*.62+value.count(':')*.37;
    const double em=qMin(double(pixels),qMin(area.height()*.91,(area.width()-4)/units));
    if (em<1) { p.restore(); return; }
    p.translate(area.left()+(left ? 2 : (area.width()-units*em)/2.),area.top()+(area.height()-em)/2.);
    p.scale(em/100,em/100);
    QFont f(NoctwadeFontFamily(face==Classic ? Sans : Mono));
    if (face==Classic) f.setWeight(QFont::Light);
    f.setPixelSize(face==SplitFlap ? 79 : 96);
    p.setFont(f);
    const auto lit=face==Classic || face==SerifDial ? ink : accent;
    for (QChar c : value) {
        if (c==':') {
            p.setPen(Qt::NoPen);p.setBrush(face==SplitFlap ? accent : lit);
            for(int y : {35,65}) p.drawEllipse(QPointF(18,y),5,5);
            p.translate(37,0);continue;
        }
        const int digit=qBound(0,c.digitValue(),9);
        if (face==Segments) {
            static constexpr int masks[]={63,6,91,79,102,109,125,7,127,111};
            static const QLineF segments[]={{14,11,48,11},{52,16,52,45},{52,55,52,84},{14,89,48,89},{10,55,10,84},{10,16,10,45},{14,50,48,50}};
            for(int k=0;k<7;++k) {
                auto color=lit; if (!(masks[digit]&(1<<k))) color.setAlpha(26);
                p.setPen(QPen(color,7,Qt::SolidLine,Qt::RoundCap));p.drawLine(segments[k]);
            }
        } else if (face==Matrix) {
            static constexpr int dots[][7]={{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
            p.setPen(Qt::NoPen);p.setBrush(lit);
            for(int y=0;y<7;y++) for(int x=0;x<5;x++) if(dots[digit][y]&(16>>x)) p.drawRect(QRectF(4+x*11,12+y*11,9,9));
        } else {
            if (face==SplitFlap) {
                auto plate=accent;plate.setAlpha(38);p.setBrush(plate);p.setPen(Qt::NoPen);
                p.drawRoundedRect(QRectF(2,5,58,90),9,9);p.setBrush(Qt::NoBrush);
            }
            p.setPen(ink);
            const QString glyph(c);
            const auto bounds=QFontMetricsF(f).tightBoundingRect(glyph);
            p.drawText(QPointF(31,50)-bounds.center(),glyph);
            if(face==SplitFlap){p.setPen(QPen(QColor(0,0,0,83),2));p.drawLine(2,50,60,50);}
        }
        p.translate(62,0);
    }
    p.restore();
}

namespace {
// A small bitmap wordmark, independent of the platform's installed fonts.
class TerminalWordmark final : public QWidget {
public:
    explicit TerminalWordmark(QWidget *parent) : QWidget(parent) {
        setAccessibleName(QStringLiteral("NOCTWADE"));
        setMinimumHeight(28);
        blink.setInterval(545);
        connect(&blink,&QTimer::timeout,this,[this]{
            if (!isVisible() || window()->isMinimized() || !MotionPrefs::enabled()) {
                blink.stop(); lit=true;
            } else lit=!lit;
            update(cursorRect);
        });
    }
    void paintEvent(QPaintEvent *) override {
        static constexpr quint8 letters[][7] = {
            {17,25,25,21,19,19,17}, {14,17,17,17,17,17,14}, {15,16,16,16,16,16,15},
            {31,4,4,4,4,4,4}, {17,17,17,21,21,27,17}, {14,17,17,31,17,17,17},
            {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}
        };
        QPainter painter(this);
        const auto color = palette().color(QPalette::Link);
        const int unit = qBound(2,qMin(width()/53,height()/8),8);
        painter.translate(0,(height()-7*unit)/2);
        for (int i=0; i<8; ++i) for (int y=0; y<7; ++y) for (int x=0; x<5; ++x) {
            if (!(letters[i][y] & (16>>x))) continue;
            const QRect pixel((6*i+x)*unit,y*unit,unit,unit-1);
            painter.fillRect(pixel,color);
        }
        cursorRect=QRect(48*unit,(height()-7*unit)/2+6*unit,4*unit,unit-1);
        if (lit) painter.fillRect(48*unit,6*unit,4*unit,unit-1,color);
        if (!blink.isActive() && isVisible() && !window()->isMinimized() && MotionPrefs::enabled()) blink.start();
    }
private:
    QTimer blink;
    bool lit=true;
    QRect cursorRect;
    void hideEvent(QHideEvent *) override {
        blink.stop();lit=true;
    }
};
    // Delta in global coordinates, independent of the moving seam and DPI.
    class Seam final : public QWidget {
    public:
        Seam(Workspace *host, Workspace::Part part, const QString &name) : QWidget(host), view(host), kind(part) {
            setCursor(kind==Workspace::Journal ? Qt::SizeVerCursor : Qt::SizeHorCursor);
            setAccessibleName(name);
            setToolTip(name+QStringLiteral(" · ")+QCoreApplication::translate("ThemeStudio","Double-click to reset"));
            setFocusPolicy(Qt::TabFocus);
        }
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            const bool vertical=kind!=Workspace::Journal;
            const bool hot=down || underMouse();
            if (!hot) return;
            QColor c=palette().link().color();
            c.setAlpha(215);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(c,2,Qt::SolidLine,Qt::RoundCap));
            const auto v=(vertical ? QPoint(0,1) : QPoint(1,0))*14;
            p.drawLine(rect().center()-v,rect().center()+v);
        }
        void enterEvent(QEnterEvent *) override { update(); }
        void leaveEvent(QEvent *) override { update(); }
        void mousePressEvent(QMouseEvent *e) override {
            if (e->button()!=Qt::LeftButton) return;
            down=true; origin=e->globalPosition().toPoint(); original=view->look(); update();
        }
        void mouseMoveEvent(QMouseEvent *e) override {
            if (down && (e->buttons() & Qt::LeftButton)) change(original,e->globalPosition().toPoint()-origin);
        }
        void mouseReleaseEvent(QMouseEvent *) override { down=false; original={}; update(); }
        void mouseDoubleClickEvent(QMouseEvent *e) override {
            if (e->button()!=Qt::LeftButton) return;
            down=false;
            auto next=view->look();
            const auto base=preset(next.base);
            if (kind==Workspace::Journal) next.logHeight=base.logHeight;
            else if (kind==Workspace::Details) next.infoWidth=base.infoWidth;
            else if (next.sidebar) next.navWidth=base.navWidth;
            else next.split=base.split;
            view->setLook(next);
        }
        void keyPressEvent(QKeyEvent *e) override {
            const auto dir = e->key()==Qt::Key_Left || e->key()==Qt::Key_Up ? -1 : e->key()==Qt::Key_Down || e->key()==Qt::Key_Right ? 1 : 0;
            if (!dir) { QWidget::keyPressEvent(e); return; }
            change(view->look(),QPoint(dir,dir)*qMax(12,view->width()/100));
        }
    private:
        void change(Look next,QPoint delta) { view->resizePart(next,kind,delta); view->setLook(next); }
        Workspace *view;
        Workspace::Part kind;
        QPoint origin;
        Look original;
        bool down=false;
    };
}

Workspace::Workspace(QWidget *parent, StartStopButton *button, ConnectionSwitch *tunSwitch, ConnectionSwitch *proxySwitch)
    : QWidget(parent), preview(!button) {
    setObjectName("nwWorkspace");
    setMinimumSize(680,455);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    auto frame=[](QWidget *owner,const char *id) {
        auto *f=new QFrame(owner); f->setObjectName(QLatin1String(id)); return f;
    };
    sideNav=frame(this,"nwSideNav"); browser=frame(this,"nwBrowser");
    controls=frame(this,"nwControls"); footerHost=frame(this,"nwFooterHost");
    power=button ? button : new StartStopButton(controls);
    scene=new SessionPanel(controls,power);
    scene->setObjectName("nwStage");
    wordmark=new TerminalWordmark(controls);
    statusCard=frame(controls,"nwStatusCard");
    statusCard->setAttribute(Qt::WA_TransparentForMouseEvents);
    state=new ElidingLabel(statusCard); state->setTextFormat(Qt::PlainText); state->setObjectName("nwState");
    time=new SessionDial(statusCard); time->setObjectName("nwTime");
    readout=frame(controls,"nwReadout");
    pickServer=new QPushButton(controls);
    pickServer->setCursor(Qt::PointingHandCursor);
    modeStrip=new QWidget(controls);
    modeStrip->setObjectName("nwModes");
    tun=tunSwitch ? tunSwitch : new ConnectionSwitch(modeStrip);
    proxy=proxySwitch ? proxySwitch : new ConnectionSwitch(modeStrip);
    tun->setParent(modeStrip); proxy->setParent(modeStrip);
    tun->setText(QStringLiteral("TUN"));
    tun->setScene(QStringLiteral(":/noctwade/tunnel.png"));
    proxy->setScene(QStringLiteral(":/noctwade/relay.png"));
    columns=new Seam(this,Columns,QCoreApplication::translate("ThemeStudio","Resize panels"));
    journal=new Seam(this,Journal,QCoreApplication::translate("ThemeStudio","Journal height"));
    details=new Seam(this,Details,QCoreApplication::translate("ThemeStudio","Status column"));
    if (preview) {
        for (auto *w : findChildren<QWidget *>()) w->setFocusPolicy(Qt::NoFocus);
        power->setState(StartStopButton::State::Idle);
    }
}

void Workspace::setEmpty(bool empty) {
    if (emptySession == empty) return;
    emptySession = empty;
    layoutPanels();
}
void Workspace::setPage(bool servers) { serverPage=servers; layoutPanels(); }
void Workspace::setJournal(bool visible) { logOpen=visible; layoutPanels(); }
void Workspace::resizeEvent(QResizeEvent *) { layoutPanels(); }

void Workspace::setLook(const Look &look) {
    if (look.sidebar!=current.sidebar) serverPage=false;
    current=look;
    const bool crt=look.sidebar;
    readout->setStyleSheet(crt ? QStringLiteral("#nwReadout {border: none;}") : QString());
    controls->setProperty("nwTerminal",crt);
    for (auto *w : {tun,proxy}) {
        w->setCompact(crt);
        w->setMinimal(look.simpleSwitches);
        w->setCornerRadius(look.radius);
    }
    power->setLook(look,preview ? NoctwadePalette(look) : palette());
    scene->setEmbedded(crt || !preview);
    scene->setLook(look);
    layoutPanels();
}

void Workspace::updateClock(bool floating, int size) {
    const auto &s=current;
    const auto align=s.sidebar ? Qt::AlignLeft : Qt::AlignHCenter;
    for (auto *label : {state,time}) label->setAlignment(align|Qt::AlignVCenter);
    QString css=QStringLiteral("#nwTime {font-family: '%1'; font-size: %2px; font-weight: normal; letter-spacing: 0px;} "
                               "#nwState {font-size: %3px; letter-spacing: %4px;}")
                  .arg(NoctwadeFontFamily(Mono)).arg(size).arg(s.sidebar ? 14 : 15).arg(s.sidebar ? 1 : 0);
    if (!s.sidebar) css+=QStringLiteral("#nwState {font-weight:500;}");
    if (floating) {
        auto bg=s.surface;
        css+=QStringLiteral("#nwStatusCard {border-radius:%1px; background:rgba(%2,%3,%4,205); border:1px solid rgba(%5,%6,%7,65);}")
              .arg(qMax(3,s.radius)).arg(bg.red()).arg(bg.green()).arg(bg.blue())
              .arg(s.accent.red()).arg(s.accent.green()).arg(s.accent.blue());
    }
    if (statusCard->styleSheet()!=css) statusCard->setStyleSheet(css);
    static_cast<SessionDial *>(time)->configure(s,size);
    const int top=floating ? 6 : 1;
    state->setGeometry(0,top,statusCard->width(),18);
    const int inset=floating ? 13 : 0;
    time->setGeometry(inset,top+18,statusCard->width()-2*inset,statusCard->height()-top*2-18);
}

void Workspace::layoutPanels() {
    const auto &s=current;
    if (!s.surface.isValid()) return;
    const bool crt=s.sidebar, serversOnly=crt && serverPage, logs=crt && logOpen;
    const int gap=crt ? 10 : 0;
    const int widthAvailable=width()-gap;
    const int left=crt ? qMin(s.navWidth,widthAvailable-470)
                       : qBound(256,qRound(s.split*widthAvailable*.01),widthAvailable-284);
    const QRect a(0,0,left,height()), b(left+gap,0,widthAvailable-left,height());
    const bool flip=!crt && s.swap;
    const int seam=flip ? b.width() : left;
    columns->setGeometry(seam-(crt ? 0 : 5),0,10,height());
    sideNav->setVisible(crt);
    sideNav->setGeometry(a);
    journal->setVisible(logs); footerHost->setVisible(logs);
    const int logH=logs ? qMin(s.logHeight,qMax(MinLog,height()-352)) : 0;
    const int bodyH=height()-(logs ? logH+gap : 0);
    if (logs) {
        journal->setGeometry(b.x(),bodyH,b.width(),gap);
        footerHost->setGeometry(b.x(),bodyH+gap,b.width(),logH);
    }
    browser->setVisible(!crt || serversOnly);
    controls->setVisible(!serversOnly);
    browser->setGeometry(crt ? QRect(b.x(),0,b.width(),bodyH) : a.translated(flip ? b.width()+gap : 0,0));
    controls->setGeometry(flip ? 0 : b.x(),0,b.width(),bodyH);
    if (serverWidthChanged) serverWidthChanged(browser->width());
    wordmark->setVisible(crt); pickServer->setVisible(crt); details->setVisible(crt && !serversOnly);
    if (serversOnly) return;
    const bool bare = emptySession && !crt && s.scene==Lake && s.shape==Circle;
    statusCard->setVisible(!bare);
    readout->setVisible(!bare);
    modeStrip->setVisible(!bare);
    power->setProperty("landscapeOnly",bare);
    if (bare) {
        scene->setGeometry(controls->rect());
        power->update();
        return;
    }
    const int edge=qMin(s.padding+1,qMax(10,(b.width()-260)/2));
    const int v=qMin(bodyH<430 ? 9 : 18, qMax(7,edge*2/3));
    QRect content=controls->rect().adjusted(edge,v,-edge,-v);
    const int spacing=bodyH<450 ? 7 : 10;
    const int headerH=crt ? qBound(38,bodyH/8,76) : 0;
    if (crt) {
        wordmark->setGeometry(content.left(),content.top(),content.width(),headerH);
        content.setTop(content.top()+headerH+spacing);
    }
    const int modeH=crt ? qBound(34,s.modeHeight*2/3,bodyH<430 ? 42 : 62) : qMin(s.modeHeight,bodyH/6);
    const int bottom=content.bottom()+1;
    const int infoH=qBound(54,readout->sizeHint().height(),crt ? 109 : 111);
    if (!crt) {
        readout->setGeometry(content.left(),bottom-infoH,content.width(),infoH);
        content.setBottom(bottom-infoH-spacing-1);
    }
    modeStrip->setGeometry(content.left(),s.modesAbove ? content.top() : content.bottom()+1-modeH, content.width(),modeH);
    if (s.modesAbove) content.setTop(content.top()+modeH+spacing);
    else content.setBottom(content.bottom()-modeH-spacing);
    const int modeGap=10;
    const int half=(content.width()-modeGap)/2;
    int tunWidth=half, proxyWidth=content.width()-half-modeGap;
    if (s.simpleSwitches && !crt) {
        tunWidth=qMin(112,half);
        proxyWidth=qMin(content.width()-tunWidth-modeGap, qMax(226,proxy->fontMetrics().horizontalAdvance(proxy->text())+90));
    }
    const int modeX=(content.width()-modeGap-tunWidth-proxyWidth)/2;
    tun->setGeometry(modeX+(s.flipModes ? proxyWidth+modeGap : 0),0,tunWidth,modeH);
    proxy->setGeometry(modeX+(s.flipModes ? 0 : tunWidth+modeGap),0,proxyWidth,modeH);
    const int statWidth=crt ? qBound(167,content.width()*s.infoWidth/100,content.width()-206) : content.width();
    // Fit a full eight-digit time even when only a sliver of the dashboard is available.
    int fontSize=qBound(22,qMin(s.clockSize,(statWidth-8)*100/455),qMax(25,content.height()/4));
    if (crt) fontSize=qMin(fontSize,qMax(22,content.height()-infoH-96));
    const int clockH=24+fontSize*6/5;
    bool floating=s.clockOverArt && !crt;
    if (crt) {
        const int x=content.left();
        const int top=content.top()+qMax(0,(content.height()-(clockH+infoH+56))/2);
        statusCard->setGeometry(x,top+(s.statusBelow ? infoH+10 : 0),statWidth,clockH);
        readout->setGeometry(x,top+(s.statusBelow ? 0 : clockH+10),statWidth-8,infoH);
        pickServer->setGeometry(x,top+clockH+infoH+21,qMin(statWidth,pickServer->sizeHint().width()),31);
        details->setGeometry(b.x()+x+statWidth,content.y(),gap,content.height());
        scene->setGeometry(content.adjusted(statWidth+gap,0,0,0));
    } else {
        clockArea=content.adjusted(9,9,-9,-9).translated(controls->pos());
        if (floating) {
            scene->setGeometry(content);
            const QSize size(qMin(content.width()-16,qMax(166,fontSize*(s.dial==OrbitDial ? 57 : 46)/10+38)),clockH+10);
            const auto safe=scene->artArea();
            QRect plate(safe.x()+(safe.width()-size.width())*s.clockPosition.x()/100,
                        safe.y()+(safe.height()-size.height())*s.clockPosition.y()/100,size.width(),size.height());
            // Resolve overlap against the closest free edge; do not silently alter the saved position.
            const auto avoid=scene->buttonRect().adjusted(-9,-9,9,9);
            if (plate.intersects(avoid)) {
                QPoint best;
                int score=INT_MAX;
                for (auto point : {QPoint(plate.x(),avoid.top()-plate.height()), QPoint(plate.x(),avoid.bottom()+1),
                                   QPoint(avoid.left()-plate.width(),plate.y()), QPoint(avoid.right()+1,plate.y())}) {
                    const int distance=(plate.topLeft()-point).manhattanLength();
                    if (safe.contains(QRect(point,size)) && distance<score) { score=distance; best=point; }
                }
                if (score==INT_MAX) floating=false;
                else plate.moveTopLeft(best);
            }
            if (floating) statusCard->setGeometry(plate.translated(scene->pos()));
        }
        if (!floating) {
            if (!s.statusBelow && !s.modesAbove)
                content.adjust(0,qBound(0,(bodyH-510)/6,40),0,0);
            statusCard->setGeometry(content.left(),s.statusBelow ? content.bottom()-clockH+1 : content.top(),content.width(),clockH);
            if (s.statusBelow) content.setBottom(content.bottom()-clockH-spacing);
            else content.setTop(content.top()+clockH+spacing);
            scene->setGeometry(content.adjusted(-edge,0,edge,0));
        }
    }
    updateClock(floating,fontSize);
}

QRect Workspace::box(int part) const {
    if (part==Columns) return columns->geometry();
    if (part==Journal) return journal->isHidden() ? QRect() : journal->geometry();
    if (part==Details) return details->isHidden() ? QRect() : details->geometry();
    if (part==Browser) return current.sidebar ? sideNav->geometry() : browser->geometry();
    if (part==Clock) return statusCard->geometry().translated(controls->pos());
    if (part==Modes) return modeStrip->geometry().translated(controls->pos());
    const auto origin=scene->mapTo(this,QPoint());
    if (part==Backdrop) return QRect(origin,scene->size());
    if (part==PowerButton) return scene->buttonRect().translated(origin);
    if (part>=0 && part<current.layers.size()) return scene->layerRect(part).translated(origin);
    return {};
}

void Workspace::resizePart(Look &s,int part,QPoint delta) const {
    if (part==Columns && s.sidebar) s.navWidth=qBound(MinNav,s.navWidth+delta.x(),MaxNav);
    else if (part==Columns) s.split=qBound(MinSplit,s.split+qRound(delta.x()*(s.swap ? -100. : 100.)/(width()-(s.sidebar?10:0))),MaxSplit);
    else if (part==Journal) s.logHeight=qBound(MinLog,s.logHeight-delta.y(),MaxLog);
    else if (part==Details) s.infoWidth=qBound(MinInfo,s.infoWidth+qRound(delta.x()*100./qMax(1,modeStrip->width())),MaxInfo);
}
}
