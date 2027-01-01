#include "include/ui/widget/FlagTile.hpp"
#include "include/ui/setting/ThemeArrange.hpp"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/widget/ConnectionSwitch.hpp"
#include "include/ui/widget/ElidingLabel.hpp"
#include "include/ui/widget/SessionPanel.hpp"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/widget/ThemeWorkspace.hpp"

#include "include/ui/widget/WindowRail.hpp"
#include "include/ui/utils/ChoiceMenu.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QCoreApplication>
#include <QSignalBlocker>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QStackedLayout>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace Noctwade {
namespace {
using W = Workspace;
QString tx(const char *s) { return QCoreApplication::translate("ThemeStudio",s); }
QString mainText(const char *s) { return QCoreApplication::translate("MainWindow",s); }

// Preview rows are intentionally inert. Neither model indices nor real endpoints enter the editor.
class SampleList final : public QWidget {
public:
    explicit SampleList(QWidget *parent) : QWidget(parent) {}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto fg=palette().text().color(), accent=palette().link().color();
        const auto faint=palette().placeholderText().color();
        const QStringList cities{"Amsterdam", "Frankfurt", "Stockholm", "Helsinki", "Oslo", "Warsaw", "Vienna", "Paris"};
        const QStringList flags{"🇳🇱","🇩🇪","🇸🇪","🇫🇮","🇳🇴","🇵🇱","🇦🇹","🇫🇷"};
        auto h=font(); h.setPixelSize(14); h.setBold(true);
        auto detailFont=QFont(NoctwadeFontFamily(Mono)); detailFont.setPixelSize(12);
        p.setFont(detailFont); p.setPen(accent);
        p.drawText(7,18,QStringLiteral("DEMO   /   08")); p.drawLine(7,26,92,26);
        for (int i=0;i<cities.size() && 88+i*60<=height();++i) {
            const int y=36+i*60;
            const auto ink=i==0 ? accent : faint;
            auto tint=ink; tint.setAlpha(28);
            p.setPen(Qt::NoPen); p.setBrush(tint);
            if (i) {tint.setAlpha(13);p.setBrush(tint);}
            p.drawRoundedRect(0,y,width(),55,7,7);
            Noctwade::paintFlagTile(p,QRect(10,y+11,33,33),flags[i],palette());
            p.setPen(ink); p.setFont(detailFont);
            p.setPen(Qt::NoPen);p.setBrush(tint);p.drawRoundedRect(width()-85,y+16,77,23,5,5);
            p.setBrush(palette().base().color().lightness()<128?QColor("#66e6af"):QColor("#066b45"));
            for(int j=0;j<4;++j) p.drawRoundedRect(width()-31+j*5,y+30-j*4,3,4+j*4,1,1);
            p.setPen(p.brush().color());
            p.drawText(QRect(width()-85,y,47,55),Qt::AlignRight|Qt::AlignVCenter,QStringLiteral("%1 ms").arg(23+i*7));
            p.setFont(h); p.setPen(i==0 ? accent : fg);
            p.drawText(55,y+22,p.fontMetrics().elidedText(cities[i],Qt::ElideRight,width()-148));
            p.setFont(detailFont); p.setPen(faint);
            p.drawText(55,y+40,p.fontMetrics().elidedText(QStringLiteral("demo-%1.invalid").arg(i+1),Qt::ElideRight,width()-148));
        }
    }
};

