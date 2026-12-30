#include "include/ui/utils/ChoiceMenu.hpp"
#include "include/ui/utils/MotionTrack.hpp"
#include "include/ui/utils/PageTurn.hpp"
#include "include/ui/utils/SmoothWheel.hpp"
#include "include/database/SettingsSchema.h"
#include <QFormLayout>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QPainterPath>
#include <QTextDocument>
#include "include/global/Utils.hpp"
#include "include/ui/stats/dialog_traffic_stats.h"
#include "include/ui/group/GroupItem.h"
#include "include/database/GroupsRepo.h"
#include "include/engine/EngineEvents.h"
#include "include/configs/sub/GroupUpdater.hpp"
#include "include/ui/utils/GuiUtils.hpp"
#include <QScrollArea>
#include <QShortcut>
#include <QTabBar>
#include <QFileDialog>
#include <QSaveFile>
#include <QGroupBox>
#include <QPainter>
#include <QScrollBar>
#include <QCompleter>
#include <QHeaderView>
#include <QTableWidget>
#include <QProgressBar>
#include <QDialogButtonBox>
#include <cmath>

namespace Desk {
QLabel *label(QString text,int size=14,bool strong=false){
    auto *l=new QLabel(text);l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QString("font-size:%1px;font-weight:%2;background:transparent;border:none").arg(size).arg(strong?600:400));return l;
}
QPushButton *action(QString text,QString id={}){
    auto *b=new QPushButton(text);b->setObjectName(id);b->setCursor(Qt::PointingHandCursor);b->setMinimumHeight(36);b->setAutoDefault(false);return b;
}
// Keep a single continuous spine. The active segment and its background
// share the same baseline; no detached elbows at fractional display scales.
class Subcategory final : public QPushButton {
    bool first, last;
    qreal active=0, hover=0;
    QVariantAnimation selection, highlight;
public:
    Subcategory(QString text, bool start, bool end) : QPushButton(text), first(start), last(end) {
        setProperty("subsetting", true);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(31);
        connect(&selection,&QVariantAnimation::valueChanged,this,[this](QVariant v){active=v.toReal();update();});
        connect(&highlight,&QVariantAnimation::valueChanged,this,[this](QVariant v){hover=v.toReal();update();});
        connect(this,&QPushButton::toggled,this,[this](bool on){
            Noctwade::retarget(selection,active,on?1.:0.,155,this);
        });
    }
    void enterEvent(QEnterEvent *e) override {
        QPushButton::enterEvent(e);
        Noctwade::retarget(highlight,hover,1.,115,this);
    }
    void leaveEvent(QEvent *e) override {
        QPushButton::leaveEvent(e);
        Noctwade::retarget(highlight,hover,0.,155,this);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool keyboard=hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const auto accent=palette().link().color();
        auto line=palette().text().color();
        line.setAlpha(46);
        const qreal x=16, y=height()*.5;
        p.setPen(Qt::NoPen);
        p.setBrush(line);
        p.drawRect(QRectF(x-.5,first?4:0,1,height()-(first?4:0)-(last?4:0)));
        const QRectF row=QRectF(rect()).adjusted(x,1.5,-1,-1.5);
        if (active>0 || hover>0 || keyboard) {
            auto wash=accent;
            wash.setAlpha(qRound(active*31+hover*11+(isDown()?12:0)));
            p.setBrush(wash);
            p.setPen(keyboard ? QPen(accent,1.) : QPen(Qt::NoPen));
            p.drawRoundedRect(row.adjusted(6,0,0,0),7,7);
        }
        if (active>0) {
            p.setOpacity(active);
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            const qreal half=(height()-12)*.5*active;
            p.drawRoundedRect(QRectF(x-1.5,y-half,3,2*half),1.5,1.5);
        }
        // Native pressed offsets and changing font weights move the label by a pixel.
        p.setOpacity(1.);
        p.setPen(isChecked() ? accent : palette().color(hover>0 || keyboard ? QPalette::Text : QPalette::PlaceholderText));
        const auto textBox=rect().adjusted(34,0,-3,0);
        p.drawText(textBox,Qt::AlignVCenter|Qt::AlignLeft,fontMetrics().elidedText(text(),Qt::ElideRight,textBox.width()));
    }
};

// A stacked widget normally reports the largest minimum of *all* pages.
// Let the outer scroll area follow only the current pane, even after reflow.
class PaneFit final : public QWidget {
    QTabWidget *tabs;
    bool scheduled=false;
public:
    explicit PaneFit(QTabWidget *t) : QWidget(t->parentWidget()),tabs(t) {
        // Propagating QTabWidget::heightForWidth to QScrollArea also leaks
        // wrapped labels on inactive tabs. Expose just this wrapper's minimum.
        delete parentWidget()->layout()->replaceWidget(t,this);
        t->setParent(this);t->show();
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        for(int i=0;i<t->count();++i) t->widget(i)->installEventFilter(this);
        connect(t,&QTabWidget::currentChanged,this,[this]{fit();});
        fit();
    }
    void fit() {
        auto *current=tabs->currentWidget();if(!current)return;
        auto size=current->minimumSizeHint().expandedTo(current->minimumSize());
        if (current->hasHeightForWidth())
            size.setHeight(qMax(size.height(),current->heightForWidth(qMax(size.width(),width()))));
        if (!tabs->tabBar()->isHidden())size.rheight()+=tabs->tabBar()->sizeHint().height()+5;
        setMinimumSize(size.expandedTo(QSize(0,0)));
    }
    void resizeEvent(QResizeEvent *) override {tabs->setGeometry(rect());}
    bool eventFilter(QObject *obj,QEvent *event) override {
        if(!scheduled && obj==tabs->currentWidget() && (event->type()==QEvent::LayoutRequest || event->type()==QEvent::Resize)) {
            scheduled=true;
            QTimer::singleShot(0,this,[this]{scheduled=false;fit();});
        }
        return false;
    }
};

