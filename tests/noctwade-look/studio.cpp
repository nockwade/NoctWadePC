// Linked to the built client by tests/check-studio.py; never uses an existing profile.
#include <QtWidgets>
#include "include/configs/RuleSetMirror.h"
#include "include/configs/common/Protocols.h"
#include "include/configs/outbounds/wireguard.h"
#include "include/database/entities/RouteProfile.h"
#include "include/ui/utils/LatencyGrade.h"
#include "include/ui/widget/ActionButton.hpp"

static void studioCheck() {
    QTimer::singleShot(1600,qApp,[]{
        QMainWindow *window=nullptr;
        for(auto *widget:qApp->topLevelWidgets())
            if(auto *main=qobject_cast<QMainWindow*>(widget); main && main->findChild<QWidget*>("nwWorkspace")) window=main;
        const QDir out(qEnvironmentVariable("NW_TEST_OUT"));
        QFile file(out.filePath("report.txt"));file.open(QIODevice::WriteOnly);
        QTextStream log(&file);
        int errors=0;
        auto check=[&](bool pass,QString name){log<<(pass?"OK ":"FAIL ")<<name<<Qt::endl;errors+=!pass;};
        auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
        if(!window){check(false,"main window");qApp->exit(2);return;}
        for (const auto type : {u"sstp", u"sudoku", u"netbird"}) {
            const auto *protocol = Configs::Protocols::Find(type);
            std::unique_ptr<Configs::outbound> outbound(protocol ? protocol->create() : nullptr);
            check(outbound && !outbound->DisplayType().isEmpty(), "profile " + QString::fromUtf16(type));
        }
        Configs::wireguard wg;
        wg.name = "Test\nInjected = true";
        wg.peer->address = "2001:db8::1";
        wg.peer->port = 51820;
        const auto conf = wg.ExportToConf({"192.0.2.1"});
        check(conf.contains("[Interface]\n") && conf.contains("DNS = 192.0.2.1\n") && conf.contains("[Peer]\n") &&
              conf.contains("Endpoint = [2001:db8::1]:51820\n") && !conf.contains("\nInjected"), "WireGuard conf");
        check(latencyGradeOf(Configs::kLatencyStalled) == LatencyGrade::Stalled, "stall grade");
        check(Configs::RouteDns::FromJson({}).dns_final_out == "auto", "auto DNS");
        const auto base = QString::fromLatin1(Configs::routeProfilesUrl);
        for (const auto &name : {"Bypass_China", "Proxy_China_Blocked", "Bypass_Iran", "Bypass_Russia", "Proxy_Russia_Blocked"}) {
            QString error, warnings;
            const auto text = Configs::bundled_route_profile(base + name);
            auto profile = Configs::RouteProfile::FromShareInput(text, &error, &warnings, nullptr);
            check(profile && !profile->Rules.empty() && error.isEmpty(), "offline preset " + QString(name));
        }
        check(Configs::bundled_route_profile(base + "../origin").isEmpty(), "invalid preset rejected");
        window->resize(1050,740);wait(350);
        log<<"DPR "<<window->devicePixelRatioF()<<Qt::endl;
        if(auto *skip=window->findChild<QAbstractButton*>("hwidSkip")) skip->click();
        wait(350);
        auto *launch=window->findChild<QToolButton*>("nwStudio");
        if(!launch){check(false,"studio launcher");qApp->exit(2);return;}
        auto outline=[&](QString state){
            launch->clearFocus();QEvent leave(QEvent::Leave);QApplication::sendEvent(launch,&leave);wait(230);
            const auto image=launch->grab().toImage();const auto dpr=image.devicePixelRatio();
            const auto inside=image.pixelColor(image.width()/2,qRound(5*dpr));
            int contrast=0;
            // At fractional DPR the stroke straddles adjacent physical pixels.
            for(int y=0;y<=qCeil(2*dpr);++y) {
                const auto edge=image.pixelColor(image.width()/2,y);
                contrast=qMax(contrast,qAbs(edge.alpha()-inside.alpha())+qAbs(edge.red()-inside.red())+
                               qAbs(edge.green()-inside.green())+qAbs(edge.blue()-inside.blue()));
            }
            check(contrast>30,
                  "persistent outline "+state);
            launch->grab().save(out.filePath("launcher-"+state+".png"));
        };
        outline("home");
        QTimer::singleShot(350,window,[&]{
            auto *studio=window->findChild<QWidget*>("themeStudio");
            if(!studio){check(false,"studio page");qApp->exit(2);return;}
            auto *customize=studio->findChild<QPushButton*>("studioCustomize");
            if(!customize){check(false,"customize");qApp->exit(2);return;}
            customize->click();wait(350);outline("open");
            auto *tabs=studio->findChild<QTabWidget*>("studioTabs");
            auto *tools=studio->findChild<QWidget*>("toolPane");
            tabs->setCurrentIndex(4);wait(80);
            studio->findChild<QPushButton*>("studioAddText")->click();wait(80);
            for(int width:{330,360,420}) {
                tools->setFixedWidth(width);wait(100);
                for(int page=0;page<tabs->count();++page) {
                    tabs->setCurrentIndex(page);wait(100);
                    auto *area=qobject_cast<QScrollArea*>(tabs->currentWidget());
                    const int space=area->viewport()->width();
                    log<<"width "<<width<<" page "<<page<<" viewport "<<space<<" content "<<area->widget()->width()
                       <<" overflow "<<area->horizontalScrollBar()->maximum()<<Qt::endl;
                    check(area->widget()->width()<=space && area->horizontalScrollBar()->maximum()==0,"no sideways range");
                    check(area->horizontalScrollBarPolicy()==Qt::ScrollBarAlwaysOff,"no horizontal scrollbar");
                    for(auto *control:area->widget()->findChildren<QWidget*>()) {
                        if(!control->isVisibleTo(area->widget()) || !(qobject_cast<QComboBox*>(control) || qobject_cast<QSpinBox*>(control) ||
                           qobject_cast<QSlider*>(control) || qobject_cast<QAbstractButton*>(control))) continue;
                        const int left=control->mapTo(area->widget(),QPoint()).x();
                        check(left>=0 && left+control->width()<=space,"fits "+QString(control->metaObject()->className()));
                        if(auto *spin=qobject_cast<QSpinBox*>(control))
                            check(spin->buttonSymbols()==QAbstractSpinBox::NoButtons,"no native spinner buttons");
                    }
                    if(page==3) {
                        auto sliders=area->findChildren<QSlider*>();
                        if(!sliders.isEmpty()) {
                            auto *slider=sliders.first();
                            const int original=slider->value();
                            auto mouse=[&](QEvent::Type type,QPointF pos,Qt::MouseButtons buttons){
                                QMouseEvent e(type,pos,slider->mapToGlobal(pos.toPoint()),Qt::LeftButton,buttons,Qt::NoModifier);
                                QApplication::sendEvent(slider,&e);
                            };
                            mouse(QEvent::MouseButtonPress,QPointF(slider->width()-8,14),Qt::LeftButton);
                            check(slider->value()==slider->maximum(),"drag slider to end");
                            mouse(QEvent::MouseMove,QPointF(8,14),Qt::LeftButton);
                            mouse(QEvent::MouseButtonRelease,QPointF(8,14),Qt::NoButton);
                            check(slider->value()==slider->minimum() && !slider->isSliderDown(),"drag slider to start");
                            slider->setValue(original);
                        }
                    }
                    if(width==360 && (page==0 || page==3 || page==5)) {
                        area->verticalScrollBar()->setValue(0);
                        studio->grab().save(out.filePath(QString("page-%1.png").arg(page)));
                    }
                }
            }
            studio->findChild<QPushButton*>("studioApply")->click();
        });
        launch->click();wait(250);outline("closed");
        log<<"errors "<<errors<<Qt::endl;qApp->exit(errors?2:0);
    });
}
Q_COREAPP_STARTUP_FUNCTION(studioCheck)