void populate(W *w, const Look &s, bool active) {
    auto *browser=new QVBoxLayout(w->browser);
    browser->setContentsMargins(s.padding,12,s.padding,10);
    browser->setSpacing(10);
    auto *title=new ElidingLabel(w->browser); title->setObjectName("nwTitle"); title->setTextFormat(Qt::PlainText);
    title->setText(s.servers.isEmpty() ? tx("Servers") : s.servers);
    browser->addWidget(title);
    auto *search=new ElidingLabel(w->browser); search->setObjectName("nwSearch");
    search->setText(mainText("Search by name, address or protocol")); search->setFixedHeight(38);
    browser->addWidget(search);
    browser->addWidget(new SampleList(w->browser),1);
    auto *nav=new QVBoxLayout(w->sideNav); nav->setContentsMargins(8,12,8,10);
    auto *tag=new QLabel(QStringLiteral("> NOCTWADE  //  CRT")); tag->setObjectName("nwSideTitle"); nav->addWidget(tag);
    int i=0;
    for (const auto *name : {"Connection","Servers","Settings","Logs","About"}) {
        auto *b=new QPushButton(QStringLiteral("[%1]  ").arg(++i)+mainText(name));
        b->setCheckable(true); b->setChecked(i==1); b->setMinimumHeight(38); nav->addWidget(b);
    }
    nav->addStretch(1);
    auto *log=new QVBoxLayout(w->footerHost);
    auto *text=new QLabel(mainText("Logs")+QStringLiteral("   /   DEMO\n\n[00:00:00]   Noctwade  /  ")+tx("Window editor"));
    text->setAlignment(Qt::AlignTop); log->addWidget(text,1);
    auto *prompt=new QLabel(QStringLiteral("> noctwade  ▌")); prompt->setObjectName("nwPrompt"); log->addWidget(prompt);
    w->power->setState(active ? StartStopButton::State::Running : StartStopButton::State::Idle);
    w->state->setText(active ? QStringLiteral("●  ")+tx("CONNECTED") : QStringLiteral("○  ")+tx("DISCONNECTED"));
    w->time->setText(active ? QStringLiteral("00:27:14") : QStringLiteral("00:00:00"));
    w->pickServer->setText(tx("Servers")+QStringLiteral("  >")); w->proxy->setText(mainText("System proxy"));
    auto *info=new QVBoxLayout(w->readout); info->setContentsMargins(4,7,4,0); info->setSpacing(4);
    auto *target=new ElidingLabel(w->readout); target->setObjectName("nwTarget"); target->setText(QStringLiteral(">_  Amsterdam  /  01")); info->addWidget(target);
    auto *status=new ElidingLabel(w->readout); status->setText(QStringLiteral("DEMO    ·    23 ms")); info->addWidget(status);
    const auto palette=NoctwadePalette(s);
    // Stylesheets on other top-level windows do not propagate palette roles to custom painters.
    for (auto *child : w->findChildren<QWidget *>()) {
        child->setFocusPolicy(Qt::NoFocus);
        child->setPalette(palette);
    }
    w->setAttribute(Qt::WA_TransparentForMouseEvents);
}

bool scalable(int i) { return i>=W::PowerButton || i==W::Clock || i==W::Modes; }
int edgeAt(QRect r,QPoint p) {
    if (!r.adjusted(-6,-6,6,6).contains(p)) return 0;
    int flags=0;
    if (qAbs(p.x()-r.left())<=6) flags|=Qt::LeftEdge;
    if (qAbs(p.x()-r.right())<=6) flags|=Qt::RightEdge;
    if (qAbs(p.y()-r.top())<=6) flags|=Qt::TopEdge;
    if (qAbs(p.y()-r.bottom())<=6) flags|=Qt::BottomEdge;
    return flags;
}