class DeskLayout final : public QWidget {
public:
    QVBoxLayout *main=nullptr;
    QVBoxLayout *side=nullptr;
    QFrame *rail=nullptr;
    explicit DeskLayout(QWidget *parent) : QWidget(parent) {}
    void resizeEvent(QResizeEvent *) override {
        if(!main || !side)return;
        const bool slim=width()<1160;
        const bool low=height()<690;
        const int x=slim ? 19 : 36;
        main->setContentsMargins(x,low?17:26,x,low?14:22);
        main->setSpacing(low?12:18);
        side->setContentsMargins(slim?10:16,low?10:18,slim?10:16,low?10:20);
        if(rail) {
            rail->setFixedWidth(slim?218:238);
            for(int i=1;i<=10;++i)
                if(auto *b=rail->findChild<QPushButton*>("category"+QString::number(i))) b->setFixedHeight(low?28:31);
        }
    }
};

class Toggle final : public QCheckBox {
    QVariantAnimation slide;
    qreal value=0;
public:
    Toggle() {
        setCursor(Qt::PointingHandCursor);
        slide.setDuration(155);slide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&slide,&QVariantAnimation::valueChanged,this,[this](QVariant v){value=v.toReal();update();});
        connect(this,&QCheckBox::toggled,this,[this](bool on){
            Noctwade::retarget(slide,value,on?1.:0.,165,this);
        });
    }
    QSize sizeHint()const override{return {42,26};}
    bool hitButton(const QPoint &p)const override{return rect().contains(p);}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
        if(!isEnabled())p.setOpacity(.45);
        const auto mix=[this](QColor a,QColor b) {
            return QColor::fromRgbF(a.redF()*(1-value)+b.redF()*value,
                a.greenF()*(1-value)+b.greenF()*value,a.blueF()*(1-value)+b.blueF()*value);
        };
        p.setBrush(mix(palette().placeholderText().color(),palette().link().color()));p.drawRoundedRect(QRectF(2,3,38,20),10,10);
        p.setBrush(mix(palette().text().color(),palette().window().color()));p.drawEllipse(QPointF(12+18*value,13),7.,7.);
        if(hasFocus()){p.setPen(palette().link().color());p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(0,1,41,24),12,12);}
    }
};
class Landscape final : public QFrame {
public:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);QPainterPath clip;clip.addRoundedRect(QRectF(rect()),14,14);p.setClipPath(clip);
        auto c=palette().link().color();c.setAlpha(23);p.fillRect(rect(),c);p.translate(width()*.76,height()*.42);
        c.setAlpha(146);p.setBrush(c);p.setPen(Qt::NoPen);p.drawEllipse(QPoint(),43,43);
        for(int i=0;i<76;i++){
            QPainterPath path;for(int x=-420;x<=520;x+=3){double y=51+i*1.35-45*std::sin(x*.014+i*.014)-14*std::sin(x*.036+.04*i)-6*std::sin(x*.08+.07*i)+std::max(0,-x-100)*.3;
                if(x==-420)path.moveTo(x,y);else path.lineTo(x,y);}
            c.setAlpha(60);p.setPen(c);p.setBrush(Qt::NoBrush);p.drawPath(path);
        }
    }
};
}

