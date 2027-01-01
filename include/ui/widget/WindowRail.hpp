#pragma once
#include <QFrame>
#include <QHBoxLayout>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QWindow>
#include <QApplication>
#ifdef Q_OS_WIN
#include <QAbstractNativeEventFilter>
#include <QLibrary>
#include <qt_windows.h>
#endif
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
inline QIcon paletteMark(QColor ink) {
    QPixmap pm(66,66);pm.fill(Qt::transparent);
    QPainter p(&pm);p.scale(2.75,2.75);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(ink,1.7));QPainterPath path;
    path.moveTo(12,22);path.cubicTo(-1,22,-1,2,12,2);path.cubicTo(24,2,26,17,17,15);
    path.cubicTo(10,13,20,22,12,22);p.drawPath(path);p.setPen(Qt::NoPen);p.setBrush(ink);
    for(QPointF dot:QPolygonF{{6,12},{8,7.8},{12.7,6.6},{17.3,9}})p.drawEllipse(dot,1.25,1.25);
    p.end();pm.setDevicePixelRatio(3);return QIcon(pm);
}
#ifdef Q_OS_WIN
// DWM owns the corner clip. Only paint the thin focus outline.
class WindowOutline final : public QWidget {
    static constexpr int radius=8;
    void sync() {
        auto *host=parentWidget();
        if(host->isMaximized() || host->isFullScreen()) {hide();return;}
        if(geometry()!=host->rect()) {
            setGeometry(host->rect());
            // Avoid repainting this overlay for every animation in the middle.
            setMask(QRegion(rect()).subtracted(QRegion(rect().adjusted(radius,radius,-radius,-radius))));
        }
        show();raise();update();
    }
public:
    explicit WindowOutline(QWidget *host):QWidget(host) {
        setObjectName("nwWindowOutline");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        host->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *,QEvent *event) override {
        switch(event->type()) {
        case QEvent::Resize: case QEvent::Show: case QEvent::WindowStateChange:
        case QEvent::DevicePixelRatioChange: sync();break;
        case QEvent::ActivationChange: case QEvent::PaletteChange: update();break;
        default: break;
        }
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QRectF box(rect());
        const bool dark=palette().window().color().lightness()<128;
        QColor ink=dark ? QColor(249,249,242) : QColor(21,24,20);
        ink.setAlpha(window()->isActiveWindow()?78:62);
        p.setPen(QPen(ink,1.15));
        p.drawRoundedRect(box.adjusted(.575,.575,-.575,-.575),radius-.575,radius-.575);
    }
};