// The only mouse target above the entire workspace. Handles, hover and drag use
// the same widget rectangles as the real window, even while the dialog resizes.
class Handles final : public QWidget {
public:
    Handles(QWidget *parent,W *view,const Look &initial) : QWidget(parent), view(view), draft(initial) {
        setMouseTracking(true); setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(tx("Window editor")); history << initial;
    }
    int part=W::PowerButton;
    bool snap=true, guides=true;
    std::function<void()> changed;
    const Look &result() const { return draft; }
    bool canUndo() const { return cursorIndex>0; }
    bool canRedo() const { return cursorIndex+1<history.size(); }
    void step(int direction) {
        if (down || !(direction<0 ? canUndo() : canRedo())) return;
        draft=history.at(cursorIndex+=direction); apply();
    }
    void choose(int id) { part=id; guides=true; setFocus(); changed(); update(); }
    void reset() {
        const auto base=preset(draft.base);
        if (part==W::Columns || part==W::Browser) { draft.split=base.split; draft.navWidth=base.navWidth; draft.swap=base.swap; }
        else if (part==W::Journal) draft.logHeight=base.logHeight;
        else if (part==W::Details) draft.infoWidth=base.infoWidth;
        else if (part==W::Clock) { draft.clockSize=base.clockSize; draft.clockPosition=base.clockPosition; draft.statusBelow=base.statusBelow; draft.clockOverArt=base.clockOverArt; }
        else if (part==W::Modes) { draft.modeHeight=base.modeHeight; draft.flipModes=base.flipModes; draft.modesAbove=base.modesAbove; }
        else if (part==W::PowerButton) { draft.buttonSize=base.buttonSize; draft.buttonPosition=base.buttonPosition; }
        else if (part==W::Backdrop) { draft.focus=base.focus; draft.zoom=100; }
        else if (part>=0) { auto &layer=draft.layers[part]; layer.position={50,50}; layer.size=38; layer.angle=0; }
        commit();
    }
    void center() {
        if (part==W::Clock && !draft.sidebar) { draft.clockOverArt=true; draft.clockPosition.setX(50); }
        else if (part==W::PowerButton) draft.buttonPosition={50,50};
        else if (part>=0) draft.layers[part].position={50,50};
        else if (part==W::Modes) draft.flipModes=!draft.flipModes;
        else if (part==W::Backdrop) draft.focus={50,50};
        else if (!draft.sidebar) draft.swap=!draft.swap;
        commit();
    }
    void nudge(QPoint d,bool resize) {
        if (part==W::Columns || part==W::Details || part==W::Journal || part==W::Browser) {
            view->resizePart(draft,part==W::Browser ? W::Columns : part,d*10);
        } else if (resize) {
            const int sign=d.x()-d.y();
            if (part==W::PowerButton) draft.buttonSize=qBound(MinButton,draft.buttonSize+4*sign,MaxButton);
            else if (part==W::Clock) draft.clockSize=qBound(MinClock,draft.clockSize+sign,MaxClock);
            else if (part==W::Modes) draft.modeHeight=qBound(MinModes,draft.modeHeight+2*sign,MaxModes);
            else if (part==W::Backdrop) draft.zoom=qBound(100,draft.zoom+4*sign,240);
            else if (part>=0) draft.layers[part].size=qBound(MinLayer,draft.layers.at(part).size+sign,MaxLayer);
        } else {
            if (part==W::Modes) { if (d.x()) draft.flipModes=!draft.flipModes; if (d.y()) draft.modesAbove=d.y()<0; }
            else if (part==W::Clock && draft.sidebar) draft.statusBelow=d.y()>0;
            else {
                if (part==W::Clock) draft.clockOverArt=true;
                auto &pos=position();
                pos={qBound(0,pos.x()+d.x(),100),qBound(0,pos.y()+d.y(),100)};
            }
        }
        commit();
    }
private:
    W *view;
    Look draft;
    QList<Look> history;
    int cursorIndex=0, edges=0, hover=W::None;
    QPoint origin;
    QRect original;
    bool down=false,moved=false, verticalLine=false,horizontalLine=false;
    QPoint &position() {
        if (part==W::Clock) return draft.clockPosition;
        if (part==W::Backdrop) return draft.focus;
        return part<0 ? draft.buttonPosition : draft.layers[part].position;
    }
    void apply() { view->setLook(draft); changed(); update(); }
    void commit() {
        history.resize(cursorIndex+1); history<<draft;
        if (history.size()>64) history.removeFirst();
        cursorIndex=history.size()-1; apply();
    }
    QRect area() const { return view->scene->artArea().translated(view->box(W::Backdrop).topLeft()); }
    int hit(QPoint pt) const {
        for (int id : {W::Columns,W::Journal,W::Details}) if (view->box(id).contains(pt)) return id;
        if (scalable(part) && edgeAt(view->box(part),pt)) return part;
        for (int id : {W::Clock,W::PowerButton,W::Modes}) if (view->box(id).contains(pt)) return id;
        for (int i=draft.layers.size()-1;i>=0;--i) {
            const auto &l=draft.layers.at(i);
            if (!l.hidden && !l.locked && view->box(i).contains(pt)) return i;
        }
        if (view->box(W::Browser).contains(pt)) return W::Browser;
        if (view->box(W::Backdrop).contains(pt)) return W::Backdrop;
        if (draft.sidebar && view->footerHost->geometry().contains(pt)) return W::Journal;
        return W::None;
    }
    void paintEvent(QPaintEvent *) override {
        if (!guides) return;
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const auto c=NoctwadePalette(draft).link().color();
        const QColor contrast=qGray(c.rgb())>144 ? QColor("#071117") : QColor("#f9ffff");
        auto shade=c; shade.setAlpha(21);
        if (hover!=part && hover!=W::None && !down) {
            auto r=view->box(hover).adjusted(1,1,-1,-1);
            p.fillRect(r,shade); p.setPen(QPen(c,1,Qt::DashLine)); p.drawRect(r);
        }
        const auto r=view->box(part);
        if (r.isEmpty()) return;
        if (part==W::Columns || part==W::Details || part==W::Journal) { p.fillRect(r,shade); p.setPen(QPen(c,2));
            if (part==W::Journal) p.drawLine(r.left(),r.center().y(),r.right(),r.center().y());
            else p.drawLine(r.center().x(),r.top(),r.center().x(),r.bottom());
            return;
        }
        if (down) {
            p.setPen(QPen(c,1,Qt::DashLine));
            auto a=area();
            if (verticalLine) p.drawLine(a.center().x(),a.top(),a.center().x(),a.bottom());
            if (horizontalLine) p.drawLine(a.left(),a.center().y(),a.right(),a.center().y());
        }
        p.setPen(QPen(contrast,3)); p.drawRect(r);
        p.setPen(QPen(c,1.5)); p.drawRect(r);
        if (scalable(part)) {
            p.setPen(QPen(contrast,1)); p.setBrush(c);
            for (int x : {r.left(),r.center().x(),r.right()}) for (int y : {r.top(),r.center().y(),r.bottom()}) {
                if (x==r.center().x() && y==r.center().y()) continue;
                p.drawRoundedRect(QRect(x-4,y-4,8,8),1.5,1.5);
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton) return;
        origin=e->position().toPoint(); choose(hit(origin));
        if (part==W::None) return;
        original=view->box(part); edges=scalable(part) ? edgeAt(original,origin) : 0;
        down=true; moved=false;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        const QPoint pt=e->position().toPoint();
        if (!down) {
            const int id=hit(pt);
            if (id!=hover) { hover=id; update(); }
            const int edge=scalable(id) ? edgeAt(view->box(id),pt) : 0;
            if (id==W::Columns || id==W::Details) setCursor(Qt::SizeHorCursor);
            else if (id==W::Journal) setCursor(Qt::SizeVerCursor);
            else if (edge && (edge==Qt::LeftEdge || edge==Qt::RightEdge)) setCursor(Qt::SizeHorCursor);
            else if (edge && (edge==Qt::TopEdge || edge==Qt::BottomEdge)) setCursor(Qt::SizeVerCursor);
            else if (edge) setCursor(bool(edge&Qt::LeftEdge)==bool(edge&Qt::TopEdge) ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
            else setCursor(id==W::None ? Qt::ArrowCursor : Qt::SizeAllCursor);
            return;
        }
        const auto d=pt-origin;
        if (!moved && d.manhattanLength()<3) return;
        moved=true; verticalLine=horizontalLine=false;
        draft=history.at(cursorIndex);
        const bool align=snap && !(e->modifiers()&Qt::AltModifier);
        if (edges) {
            const int x=(edges&Qt::LeftEdge) ? -d.x() : (edges&Qt::RightEdge) ? d.x() : 0;
            const int y=(edges&Qt::TopEdge) ? -d.y() : (edges&Qt::BottomEdge) ? d.y() : 0;
            const double scale=1.+(qAbs(x)>qAbs(y) ? x/double(original.width()) : y/double(original.height()));
            if (part==W::Modes) draft.modeHeight=qBound(MinModes,qRound(draft.modeHeight*scale),MaxModes);
            else if (part==W::Clock) draft.clockSize=qBound(MinClock,qRound(draft.clockSize*scale),MaxClock);
            else {
                if (part==W::PowerButton) draft.buttonSize=qBound(MinButton,qRound(original.width()*scale),MaxButton);
                else draft.layers[part].size=qBound(MinLayer,qRound(draft.layers.at(part).size*scale),MaxLayer);
                view->setLook(draft);
                const auto size=view->box(part).size();
                // Anchor the opposite edge/corner rather than scaling towards the cursor from the centre.
                const auto change=original.size()-size;
                const int dx=edges&Qt::LeftEdge ? change.width() : edges&Qt::RightEdge ? 0 : change.width()/2;
                const int dy=edges&Qt::TopEdge ? change.height() : edges&Qt::BottomEdge ? 0 : change.height()/2;
                position()=SessionPanel::anchorFor(area(),size,original.topLeft()+QPoint(dx,dy));
            }
        } else if (part==W::Columns || part==W::Journal || part==W::Details) view->resizePart(draft,part,d);
        else if (part==W::Browser) {
            if (draft.sidebar) view->resizePart(draft,W::Columns,d);
            else if (qAbs(d.x())>25) draft.swap=pt.x()>width()/2;
        } else if (part==W::Modes) {
            draft.modesAbove=pt.y()<view->controls->geometry().center().y();
            if (qAbs(d.x())>original.width()/4) draft.flipModes=!draft.flipModes;
        } else if (part==W::Backdrop) {
            const auto delta=view->scene->panOffset(d);
            draft.focus={qBound(0,draft.focus.x()+delta.x(),100),qBound(0,draft.focus.y()+delta.y(),100)};
        } else if (part==W::Clock && (draft.sidebar || pt.y()<view->controls->y()+34 || pt.y()>view->readout->mapTo(view,QPoint()).y()-14 ||
                                    (view->box(W::Modes).contains(pt) && !draft.modesAbove))) {
            draft.clockOverArt=false; draft.statusBelow=pt.y()>view->controls->geometry().center().y();
        } else {
            QSize size=original.size();
            auto a=area();
            if (part==W::Clock) {
                draft.clockOverArt=true;
                a=view->floatingArea();
                size={qMin(a.width(),qMax(166,draft.clockSize*46/10+36)),34+draft.clockSize*6/5};
            }
            auto proposed=original.center()+d;
            if (align && qAbs(proposed.x()-a.center().x())<7) { proposed.setX(a.center().x()); verticalLine=true; }
            if (align && qAbs(proposed.y()-a.center().y())<7) { proposed.setY(a.center().y()); horizontalLine=true; }
            position()=SessionPanel::anchorFor(a,size,proposed-QPoint(size.width()/2,size.height()/2));
        }
        apply();
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (!down) return;
        down=false;
        if (moved) commit();
        update();
    }
    void resizeEvent(QResizeEvent *) override { if (changed) changed(); }
    void leaveEvent(QEvent *) override { hover=W::None; update(); }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton) return;
        down=false; choose(hit(e->position().toPoint()));
        if (part>=0 && draft.layers.at(part).isText()) {
            bool ok=false;
            auto text=QInputDialog::getText(this,tx("Text"),tx("Your text"),QLineEdit::Normal,draft.layers.at(part).text,&ok);
            if (ok && !text.trimmed().isEmpty()) { draft.layers[part].text=text.trimmed().left(80); commit(); }
        } else if (part!=W::None) reset();
    }
    void wheelEvent(QWheelEvent *e) override {
        if (down || !e->angleDelta().y()) return;
        choose(hit(e->position().toPoint()));
        if (part==W::None) return;
        int step=e->angleDelta().y()>0 ? 1 : -1;
        nudge({step,-step},true);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key()==Qt::Key_Escape && down) { down=false; draft=history.at(cursorIndex); apply(); return; }
        const int dir=e->key()==Qt::Key_Left || e->key()==Qt::Key_Up ? -1 : 1;
        const bool vertical=e->key()==Qt::Key_Up || e->key()==Qt::Key_Down;
        if (!down && part!=W::None && (vertical || e->key()==Qt::Key_Left || e->key()==Qt::Key_Right)) {
            const int d=dir*((e->modifiers()&Qt::ShiftModifier) ? 5 : 1);
            nudge(vertical ? QPoint(0,d) : QPoint(d,0),e->modifiers()&Qt::ControlModifier);
        } else QWidget::keyPressEvent(e);
    }
};
}

