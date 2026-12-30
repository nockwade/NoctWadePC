#include "include/ui/setting/RoutePresets.hpp"
#include "include/ui/utils/ChoiceMenu.hpp"
#include <QApplication>
#include <cstdio>
#include <cstdlib>
#include <QDialog>
#include <QFontComboBox>
#include <QAbstractItemView>
#include "include/ui/widget/SubscriptionPages.hpp"
#include <QScrollArea>
#include <QScrollBar>
#include "include/ui/utils/SmoothWheel.hpp"
#include "include/ui/widget/WindowRail.hpp"
#include <QElapsedTimer>
#include <QThread>
#include "include/ui/utils/PageTurn.hpp"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); std::exit(EXIT_FAILURE); } } while (false)

namespace MotionPrefs {
    bool animate = true;
    bool enabled() { return animate; }
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    using namespace Noctwade;
    QWidget host;
    host.setAttribute(Qt::WA_DontShowOnScreen);
    host.resize(640, 380);
    QWidget home(&host);
    home.setGeometry(0, 40, 640, 340);
    host.show();
    app.processEvents();
    for (bool allow : {false,true}) {
        int result=-1;
        auto *scene=new QWidget;
        Onboarding::HwidConsent consent(&host,scene,[&](bool send){result=int(send);});
        consent.setGeometry(home.geometry());
        consent.show();app.processEvents();
        CHECK(!consent.isWindow() && scene->isVisible() && scene->x()>=300);
        auto *button=consent.findChild<QPushButton*>(allow ? "hwidAllow" : "hwidSkip");
        CHECK(button && button->isVisible() && !button->isDefault() && result==-1);
        consent.resize(1000,700);app.processEvents();
        CHECK(scene->x()==390 && scene->height()==700);
        button->click();CHECK(result==int(allow));
    }
    {
        QFontComboBox fonts(&home);
        fonts.resize(300,40);fonts.show();
        Noctwade::styleChoices(&home);
        fonts.showPopup();app.processEvents();
        CHECK(fonts.view()->window()->width()<=320);
        CHECK(fonts.view()->sizeHintForRow(0)>=32);
        fonts.hidePopup();
    }
    using Noctwade::quickRouteValue;
    CHECK(quickRouteValue("domain_suffix", "  HTTPS://Example.net/page?q=1 ")=="example.net");
    CHECK(quickRouteValue("domain_suffix", "bad name").isEmpty());
    CHECK(quickRouteValue("domain_suffix", "https://user:pass@example.org/").isEmpty());
    CHECK(quickRouteValue("domain_suffix", "192.0.2.1").isEmpty());
    CHECK(quickRouteValue("domain_suffix", "*.пример.рф")=="xn--e1afmkfd.xn--p1ai");
    CHECK(quickRouteValue("process_name", "C:\\Test App\\Chat.exe")=="Chat.exe");
    CHECK(quickRouteValue("process_name", "app.exe -flag").isEmpty());
    CHECK(quickRouteValue("ip_cidr", " 192.0.2.1/32 ")=="192.0.2.1/32");
    const auto visible = [&] {
        int count = 0;
        for (auto *layer : host.findChildren<QWidget *>("nwPageTurn")) {
            if (!layer->isVisible()) continue;
            CHECK(layer->testAttribute(Qt::WA_TransparentForMouseEvents));
            CHECK(layer->geometry() == home.geometry());
            ++count;
        }
        return count;
    };
    const auto settle = [&] {
        // Force an initial paint even on headless Qt platform plugins.
        host.grab();
        QElapsedTimer time;
        time.start();
        while (visible() && time.elapsed() < 1500) {
            app.processEvents();
            QThread::msleep(5);
        }
        CHECK(!visible());
        app.sendPostedEvents(nullptr, QEvent::DeferredDelete);
        CHECK(!host.findChild<QWidget *>("nwPageTurn"));
    };
    for (bool enabled : {true, false}) {
        MotionPrefs::animate = enabled;
        QWidget shell(&host);
        shell.setGeometry(home.geometry());
        ReturningPage<QDialog> dialog(&shell, &shell);
        dialog.setWindowFlags(Qt::Widget);
        dialog.setGeometry(shell.rect());
        QObject::connect(&dialog, &QDialog::finished, &host, [&] {
            shell.hide();
            home.show();
            PageTurn::raiseOver(&host);
        });
        for (bool rapid : {false, true}) {
            PageTurn::enter(&home);
            home.hide();
            shell.show();
            dialog.show();
            PageTurn::raiseOver(&host);
            CHECK(visible() == int(enabled));
            if (!rapid) settle();
            if (rapid) dialog.reject(); else dialog.accept();
            CHECK(home.isVisible());
            CHECK(visible() == int(enabled));
            settle();
        }
    }
    MotionPrefs::animate = true;
    PageTurn::from(&home);
    host.grab();
    host.resize(700, 400);
    CHECK(!visible());
    for (int i=0; i<6; ++i) {
        PageTurn::from(&home, {i%2 ? 7 : -7,0});
        host.grab();
        CHECK(visible()==1);
    }
    MotionPrefs::animate=false;
    PageTurn::enter(&home);
    CHECK(!visible());
    MotionPrefs::animate=true;
    // A burst of ticks should extend the destination, not jump two thirds
    // of the remaining distance before the next animation frame.
    QScrollArea area;
    area.setAttribute(Qt::WA_DontShowOnScreen);
    area.resize(300, 240);
    auto *content = new QWidget;
    content->resize(240, 2000);
    area.setWidget(content);
    area.show();
    app.processEvents();
    new SmoothWheel(&area);
    auto *bar = area.verticalScrollBar();
    bar->setSingleStep(30);
    QApplication::setWheelScrollLines(3);
    for (int i=0; i<2; ++i) {
        QWheelEvent wheel({}, {}, {}, {0,-120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        app.sendEvent(area.viewport(), &wheel);
    }
    CHECK(bar->value() == 0);
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 350) {app.processEvents(); QThread::msleep(5);}
    CHECK(bar->value() == 180);
#ifdef Q_OS_WIN
    // A second caption click during the transition must not get lost.
    QWidget window;
    const bool native = app.arguments().contains("--native");
    if (!native) window.setAttribute(Qt::WA_DontShowOnScreen);
    window.move(100, 100);
    window.resize(600,400);
    QFrame rail(&window);
    QHBoxLayout layout(&rail);
    QWidget logo(&rail);
    QMenu menu;
    new WindowRail(&window, &rail, &layout, &logo, &menu);
    window.show();
    app.processEvents();
    auto *maximize = window.findChild<QToolButton*>("nwMaximize");
    CHECK(maximize);
    if (native) {
        const auto describe = [&]{
            app.processEvents();
            const HWND hwnd = reinterpret_cast<HWND>(window.winId());
            RECT box, client;
            GetWindowRect(hwnd, &box);
            GetClientRect(hwnd, &client);
            fprintf(stderr, "Qt %dx%d at %d,%d Win %ldx%ld at %ld,%ld client %ldx%ld max=%d style=%lx\n",window.width(),window.height(),window.x(),window.y(),box.right-box.left,box.bottom-box.top,box.left,box.top,client.right,client.bottom,window.isMaximized(),GetWindowLongW(hwnd,GWL_STYLE));
        };
        describe();
        for (int i=0;i<4;i++) {
            MotionPrefs::animate = i < 2;
            maximize->click();
            describe();
            CHECK(window.isMaximized() == !(i%2));
            if (i%2) CHECK(window.size()==QSize(600,400));
        }
        return 0;
    }
    maximize->click();
    CHECK(window.isMaximized());
    maximize->click();
    CHECK(!window.isMaximized());
    CHECK(window.size() == QSize(600,400));
#endif
    return 0;
}