// Give DWM a regular, non-layered resizable window so it can animate the
// actual HWND, including Win+Up and restoring from the taskbar. Keep the
// client-drawn caption; Windows would otherwise add a second title bar.
class NativeFrame final : public QObject, public QAbstractNativeEventFilter {
    HWND handle = nullptr;
    QLibrary dwm{QStringLiteral("dwmapi")};
    using SetAttribute = HRESULT (WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
    SetAttribute setAttribute = reinterpret_cast<SetAttribute>(dwm.resolve("DwmSetWindowAttribute"));
    void motion() {
        if (!setAttribute) return;
        constexpr DWORD transitionsForcedDisabled = 3;
        const BOOL disabled = !MotionPrefs::enabled();
        setAttribute(handle, transitionsForcedDisabled, &disabled, sizeof disabled);
    }
public:
    explicit NativeFrame(QWidget *host) : QObject(host) {
        qApp->installNativeEventFilter(this);
        host->installEventFilter(this);
    }
    ~NativeFrame() override {
        if (qApp) qApp->removeNativeEventFilter(this);
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (event->type() != QEvent::Show && event->type() != QEvent::WinIdChange) return false;
        auto *window = static_cast<QWidget *>(obj);
        if (window->testAttribute(Qt::WA_DontShowOnScreen)) return false;
        handle = reinterpret_cast<HWND>(window->internalWinId());
        if (!handle) return false;
        motion();
        constexpr LONG_PTR frame = WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SYSMENU;
        const auto style = GetWindowLongPtrW(handle, GWL_STYLE);
        if ((style & frame) != frame) {
            SetWindowLongPtrW(handle, GWL_STYLE, style | frame);
            SetWindowPos(handle, nullptr, 0,0,0,0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (setAttribute) {
            constexpr DWORD cornerPreference = 33;
            const DWORD rounded = 2;
            setAttribute(handle, cornerPreference, &rounded, sizeof rounded);
        }
        return false;
    }
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *result) override {
        const auto *msg = static_cast<MSG *>(message);
        if (!handle || msg->hwnd != handle || !result) return false;
        if (msg->message == WM_SYSCOMMAND) motion();
        if (msg->message != WM_NCCALCSIZE || !msg->wParam) return false;
        auto &bounds = reinterpret_cast<NCCALCSIZE_PARAMS *>(msg->lParam)->rgrc[0];
        if (IsZoomed(handle)) {
            MONITORINFO screen{sizeof(MONITORINFO)};
            if (GetMonitorInfoW(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &screen))
                bounds = screen.rcWork;
        }
        *result = 0;
        return true;
    }
    void toggle(QWidget *host) {
        if (!handle) return;
        motion();
        ShowWindow(handle, host->isMaximized() ? SW_RESTORE : SW_MAXIMIZE);
    }
    bool ready() const { return handle != nullptr; }
};

class WindowRail final : public QObject {
    NativeFrame *native;
    QWidget *host;
    QFrame *bar;
    QWidget *logo;
    QMenu *menu;
    // Keep Windows in charge of the frame transition. A second, enlarged
    // copy of a translucent HWND can expose the desktop between two paints.
    void toggle() {
        if (native->ready()) native->toggle(host);
        else if (host->isMaximized()) host->showNormal();
        else host->showMaximized();
    }
    class CaptionButton final : public QToolButton {
        int action;
    public:
        CaptionButton(int index,QWidget *parent):QToolButton(parent),action(index) {
            setFixedSize(40,36);setCursor(Qt::ArrowCursor);
            setAccessibleName(QCoreApplication::translate("QPlatformTheme",index==0?"Minimize":index==1?"Maximize":"Close"));
        }
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
            auto color=palette().text().color();
            if(underMouse()||isDown()||hasFocus()) {
                auto bg=color;bg.setAlpha(isDown()?47:25);
                if(action==2){bg=QColor("#c42b34");color=Qt::white;}
                p.setPen(Qt::NoPen);p.setBrush(bg);p.drawRoundedRect(rect(),6,6);
            }
            p.setPen(QPen(color,1.35,Qt::SolidLine,Qt::RoundCap));p.setBrush(Qt::NoBrush);
            p.translate(QRectF(rect()).center());
            if(!action)p.drawLine(-6,0,6,0);
            else if(action==2){p.drawLine(-5,-5,5,5);p.drawLine(5,-5,-5,5);}
            else if(window()->isMaximized()) {
                p.drawRoundedRect(QRectF(-6,-3.5,9.5,9.5),1,1);
                p.drawPolyline(QPolygonF{{-3.5,-4},{-3.5,-6},{6,-6},{6,3.5},{4,3.5}});
            } else p.drawRoundedRect(QRectF(-5.5,-5.5,11,11),1,1);
        }
    };
    // Native resizing (including diagonals) without consuming input in the client area.
    class Edge final : public QWidget {
        Qt::Edges edges;
    public:
        Edge(QWidget *parent, Qt::Edges e,Qt::CursorShape cursor):QWidget(parent),edges(e) {
            setCursor(cursor);setAttribute(Qt::WA_NoSystemBackground);parent->installEventFilter(this);
        }
        bool eventFilter(QObject *obj,QEvent *event) override {
            if (event->type()==QEvent::Resize || event->type()==QEvent::Show || event->type()==QEvent::WindowStateChange) {
                auto *w=parentWidget();setVisible(!w->isMaximized()&&!w->isFullScreen());
                const int dx=edges.testFlag(Qt::LeftEdge)?-1:edges.testFlag(Qt::RightEdge)?1:0;
                const int dy=edges.testFlag(Qt::TopEdge)?-1:edges.testFlag(Qt::BottomEdge)?1:0;
                const int size=dx&&dy?8:4;
                setGeometry(dx>0?w->width()-size:dx<0?0:8,dy>0?w->height()-size:dy<0?0:8,
                            dx?size:w->width()-16,dy?size:w->height()-16);raise();
            }
            return false;
        }
        void mousePressEvent(QMouseEvent *e) override {
            if (e->button()==Qt::LeftButton && window()->windowHandle())window()->windowHandle()->startSystemResize(edges);
        }
    };
public:
    WindowRail(QWidget *host,QFrame *bar,QHBoxLayout *layout,QWidget *logo,QMenu *menu)
        :QObject(bar),host(host),bar(bar),logo(logo),menu(menu) {
        host->setWindowFlag(Qt::FramelessWindowHint);
        native = new NativeFrame(host);
        new WindowOutline(host);
        if (logo) {
            logo->setCursor(Qt::PointingHandCursor);logo->setToolTip(QCoreApplication::translate("MainWindow","Menu"));
            logo->installEventFilter(this);
        }
        bar->installEventFilter(this);
        auto *minimize=new CaptionButton(0,bar), *maximize=new CaptionButton(1,bar), *close=new CaptionButton(2,bar);
        for(auto *b:{minimize,maximize,close})layout->addWidget(b);
        connect(minimize,&QToolButton::clicked,host,&QWidget::showMinimized);
        maximize->setObjectName("nwMaximize");
        connect(maximize,&QToolButton::clicked,this,[this]{toggle();});
        connect(close,&QToolButton::clicked,host,&QWidget::close);
        for(auto side:{Qt::LeftEdge,Qt::RightEdge}) {
            new Edge(host,side,Qt::SizeHorCursor);
            for(auto end:{Qt::TopEdge,Qt::BottomEdge})new Edge(host,side|end,(side==Qt::LeftEdge)==(end==Qt::TopEdge)?Qt::SizeFDiagCursor:Qt::SizeBDiagCursor);
        }
        for(auto side:{Qt::TopEdge,Qt::BottomEdge})new Edge(host,side,Qt::SizeVerCursor);
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        if(event->type()!=QEvent::MouseButtonPress && event->type()!=QEvent::MouseButtonDblClick)return false;
        auto *mouse=static_cast<QMouseEvent*>(event);
        if(menu && (mouse->button()==Qt::RightButton || (obj==logo && mouse->button()==Qt::LeftButton))) {
            menu->popup(obj==logo?logo->mapToGlobal(QPoint(0,logo->height()+6)):mouse->globalPosition().toPoint());return true;
        }
        if(mouse->button()!=Qt::LeftButton)return false;
        if(event->type()==QEvent::MouseButtonDblClick)toggle();
        else if(host->windowHandle())host->windowHandle()->startSystemMove();
        return true;
    }
};
#endif
}