// Render the same inert widgets used for direct manipulation. The studio coalesces
// slider changes and only asks for a new snapshot when the Layout page is visible.
QPixmap layoutPreview(const Look &draft, bool connected, QSize area) {
    QWidget host;
    host.setAttribute(Qt::WA_DontShowOnScreen);
    host.setObjectName("nwDesignSurface");
    host.setPalette(NoctwadePalette(draft));
    host.setStyleSheet(NoctwadeStyleSheet(draft)+QStringLiteral(
        "#nwDesignSurface { background:%1; } #nwDesignSurface QWidget { font-family: '%2'; }")
        .arg(draft.window.name(),NoctwadeFontFamily(draft.font)));
    host.resize(area);
    Workspace view(&host);
    populate(&view,draft,connected);
    view.setGeometry(host.rect());
    view.setLook(draft);
    host.ensurePolished();
    view.layoutPanels();
    return host.grab();
}

ArrangeResult arrangeWindow(QWidget *parent,Look &draft,bool connected,QSize target,const SaveCopy &saveCopy) {
    QDialog panel(parent,Qt::Dialog|Qt::WindowTitleHint|Qt::WindowCloseButtonHint|Qt::WindowMaximizeButtonHint);
    panel.setWindowTitle(tx("Window editor")+QStringLiteral("   /   ")+draft.name);
    panel.setObjectName("nwEditor");
    const auto colors=NoctwadePalette(draft);
    panel.setPalette(colors);
    const auto ink=colors.link().color();
    panel.setStyleSheet(NoctwadeStyleSheet(draft)+QStringLiteral(R"(
        #nwEditor { background: %1; }
        #nwTools, #nwDock { background: %2; border: 1px solid %3; border-radius: %6px; }
        #nwTools QPushButton, #nwDock QPushButton { padding: 5px 9px; min-height: 18px; }
        #nwTools QPushButton:hover, #nwDock QPushButton:hover { border: 1px solid %4; }
        #nwTools QPushButton#nwApply { background: %4; color: %5; font-weight: bold; border-color: %4; }
        #nwTools QPushButton#nwApply:hover { background: %7; }
        #nwTools QPushButton:checked, #nwDock QLabel { color: %4; }
        #nwDock QComboBox { padding: 5px 28px 5px 8px; }
        #nwTools QPushButton, #nwDock QPushButton {border-radius:8px; border:1px solid %3;}
        #nwDock QLabel#nwHelp { color:%8; }
    )").arg(draft.window.name(),draft.surface.name(),colors.mid().color().name(),ink.name(),
            qGray(ink.rgb())>144 ? QStringLiteral("#091210") : QStringLiteral("#ffffff"),QString::number(draft.radius),ink.darker(110).name(),draft.muted.name()));
    auto *root=new QVBoxLayout(&panel); root->setContentsMargins(10,8,10,9); root->setSpacing(8);
    auto *bar=new QFrame; bar->setObjectName("nwTools"); root->addWidget(bar);
    auto *tools=new QHBoxLayout(bar); tools->setContentsMargins(10,7,10,7); tools->setSpacing(6);
    auto button=[](QHBoxLayout *layout,QString label) {
        auto *b=new QPushButton(label); b->setAutoDefault(false); b->setCursor(Qt::PointingHandCursor);
        layout->addWidget(b); return b;
    };
    auto *back=button(tools,tx("Studio"));
    back->setIcon(studioSymbol(ArrowIcon,draft.text));
    auto *undo=button(tools,{}), *redo=button(tools,{});
    undo->setIcon(studioSymbol(UndoIcon,draft.text));redo->setIcon(studioSymbol(RedoIcon,draft.text));
    undo->setShortcut(QKeySequence::Undo); redo->setShortcut(QKeySequence::Redo);
    undo->setAccessibleName(tx("Undo")); redo->setAccessibleName(tx("Redo"));
    undo->setToolTip(tx("Undo")+"  Ctrl+Z"); redo->setToolTip(tx("Redo")+"  Ctrl+Y");
    for (auto *b : {undo,redo}) b->setIconSize(QSize(18,18));
    auto *name=new ElidingLabel(bar); name->setTextFormat(Qt::PlainText); name->setText(draft.title); name->setObjectName("nwWordmark");
    name->setAlignment(Qt::AlignCenter); tools->addWidget(name,1);
    auto *clean=button(tools,tx("Hide handles")); clean->setCheckable(true); clean->setShortcut(Qt::Key_F4);
    auto *copy=button(tools,tx("Save a copy"));
    auto *save=button(tools,tx("Save and apply")); save->setObjectName("nwApply"); save->setShortcut(QKeySequence::Save);