void MainWindow::openScreen(Screen page, int category){
    if (QApplication::activeModalWidget()) return;
    if (dialog_is_using && page==Screen::Settings && !category) {
        if(auto *desk=centralWidget()->findChild<QWidget*>("desk");desk && desk->isVisible() && desk->findChild<DialogBasicSettings*>()){
            desk->findChild<QPushButton*>("category0")->click();return;
        }
    }
    if (dialog_is_using) {
        if (auto leave=m_leaveEditor) leave([this,page,category]{openScreen(page,category);});
        return;
    }
    auto *workspace=centralWidget()->findChild<QWidget*>("nwWorkspace");if(!workspace)return;
    setDialogInUse(true);
    auto *shell=new Desk::DeskLayout(centralWidget());shell->setObjectName("desk");
    Noctwade::PageTurn::enter(workspace);
    workspace->hide();ui->horizontalLayout_2->addWidget(shell,1);
    auto *row=new QHBoxLayout(shell);row->setContentsMargins(0,0,0,0);row->setSpacing(0);
    auto *rail=new QFrame;rail->setObjectName("deskRail");rail->setFixedWidth(page==Screen::Groups?265:238);row->addWidget(rail);
    auto *side=new QVBoxLayout(rail);side->setContentsMargins(16,18,16,20);side->setSpacing(4);
    auto *back=Desk::action("←   Главное окно","deskBack");side->addWidget(back);
    auto *left=Desk::label(page==Screen::Groups?"Подписки":"Настройки",22,true);left->setContentsMargins(10,12,0,18);side->addWidget(left);
    auto *navScroll=new QScrollArea;navScroll->setWidgetResizable(true);navScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *links=new QWidget;navScroll->setWidget(links);side->addWidget(navScroll,1);
    auto *nav=new QVBoxLayout(links);nav->setContentsMargins(0,0,5,0);nav->setSpacing(0);nav->setAlignment(Qt::AlignTop);
    auto *main=new QVBoxLayout;row->addLayout(main,1);
    auto *top=new QHBoxLayout;main->addLayout(top);
    auto *title=Desk::label({},26,true);title->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);top->addWidget(title,1);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);main->addWidget(scroll,1);
    navScroll->setObjectName("deskSections");scroll->setObjectName("deskScroll");
    for(auto *area:{scroll,navScroll}) {
        area->setFrameShape(QFrame::NoFrame);
        // Reserve the gutter before measuring wrapped labels, even on short pages.
        area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        area->verticalScrollBar()->setSingleStep(30);
        new Noctwade::SmoothWheel(area);
    }
    auto *panel=new QWidget;auto *body=new QVBoxLayout(panel);body->setContentsMargins(0,0,6,0);body->setSpacing(14);scroll->setWidget(panel);
    shell->setStyleSheet(R"(
        QWidget#desk{background:palette(window);}
        #desk QScrollArea,#desk QScrollArea > QWidget > QWidget{border:none;background:transparent;}
        #deskRail{border:none;border-right:1px solid palette(midlight);background:palette(window);}
        #deskRail QPushButton{padding:1px 10px;text-align:left;background:transparent;border:none;border-radius:7px;font-size:14px;}
        #deskRail QPushButton:hover{background:palette(base);}
        #deskRail QPushButton:checked{background:palette(highlight);color:palette(link);font-weight:600;}
        #deskRail QPushButton[subsetting="true"]{padding:0px 3px 0px 34px;font-size:13px;color:palette(placeholder-text);background:transparent;}
        #deskRail QPushButton[subsetting="true"]:hover{color:palette(text);}
        #deskRail QPushButton[subsetting="true"]:checked{color:palette(link);background:transparent;font-weight:400;}
        #desk QScrollBar {margin:0;background:transparent;border:none;}
        #desk QScrollBar:vertical {width:9px;}
        #desk QScrollBar:horizontal {height:9px;}
        #desk QScrollBar::handle {background:palette(mid);border-radius:3px;}
        #desk QScrollBar::handle:vertical {min-height:32px;margin:0px 1px;}
        #desk QScrollBar::handle:horizontal {min-width:32px;margin:1px 0px;}
        #desk QScrollBar::handle:hover {background:palette(placeholder-text);}
        #desk QScrollBar::handle:disabled {background:transparent;}
        #desk QScrollBar::add-line,#desk QScrollBar::sub-line {height:0;width:0;border:none;background:transparent;}
        #desk QScrollBar::add-page,#desk QScrollBar::sub-page {background:transparent;}
        #desk QGroupBox{font-size:15px;font-weight:600;border:1px solid palette(midlight);border-radius:11px;
            margin:5px 0px;padding:36px 12px 12px;background:palette(window);}
        #desk QGroupBox::title{subcontrol-origin:margin;subcontrol-position:top left;left:20px;top:17px;
            font-size:16px;font-weight:600;color:palette(text);}
        #desk QGroupBox QGroupBox{border:none;margin:0px;padding:27px 0px 4px;}
        #desk QGroupBox QGroupBox::title{left:6px;top:4px;}
        #desk QGroupBox > QLabel {font-size:14px;}
        #desk QCheckBox{spacing:8px;min-height:26px;font-size:14px;font-weight:400;}
        #desk QCheckBox::indicator{width:16px;height:16px;}
        #desk QCheckBox::indicator:unchecked{border:1px solid palette(placeholder-text);border-radius:4px;}
        #desk QCheckBox::indicator:unchecked:hover{border-color:palette(link);}
        #desk QCheckBox:hover{color:palette(link);}
        #desk QComboBox,#desk QLineEdit,#desk QAbstractSpinBox{min-height:24px;border:1px solid palette(midlight);
            border-radius:8px;padding:5px 9px;font-size:14px;background:palette(base);}
        #desk QComboBox{padding-right:28px;}
        #desk QPushButton:disabled,#desk QComboBox:disabled{color:palette(placeholder-text);}
        #desk QComboBox:hover,#desk QLineEdit:hover,#desk QAbstractSpinBox:hover{border-color:palette(mid);}
        #desk QLineEdit:focus,#desk QComboBox:focus,#desk QAbstractSpinBox:focus{border-color:palette(link);}
        #desk QComboBox QLineEdit,#desk QAbstractSpinBox QLineEdit{border:none;padding:0;min-height:0;background:transparent;}
        #desk QTableView,#desk QListWidget,#desk QTreeWidget,#desk QPlainTextEdit,#desk QTextEdit{
            border:1px solid palette(midlight);border-radius:9px;background:palette(base);padding:4px;}
        #desk QHeaderView::section{border:none;border-bottom:1px solid palette(midlight);padding:8px 4px;font-weight:600;}
        #desk QTableWidget::item{border-bottom:1px solid palette(midlight);padding:4px;}
        #desk QTabWidget::pane{background:transparent;border:none;}
        #desk QTabBar::tab{min-height:24px;padding:5px 12px;margin:2px 3px;border-radius:7px;}
        #desk QTabBar::tab:selected{color:palette(link);background:palette(highlight);}
        #desk QTabBar::tab:hover:!selected{background:palette(base);}
        #desk QScrollArea::corner {background:transparent;}
        #desk QFrame#routePanel,#desk QFrame#routeEmpty{border:1px solid palette(midlight);border-radius:12px;background:palette(window);}
        #desk QFrame#routeEmpty{background:palette(base);font-size:15px;padding:12px;}
        #desk QLabel#routeHeading{font-size:17px;font-weight:600;}
        #desk QComboBox#activeRoute{font-size:15px;font-weight:600;}
        #desk QPushButton#routeQuick,#desk QPushButton#addRoutePreset,#desk QPushButton#routeInsert{
            background:palette(highlight);color:palette(link);border:1px solid palette(link);font-size:14px;font-weight:600;padding:0 12px;border-radius:8px;}
        #desk QPushButton#routeQuick:hover,#desk QPushButton#addRoutePreset:hover,#desk QPushButton#routeInsert:hover{border:1px solid palette(text);}
        #desk QPushButton#routeBrowse,#desk QPushButton#openRouteGallery{color:palette(link);font-weight:600;}
        #desk QTableWidget#routeRules QHeaderView::section{font-size:13px;font-weight:600;}
        #desk QPushButton#primary{background:palette(link);color:palette(window);border:none;padding:7px 18px;font-weight:600;border-radius:8px;}
        #desk QLineEdit#deskFind{padding:8px 12px;border-radius:8px;min-width:215px;}
        #desk QFrame#settingRow{border:none;}
    )");
    QDialog *dialog=nullptr;
    if(page==Screen::Settings)dialog=new Noctwade::ReturningPage<DialogBasicSettings>(shell,this);
    if(page==Screen::Traffic)dialog=new Noctwade::ReturningPage<DialogTrafficStats>(shell,this);
    if(page==Screen::Routes)dialog=new Noctwade::ReturningPage<DialogManageRoutes>(shell,this);
    if(page==Screen::Groups)dialog=new Noctwade::ReturningPage<DialogManageGroups>(shell,this);
    if(!dialog)dialog=new Noctwade::ReturningPage<QDialog>(shell,this);
    dialog->setParent(panel,Qt::Widget);dialog->setMinimumSize(0,0);
    const auto finish=[this,workspace,shell]{
        m_leaveEditor={};
        shell->hide();shell->deleteLater();
        if (!shell->property("changingSection").toBool()) workspace->show();
        setDialogInUse(false);
        Noctwade::PageTurn::raiseOver(centralWidget());
    };
    connect(dialog,&QDialog::finished,shell,finish);
    connect(back,&QPushButton::clicked,dialog,&QDialog::reject);
    auto *esc=new QShortcut(QKeySequence(Qt::Key_Escape),shell);connect(esc,&QShortcut::activated,dialog,&QDialog::reject);
    auto *tabs=dialog->findChild<QTabWidget*>("tabWidget");
    auto *box=dialog->findChild<QDialogButtonBox*>("buttonBox");
    if(page==Screen::Settings||page==Screen::Routes||page==Screen::Traffic){
        body->addWidget(dialog);dialog->layout()->setContentsMargins(0,0,0,0);
        if(box){
            if(auto *ok=box->button(QDialogButtonBox::Ok)){ok->setText("Сохранить");ok->setObjectName("primary");}
            main->addWidget(box);
        }
    }else dialog->hide();
    // Compare the actual values accepted by the editors, not UI events or
    // repository defaults (the latter may have been normalized on display).
    std::function<bool()> dirty=[] {return false;};
    if(auto *settings=qobject_cast<DialogBasicSettings*>(dialog)) {
        dirty=[settings,initial=settings->draftValues()] {
            return !Configs::SettingsSchema::Diff(initial,settings->draftValues()).isEmpty();
        };
    } else if(auto *routes=qobject_cast<DialogManageRoutes*>(dialog)) {
        dirty=[routes,initial=routes->draftValues(),profiles=routes->draftProfiles()] {
            return !Configs::SettingsSchema::Diff(initial,routes->draftValues()).isEmpty() || profiles!=routes->draftProfiles();
        };
    }
    m_leaveEditor=[this,shell,dialog,dirty](std::function<void()> next) {
        auto response=QMessageBox::Discard;
        if (dirty()) {
            response=QMessageBox::question(this,"Настройки","Сохранить изменения перед переходом?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
            if(response==QMessageBox::Cancel)return;
        }
        // Keep the home page out of an editor-to-editor transition. Validation
        // can still keep this page open, in which case restore normal Back.
        shell->setProperty("changingSection",true);
        if(response==QMessageBox::Save)dialog->accept();else dialog->reject();
        if(shell->isHidden()) QTimer::singleShot(0,this,std::move(next));
        else shell->setProperty("changingSection",false);
    };
    const auto navigate=[this,page](Screen next,int i=0){
        if(next!=page)openScreen(next,i);
    };
    auto link=[&](QString text,Screen next,QString id){
        auto *b=Desk::action(text,id);nav->addWidget(b);b->setCheckable(page==next);b->setChecked(page==next);
        connect(b,&QPushButton::clicked,shell,[=]{b->setChecked(page==next);navigate(next);});
    };
    auto categoryButton=[nav](const QString &text,int i,int count) -> QPushButton* {
        auto *b=i ? static_cast<QPushButton*>(new Desk::Subcategory(text,i==1,i==count-1)) : Desk::action(text);
        b->setObjectName("category"+QString::number(i));nav->addWidget(b);return b;
    };
    if(page==Screen::Settings && tabs){
        auto *studio=dialog->findChild<QPushButton*>("settingsStudio");
        disconnect(studio,&QPushButton::clicked,dialog,nullptr);
        studio->setToolTip("Перейти в студию тем");
        connect(studio,&QPushButton::clicked,shell,[this]{centralWidget()->findChild<QToolButton*>("nwStudio")->click();});
        auto *iface=dialog->findChild<QGroupBox*>("interface_box");
        auto *lang=dialog->findChild<QComboBox*>("language");lang->setFixedWidth(195);lang->setItemText(0,"Системный");
        auto *langGrid=qobject_cast<QGridLayout*>(iface->layout());langGrid->setColumnStretch(0,1);langGrid->setAlignment(lang,Qt::AlignRight);
        auto *animations=dialog->findChild<QCheckBox*>("ui_animations");langGrid->addWidget(animations,1,0,1,2);
        auto *window=dialog->findChild<QGroupBox*>("window_box");window->setTitle("Окно и область уведомлений");
        dialog->findChild<QCheckBox*>("url_scheme_auto_register")->setText("Ссылки noctwade:// при запуске");
        dialog->findChild<QCheckBox*>("file_assoc_auto_register")->setText("Файлы конфигурации при запуске");
        auto *advanced=new QWidget;auto *moreLayout=new QVBoxLayout(advanced);
        for(auto name:{"groupBox_network","url_scheme_box"})moreLayout->addWidget(dialog->findChild<QGroupBox*>(name));
        moreLayout->addStretch();tabs->addTab(advanced,"Интеграция");
        tabs->tabBar()->hide();tabs->setDocumentMode(true);
        auto *find=new QLineEdit;find->setObjectName("deskFind");find->setPlaceholderText("Найти настройку");top->addWidget(find);
        auto *group=new QButtonGroup(shell);QMap<QString,int> index;
        for(int i=0;i<tabs->count();++i){
            auto text=i?tabs->tabText(i):QString("Основные");auto *b=categoryButton(text,i,tabs->count());
            b->setCheckable(true);group->addButton(b,i);index[text]=i;
            for(auto *w:tabs->widget(i)->findChildren<QWidget*>()){
                if(w->isHidden())continue;
                QString key;
                if(auto *l=qobject_cast<QLabel*>(w))key=l->text();
                if(auto *c=qobject_cast<QCheckBox*>(w))key=c->text();
                if(auto *g=qobject_cast<QGroupBox*>(w))key=g->title();
                if(!key.isEmpty()&&key.size()<90)index[text+"   /   "+key]=i;
            }
        }
        auto *suggest=new QCompleter(index.keys(),find);suggest->setFilterMode(Qt::MatchContains);suggest->setCaseSensitivity(Qt::CaseInsensitive);find->setCompleter(suggest);
        const auto choose=[tabs,scroll](int index){
            if(index==tabs->currentIndex())return;
            // Commit the new tab and its scroll position together, without
            // replaying an outgoing page snapshot on rapid navigation.
            scroll->setUpdatesEnabled(false);
            tabs->setCurrentIndex(index);
            scroll->horizontalScrollBar()->setValue(0);
            scroll->setUpdatesEnabled(true);
        };
        connect(suggest,qOverload<const QString&>(&QCompleter::activated),shell,[=](const QString &key){choose(index.value(key));find->clear();});
        connect(group,&QButtonGroup::idClicked,tabs,choose);
        auto select=[=](int i){if(auto *b=group->button(i)){
            title->setText(b->text());b->setChecked(true);scroll->verticalScrollBar()->setValue(0);
            // Do not nudge the list when a visible button is close to an edge.
            if (!navScroll->viewport()->rect().contains(QRect(b->mapTo(navScroll->viewport(),QPoint()),b->size())))
                navScroll->ensureWidgetVisible(b,0,0);
        }};
        connect(tabs,&QTabWidget::currentChanged,shell,select);
        tabs->setCurrentIndex(qBound(0,category,tabs->count()-1));select(tabs->currentIndex());
        auto *general=qobject_cast<QVBoxLayout*>(tabs->widget(0)->layout());
        for(auto id:{"interface_box","window_box","groupBox_network"}){
            auto *g=dialog->findChild<QGroupBox*>(id);if(!g)continue;
            auto *grid=qobject_cast<QGridLayout*>(g->layout());if(!grid)continue;
            for(auto *c:g->findChildren<QCheckBox*>()){
                if(c->isHidden())continue;
                int r,col,rs,cs;grid->getItemPosition(grid->indexOf(c),&r,&col,&rs,&cs);
                auto *line=new QFrame;line->setObjectName("settingRow");auto *lineRow=new QHBoxLayout(line);lineRow->setContentsMargins(0,9,0,9);
                const QMap<QString,QString> names{{"ui_animations","Анимации"},{"start_minimal","Запускать свёрнутым"},{"disable_tray","Сворачивать в трей при закрытии"},{"skip_delete_confirm","Спрашивать перед удалением профиля"}};
                const bool inverse=c->objectName()=="disable_tray"||c->objectName()=="skip_delete_confirm";
                auto *text=Desk::label(names.value(c->objectName(),c->text().replace("NoctWadePC","NoctWade PC")),15);text->setWordWrap(true);
                auto *captions=new QVBoxLayout;lineRow->addLayout(captions,1);captions->addWidget(text);
                if(c==animations||c->objectName()=="disable_tray"){
                    auto *hint=Desk::label(c==animations?"Плавные переходы, прокрутка и эффекты тем.":"Клиент продолжит работать в фоновом режиме.",13);hint->setForegroundRole(QPalette::PlaceholderText);captions->addWidget(hint);
                }
                auto *toggle=new Desk::Toggle;toggle->setAccessibleName(text->text());toggle->setObjectName("switch_"+c->objectName());toggle->setChecked(c->isChecked()!=inverse);toggle->setEnabled(c->isEnabled());toggle->setFixedSize(42,26);lineRow->addWidget(toggle);
                connect(toggle,&QCheckBox::toggled,c,[=](bool on){c->setChecked(on!=inverse);});connect(c,&QCheckBox::toggled,toggle,[=](bool on){toggle->setChecked(on!=inverse);});
                grid->removeWidget(c);c->hide();grid->addWidget(line,r,col,rs,cs);
            }
        }
        for(int i=0;i<tabs->count();++i)
            if(auto *layout=tabs->widget(i)->layout())layout->setContentsMargins(0,6,0,0);
        if(general)general->setSpacing(4);
        if(general && dialog->findChild<QCheckBox*>("switch_skip_delete_confirm")){
            auto *profiles=new QGroupBox("Профили");auto *layout=new QVBoxLayout(profiles);layout->addWidget(dialog->findChild<QCheckBox*>("switch_skip_delete_confirm")->parentWidget());general->insertWidget(2,profiles);
        }
        // Long provider URLs and translated labels must not widen the whole form.
        for (auto *combo:tabs->findChildren<QComboBox*>()) {
            if(combo==lang) continue;
            combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            combo->setMinimumContentsLength(combo->objectName()=="ntp_interval" ? 3 : 8);
            combo->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        }
        for(auto *l:tabs->findChildren<QLabel*>()) if(l->text().size()>32) l->setWordWrap(true);
    }else if(page!=Screen::Groups) {
        const QStringList names{"Основные","Внешний вид","Подключение","Проверка","Подписки","Ядро","Логи","Безопасность","Резервные копии","Диагностика","Интеграция"};
        for(int i=0;i<names.size();++i){
            auto *b=categoryButton(names[i],i,names.size());
            connect(b,&QPushButton::clicked,shell,[=]{navigate(Screen::Settings,i);});
        }
    }
    if (tabs && (page==Screen::Settings || page==Screen::Routes))new Desk::PaneFit(tabs);
    if(page!=Screen::Groups){
        nav->addSpacing(14);link("Маршрутизация",Screen::Routes,"toRoutes");
        if(ui->actionTraffic_Stats->isVisible())link("Статистика",Screen::Traffic,"toStats");
        link("Журнал событий",Screen::Journal,"toJournal");link("Обновления",Screen::Updates,"toUpdates");
        auto *about=Desk::action(ui->actionAbout->text(),"toAbout");
        side->addWidget(about);
        connect(about,&QPushButton::clicked,ui->actionAbout,&QAction::trigger);
        side->addWidget(Desk::label(QString("NoctWade PC   ·   %1").arg(NKR_VERSION),12));
    }
    if(page==Screen::Routes)title->setText("Маршрутизация");
    if(page==Screen::Traffic){
        title->setText("Статистика");
        for(auto *t:dialog->findChildren<QTableWidget*>()){t->setShowGrid(false);t->verticalHeader()->setDefaultSectionSize(42);t->verticalHeader()->hide();}
    }
    if(page==Screen::Updates){
        title->setText("Обновления");auto *bar=new QHBoxLayout;body->addLayout(bar);auto *icon=new QLabel;icon->setPixmap(windowIcon().pixmap(72,72));bar->addWidget(icon);bar->addSpacing(16);
        auto *info=new QVBoxLayout;bar->addLayout(info,1);info->addWidget(Desk::label("NoctWade PC",21,true));info->addWidget(Desk::label(QString("Версия %1").arg(NKR_VERSION)));
        auto *check=Desk::action("Проверить через GitHub Releases","primary");bar->addWidget(check);
        body->addSpacing(18);auto *status=Desk::label("Источник обновлений: nockwade/NoctWadePC");status->setObjectName("releaseStatus");status->setWordWrap(true);body->addWidget(status);
        connect(check,&QPushButton::clicked,this,&MainWindow::CheckUpdate);
        body->addSpacing(28);body->addWidget(Desk::label("Установка",17,true));auto *hint=Desk::label("Перед установкой клиент проверит контрольную сумму архива. Перезапуск прервёт текущее подключение.");hint->setWordWrap(true);body->addWidget(hint);body->addStretch();
    }
    if(page==Screen::Groups){
        auto *list=dialog->findChild<QListWidget*>("listWidget");
        auto *choices=new QListWidget;choices->setFrameShape(QFrame::NoFrame);choices->setStyleSheet("QListWidget{background:transparent;border:none} QListWidget::item{padding:14px 10px;border-radius:8px} QListWidget::item:selected{background:palette(highlight);color:palette(link)}");
        delete side->replaceWidget(navScroll,choices);navScroll->hide();
        auto *add=Desk::action("＋   Добавить подписку");side->addWidget(add);
        connect(add,&QPushButton::clicked,shell,[=,this]{dialog->reject();m_openSubscription({});});
        auto *refresh=Desk::action("Обновить все");side->addWidget(refresh);
        connect(refresh,&QPushButton::clicked,dialog->findChild<QPushButton*>("update_all"),&QPushButton::click);
        auto *update=Desk::action("Обновить");top->addWidget(update);
        auto *hero=new Desk::Landscape;hero->setMinimumHeight(172);auto *h=new QVBoxLayout(hero);h->setContentsMargins(30,26,30,26);
        h->addWidget(Desk::label("Использовано трафика"));auto *amount=Desk::label({},26,true);h->addWidget(amount);auto *progress=new QProgressBar;progress->setTextVisible(false);progress->setFixedHeight(6);progress->setMaximumWidth(320);progress->setStyleSheet("QProgressBar{border:0;background:palette(mid);border-radius:3px} QProgressBar::chunk{background:palette(link);border-radius:3px}");h->addWidget(progress);body->addWidget(hero);
        body->addSpacing(14);body->addWidget(Desk::label("Параметры подписки",18,true));
        auto field=[=](QString caption){auto *line=new QFrame;line->setObjectName("settingRow");auto *pair=new QHBoxLayout(line);pair->setContentsMargins(0,10,0,14);pair->addWidget(Desk::label(caption),1);auto *value=Desk::label({});pair->addWidget(value);body->addWidget(line);return value;};
        auto *expiry=field("Действует до"),*source=field("Источник"),*autoUpdate=field("Автообновление"),*last=field("Последнее обновление");
        auto *servers=Desk::action("Серверы");body->addWidget(servers,0,Qt::AlignLeft);body->addStretch();
        auto *bottom=new QHBoxLayout;main->addLayout(bottom);auto *edit=Desk::action("Изменить параметры"),*remove=Desk::action("Удалить группу");bottom->addWidget(edit);bottom->addStretch();bottom->addWidget(remove);
        auto id=[=]{return choices->currentItem()?choices->currentItem()->data(Qt::UserRole).toInt():-1;};
        auto display=[=]{auto g=Configs::dataManager->groupsRepo->GetGroup(id());if(!g)return;
            title->setText(g->name);const auto &sub=g->sub_info;update->setVisible(!g->url.isEmpty());
            amount->setText(sub.valid&&sub.has_quota?QuotaSize(sub.used())+"   /   "+(sub.total>0?QuotaSize(sub.total):QString("∞")):QString("Нет данных"));
            progress->setVisible(sub.valid&&sub.has_quota&&sub.total>0);progress->setValue(qRound(sub.percentUsed()));
            auto date=[](qint64 t){return t>0?QDateTime::fromSecsSinceEpoch(t).toString("dd.MM.yyyy   HH:mm"):QString("—");};
            expiry->setText(date(sub.expire));last->setText(date(g->sub_last_update));source->setText(g->url.isEmpty()?"Локальная группа":QUrl(g->url).isLocalFile()?"Локальный файл":QUrl(g->url).host());
            autoUpdate->setText(g->url.isEmpty()?"—":g->skip_auto_update?"Выключено":"По расписанию");servers->setText(QString("Показать серверы   (%1)   →").arg(g->Profiles().size()));};
        auto reload=[=]{const int selected=id()<0?Configs::dataManager->settingsRepo->current_group:id();choices->clear();int row=0;
            for(int gid:Configs::dataManager->groupsRepo->GetGroupsTabOrder()){auto g=Configs::dataManager->groupsRepo->GetGroup(gid);if(!g)continue;auto *entry=new QListWidgetItem(g->name+"\n"+QString::number(g->Profiles().size())+" серв.",choices);entry->setData(Qt::UserRole,gid);if(gid==selected)row=choices->count()-1;}
            choices->setCurrentRow(row);display();};
        connect(choices,&QListWidget::currentRowChanged,shell,display);
        connect(Engine::EngineEvents::instance(),&Engine::EngineEvents::groupsChanged,shell,reload,Qt::QueuedConnection);
        connect(Subscription::updater(),&Subscription::GroupUpdater::asyncUpdateCallback,shell,reload,Qt::QueuedConnection);reload();
        connect(servers,&QPushButton::clicked,shell,[=,this]{const int index=groupId2TabIndex(id());dialog->reject();if(index>=0)ui->tabWidget->setCurrentIndex(index);});
        auto invoke=[=](QString name){for(int i=0;i<list->count();i++){auto *it=list->item(i);if(it->data(114514).toInt()!=id())continue;
            if(auto *card=list->itemWidget(it))if(auto *b=card->findChild<QPushButton*>(name))b->click();return;}};
        connect(update,&QPushButton::clicked,shell,[=]{invoke("update_sub");});connect(edit,&QPushButton::clicked,shell,[=]{invoke("edit");});connect(remove,&QPushButton::clicked,shell,[=]{invoke("remove");});
    }
    if(page==Screen::Journal){
        title->setText("Журнал событий");auto *clear=Desk::action("Очистить"),*save=Desk::action("Экспорт");top->addWidget(clear);top->addWidget(save);
        auto *filters=new QHBoxLayout;body->addLayout(filters);auto *find=new QLineEdit;find->setObjectName("deskFind");find->setPlaceholderText("Поиск по событиям");filters->addWidget(find,1);
        auto *level=new QComboBox;level->addItems({"Все события","Отладка","Событие","Внимание","Ошибка"});filters->addWidget(level);
        auto *table=new QTableWidget(0,3);table->setHorizontalHeaderLabels({"Время","Уровень","Сообщение"});table->horizontalHeader()->setStretchLastSection(true);table->setColumnWidth(0,135);table->setColumnWidth(1,125);table->setSelectionBehavior(QAbstractItemView::SelectRows);table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->setShowGrid(false);table->verticalHeader()->hide();table->verticalHeader()->setDefaultSectionSize(38);body->addWidget(table,1);
        auto *follow=new QCheckBox("Автопрокрутка");follow->setChecked(true);main->addWidget(follow,0,Qt::AlignRight);
        auto render=[=,this]{
            const QRegularExpression stamp(R"((\d\d:\d\d:\d\d(?:\.\d+)?))");int n=0;table->setUpdatesEnabled(false);
            for(auto &line:m_logLines){int l=int(line.level)+1;if(level->currentIndex()&&level->currentIndex()!=l)continue;
                if(!line.text.contains(find->text(),Qt::CaseInsensitive))continue;
                auto t=stamp.match(line.text.left(26));if(n>=table->rowCount())table->insertRow(n);
                auto *msg=new QTableWidgetItem(line.text.mid(t.hasMatch()?t.capturedEnd():0).trimmed());msg->setToolTip(line.text.toHtmlEscaped());msg->setData(Qt::UserRole,line.text);
                table->setItem(n,0,new QTableWidgetItem(t.hasMatch()?t.captured():line.received));auto *tag=new QTableWidgetItem(level->itemText(l));if(l>=3)tag->setForeground(l==4?QColor("#ea8274"):QColor("#d9b173"));table->setItem(n,1,tag);table->setItem(n,2,msg);n++;
            }table->setRowCount(n);table->setUpdatesEnabled(true);if(follow->isChecked())table->scrollToBottom();};
        auto *timer=new QTimer(shell);timer->setSingleShot(true);timer->setInterval(260);connect(timer,&QTimer::timeout,shell,render);
        connect(ui->masterLogBrowser->document(),&QTextDocument::contentsChanged,shell,[timer]{if(!timer->isActive())timer->start();});
        connect(level,&QComboBox::currentIndexChanged,shell,render);connect(find,&QLineEdit::textChanged,shell,render);render();
        connect(clear,&QPushButton::clicked,shell,[=,this]{clearJournal();render();});
        connect(save,&QPushButton::clicked,shell,[=,this]{auto path=QFileDialog::getSaveFileName(this,"Экспорт журнала","NoctWade.log");if(path.isEmpty())return;QSaveFile file(path);bool ok=file.open(QIODevice::WriteOnly);for(int i=0;ok&&i<table->rowCount();++i){auto bytes=(table->item(i,2)->data(Qt::UserRole).toString()+"\n").toUtf8();ok=file.write(bytes)==bytes.size();}if(!ok||!file.commit())QMessageBox::warning(this,"Экспорт",file.errorString());});
    }
    shell->main=main;shell->side=side;
    if(page!=Screen::Groups)shell->rail=rail;
    Noctwade::styleChoices(shell);
    shell->show();
    const QString target = page==Screen::Settings ? "category"+QString::number(category) :
        page==Screen::Routes ? "toRoutes" : page==Screen::Journal ? "toJournal" : page==Screen::Traffic ? "toStats" : "toUpdates";
    if(auto *selected=links->findChild<QPushButton*>(target))
        QTimer::singleShot(0,selected,[selected,navScroll]{navScroll->ensureWidgetVisible(selected,0,6);});
    Noctwade::PageTurn::raiseOver(centralWidget());
}