#ifdef Q_OS_WIN
    tools->addSpacing(8);
    new WindowRail(&panel,bar,tools,nullptr,nullptr);
#endif
    auto *host=new QWidget; root->addWidget(host,1);
    auto *stack=new QStackedLayout(host); stack->setStackingMode(QStackedLayout::StackAll); stack->setContentsMargins(0,0,0,0);
    host->setObjectName("nwDesignSurface");
    host->setStyleSheet(QStringLiteral("#nwDesignSurface QWidget { font-family: '%1'; }").arg(NoctwadeFontFamily(draft.font)));
    auto *view=new Workspace(host); stack->addWidget(view);
    populate(view,draft,connected); view->setLook(draft);
    auto *handles=new Handles(host,view,draft); stack->addWidget(handles); stack->setCurrentWidget(handles);
    auto *dock=new QFrame; dock->setObjectName("nwDock"); root->addWidget(dock);
    auto *actions=new QHBoxLayout(dock); actions->setContentsMargins(9,6,9,6); actions->setSpacing(6);
    auto *picker=new QComboBox; picker->setFixedWidth(155); picker->setAccessibleName(tx("Selected item"));
    picker->addItem(tx("Selected item"),W::None); picker->addItem(tx("Button"),W::PowerButton);
    picker->addItem(tx("Clock"),W::Clock); picker->addItem(tx("Switches"),W::Modes);
    picker->addItem(tx("Background"),W::Backdrop); picker->addItem(draft.sidebar ? tx("Menu width") : tx("Servers"),W::Browser);
    picker->addItem(tx("Resize panels"),W::Columns);
    if (draft.sidebar) { picker->addItem(tx("Journal height"),W::Journal); picker->addItem(tx("Status column"),W::Details); }
    for (int i=0;i<draft.layers.size();++i) {
        const auto &l=draft.layers.at(i);
        if (!l.locked && !l.hidden) picker->addItem(QString::number(i+1)+"   "+(l.isText() ? l.text : l.name),i);
    }
    actions->addWidget(picker);
    auto *sizeLabel=new QLabel; sizeLabel->setMinimumWidth(84); sizeLabel->setAlignment(Qt::AlignCenter); actions->addWidget(sizeLabel);
    auto *center=button(actions,tx("Center")); auto *reset=button(actions,tx("Reset"));
    auto *help=new ElidingLabel(dock); help->setObjectName("nwHelp"); help->setAlignment(Qt::AlignCenter); actions->addWidget(help,1);
    auto *snap=new QCheckBox(tx("Snap")); snap->setChecked(true); actions->addWidget(snap);
    handles->changed=[&] {
        int part=handles->part;
        auto r=view->box(part);
        const QSignalBlocker block(picker);
        picker->setCurrentIndex(picker->findData(part));
        const auto &s=handles->result();
        if (part==W::Columns || part==W::Browser) sizeLabel->setText(s.sidebar ? QString::number(s.navWidth)+" px" : QString::number(s.split)+"%");
        else if (part==W::Details) sizeLabel->setText(QString::number(s.infoWidth)+"%");
        else if (part==W::Journal) sizeLabel->setText(QString::number(view->footerHost->height())+" px");
        else if (part==W::Clock) sizeLabel->setText(QString::number(s.clockSize)+" px");
        else if (part==W::Backdrop) sizeLabel->setText(QString::number(s.zoom)+"%");
        else sizeLabel->setText(r.isEmpty() ? QString() : QStringLiteral("%1 × %2").arg(r.width()).arg(r.height()));
        const bool flip=part==W::Modes || part==W::Browser || part==W::Columns;
        center->setText(flip ? tx("Swap") : tx("Center"));
        center->setEnabled(part>=W::PowerButton || part==W::Modes || part==W::Backdrop || (!draft.sidebar && (flip || part==W::Clock)));
        reset->setEnabled(part!=W::None);
        undo->setEnabled(handles->canUndo()); redo->setEnabled(handles->canRedo());
        auto tip=tx("Drag to move. Pull an edge to resize.");
        if (part==W::Backdrop) tip=tx("Drag to crop. Wheel to zoom an image.");
        else if (part==W::Clock && !draft.sidebar) tip=tx("Drag onto the scene or dock at the top or bottom.");
        else if (part==W::Browser && !draft.sidebar) tip=tx("Drag to the opposite side to swap panels.");
        else if (part==W::Modes) tip=tx("Move up or down. Drag sideways to swap.");
        else if (part>=0 && draft.layers.at(part).isText()) tip=tx("Double-click to edit text.");
        help->setText(tip); help->setToolTip(tip);
    };

    QObject::connect(undo,&QPushButton::clicked,handles,[=]{ handles->step(-1); });
    QObject::connect(redo,&QPushButton::clicked,handles,[=]{ handles->step(1); });
    QObject::connect(center,&QPushButton::clicked,handles,[=]{ handles->center(); });
    QObject::connect(reset,&QPushButton::clicked,handles,[=]{ handles->reset(); });
    QObject::connect(picker,&QComboBox::activated,handles,[=](int index){ handles->choose(picker->itemData(index).toInt()); });
    QObject::connect(snap,&QCheckBox::toggled,handles,[=](bool checked){ handles->snap=checked; });
    QObject::connect(clean,&QPushButton::toggled,handles,[=](bool hide){
        clean->setText(hide ? tx("Show handles") : tx("Hide handles"));
        handles->guides=!hide; handles->setVisible(!hide); dock->setEnabled(!hide);
        if (!hide) handles->setFocus();
    });
    ArrangeResult result=ArrangeResult::Cancel;
    const auto finish=[&](ArrangeResult choice) { draft=handles->result(); result=choice; panel.accept(); };
    QObject::connect(back,&QPushButton::clicked,&panel,[&]{ finish(ArrangeResult::ToStudio); });
    copy->setShortcut(QKeySequence::SaveAs);
    QObject::connect(copy,&QPushButton::clicked,&panel,[&]{
        if (saveCopy(&panel,handles->result())) {
            name->setText(tx("Saved to My themes"));
            QTimer::singleShot(1700,name,[name,&draft] { name->setText(draft.title); });
        }
    });
    QObject::connect(save,&QPushButton::clicked,&panel,[&]{ finish(ArrangeResult::Apply); });
    // Match the source window's scene height, with a second strip for the editor tools.
    const auto space=parent->screen()->availableGeometry().size()-QSize(22,56);
    panel.resize((target+QSize(20,108)).expandedTo({724,580}).boundedTo(space));
    for (auto *w : {static_cast<QWidget *>(dock),static_cast<QWidget *>(bar)}) {
        for (auto *child : w->findChildren<QWidget *>()) child->setPalette(colors);
    }
    handles->choose(W::PowerButton);
    styleChoices(&panel);
    panel.exec();
    handles->changed={};
    return result;
}
}
