#pragma once

#include <QApplication>
#include <functional>
#include <QClipboard>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QTimer>
#include <QVBoxLayout>
#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QComboBox>
#include <QCheckBox>
#include <QGroupBox>
#include <QUrl>
#include <QMouseEvent>

#include "include/ui/utils/PageTurn.hpp"

namespace Noctwade {
namespace Onboarding {
// Never put the secret into a second editable field, tooltip or accessible label.
// A blurred password field shows the origin for recognition, not the token.
class LinkSummary final : public QLabel {
    QLineEdit *input;
public:
    explicit LinkSummary(QLineEdit *field):QLabel(field),input(field) {
        setObjectName("linkSummary");setAttribute(Qt::WA_TransparentForMouseEvents);
        setTextFormat(Qt::PlainText);input->installEventFilter(this);
        connect(input,&QLineEdit::textChanged,this,[this]{sync();});sync();
    }
    void sync() {
        const QUrl value(input->text().trimmed());
        if (input->hasFocus() || input->echoMode()!=QLineEdit::Password || value.host().isEmpty() ||
            (value.scheme()!="https" && value.scheme()!="http")) {hide();return;}
        setGeometry(34,5,qMax(0,input->width()-68),input->height()-10);
        const auto origin=value.scheme()+"://"+value.host()+QStringLiteral("/••••••••••");
        setText(fontMetrics().elidedText(origin,Qt::ElideMiddle,width()-12));show();raise();
    }
    bool eventFilter(QObject *,QEvent *event) override {
        if(event->type()==QEvent::FocusOut || event->type()==QEvent::FocusIn || event->type()==QEvent::Resize)sync();
        return false;
    }
};
class OptionCaption final : public QLabel {
    QCheckBox *check;
public:
    OptionCaption(QCheckBox *c,QWidget *host):QLabel(c->text(),host),check(c) {
        setTextFormat(Qt::PlainText);setBuddy(c);setWordWrap(true);setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button()==Qt::LeftButton && rect().contains(e->pos()))check->click();
    }
};
inline QString text(const char *source) {return QCoreApplication::translate("SubscriptionPage",source);}

// Keep monochrome symbols crisp at fractional Windows display scales.
enum class Symbol { Server, Paste, Link, Lock, Plus, Back, Chevron };
inline QIcon icon(Symbol symbol,QColor color, int size=18) {
    QPixmap pm(size*3,size*3);pm.fill(Qt::transparent);
    QPainter p(&pm);p.setRenderHint(QPainter::Antialiasing);p.scale(pm.width()/24.,pm.height()/24.);
    p.setPen(QPen(color,symbol==Symbol::Server?.61:1.75,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch(symbol) {
    case Symbol::Server:
        for (auto y:{7.5,16.5}) {
            p.drawRoundedRect(QRectF(.85,y-3.65,22.3,7.3),1.7,1.7);
            p.drawEllipse(QPointF(4.5,y),.8,.8);p.drawLine(QPointF(11.5,y),QPointF(20,y));
        }break;
    case Symbol::Link:
        p.drawArc(QRectF(2,7,10,10),90*16,180*16);p.drawArc(QRectF(12,7,10,10),-90*16,180*16);
        p.drawLine(7,7,10,7);p.drawLine(7,17,10,17);p.drawLine(14,7,17,7);p.drawLine(14,17,17,17);p.drawLine(8,12,16,12);break;
    case Symbol::Paste:
        p.drawRoundedRect(QRectF(8,2,8,4),1.5,1.5);
        p.drawPolyline(QPolygonF{{8,4},{5,4},{5,21},{19,21},{19,4},{16,4}});break;
    case Symbol::Lock:
        p.drawRoundedRect(QRectF(4,10,16,11),2,2);p.drawArc(QRectF(8,2,8,10),0,180*16);
        p.drawLine(8,7,8,10);p.drawLine(16,7,16,10);p.drawLine(12,15,12,17);break;
    case Symbol::Plus: p.drawLine(4,12,20,12);p.drawLine(12,4,12,20);break;
    case Symbol::Back: p.drawLine(4,12,19,12);p.drawPolyline(QPolygonF{{10,6},{4,12},{10,18}});break;
    case Symbol::Chevron: p.drawPolyline(QPolygonF{{6,9},{12,15},{18,9}});break;
    }
    p.end();pm.setDevicePixelRatio(3);return QIcon(pm);
}
inline QPushButton *button(QWidget *host,const QString &label,const QString &id) {
    auto *b=new QPushButton(id=="expand" ? label : QStringLiteral("  ")+label,host); b->setAccessibleName(label); b->setObjectName(id);b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor); b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);return b;
}
inline QLabel *label(QWidget *host,const QString &str,const QString &id) {
    auto *l=new QLabel(str,host); l->setObjectName(id); l->setTextFormat(Qt::PlainText);
    l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);l->setWordWrap(true); return l;
}
inline QColor actionInk(const QPalette &pal) {
    return qGray(pal.link().color().rgb())>144 ? QColor("#161b12") : QColor("white");
}
inline void polish(QWidget *page) {
    const auto pal=page->palette();const auto accent=pal.link().color();
    const auto muted=pal.placeholderText().color();auto line=pal.text().color();line.setAlpha(31);
    page->setStyleSheet(QStringLiteral(R"(
        #welcomePage, #subscriptionPage, #subscriptionBody, #subscriptionScroll, #subscriptionScroll > QWidget {background:transparent; border:none;}
        QLabel {font-size:14px;color:%1; background:transparent;border:none;padding:0;}
        QLabel#pageTitle {font-size:26px;font-weight:600;letter-spacing:-0.8px;}
        QLabel#muted {font-size:15px;color:%2;}
        QLabel#linkSummary {background:%3;padding:0 6px;}
        QLabel#legend {font-size:14px;font-weight:500;}
        QLabel#privacy {font-size:13px;color:%2;}
        QLabel#subError {font-size:13px;color:#ed917e;}
        QPushButton#submit {background:%5;color:%6;border:none;border-radius:8px;font-size:15px;font-weight:600;padding:0;}
        QPushButton#submit:hover {background:%7;} QPushButton#submit:pressed {background:%8;}
        QPushButton#submit:focus {border:1px solid %1;}
        QPushButton#subBack, QPushButton#expand {color:%2; background:transparent;border:none;text-align:left;padding:0;font-size:14px;font-weight:400;}
        QPushButton#expand {border-radius:0;border-top:1px solid %4;border-bottom:1px solid %4;color:%1;}
        QPushButton#expand:hover,QPushButton#subBack:hover,QPushButton#subBack:focus,QPushButton#expand:focus {color:%5;}
        QLineEdit#url, QLineEdit#name, QComboBox {background:%3; color:%1;font-size:14px;border:1px solid %4;border-radius:8px;padding:0 12px;}
        QLineEdit#url:focus,QLineEdit#name:focus,QComboBox:focus {border:1px solid %5;}
        QLineEdit#url[invalid="true"] {border-color:#ed917e;}
        QComboBox QLineEdit {background:transparent;border:none;padding:0;}
        QScrollBar:vertical {width:5px;background:transparent;}
        QScrollBar::handle:vertical {background:%4;border-radius:2px;min-height:28px;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
    )").arg(pal.text().color().name(),muted.name(),pal.button().color().name(),line.name(QColor::HexArgb),
            accent.name(),actionInk(pal).name(),accent.lighter(106).name(),accent.darker(110).name()));
    if(auto *add=page->findChild<QPushButton*>("submit"))add->setIcon(icon(Symbol::Plus,actionInk(pal)));
    if(auto *back=page->findChild<QPushButton*>("subBack"))back->setIcon(icon(Symbol::Back,muted));
    if(auto *mark=page->findChild<QLabel*>("mark"))mark->setPixmap(icon(Symbol::Server,pal.text().color(),80).pixmap(QSize(80,80),page->devicePixelRatioF()));
    if(auto *lock=page->findChild<QLabel*>("lock"))lock->setPixmap(icon(Symbol::Lock,muted).pixmap(QSize(16,16),page->devicePixelRatioF()));
}
// Paint at the window's native scale, not via a styled QLabel frame.
class KeyCap final : public QWidget {
    QString caption;
public:
    KeyCap(const QString &text,QWidget *parent):QWidget(parent),caption(text) {
        setAccessibleName(text);
        auto f=font();f.setPixelSize(14);f.setWeight(QFont::Medium);setFont(f);
        setFixedSize(qMax(28,fontMetrics().horizontalAdvance(text)+16),26);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        auto edge=palette().text().color(),fill=edge;
        edge.setAlpha(70);fill.setAlpha(17);
        p.setBrush(fill);p.setPen(QPen(edge,1));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-1.5),6,6);
        p.setPen(palette().text().color());p.drawText(rect().adjusted(0,0,0,-1),Qt::AlignCenter,caption);
    }
};
inline QWidget *welcome(QWidget *parent,QAction *action) {
    auto *page=new QWidget(parent);page->setObjectName("welcomePage");
    auto *box=new QVBoxLayout(page);box->setContentsMargins(10,10,10,10);box->setSpacing(0);
    box->addStretch(10);
    auto *mark=new QLabel(page);mark->setObjectName("mark");mark->setFixedSize(80,80);box->addWidget(mark,0,Qt::AlignHCenter);
    box->addSpacing(14);
    auto *title=label(page,text("No servers"),"pageTitle");title->setAlignment(Qt::AlignCenter);box->addWidget(title);
    box->addSpacing(12);auto *hint=new QHBoxLayout;hint->setSpacing(6);hint->addStretch();
    auto *paste=label(page,text("Paste a link with"),"muted");paste->setWordWrap(false);paste->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);hint->addWidget(paste);
    hint->addWidget(new KeyCap("Ctrl",page));
    auto *plus=new QLabel("+",page);plus->setObjectName("privacy");hint->addWidget(plus);
    hint->addWidget(new KeyCap("V",page));
    hint->addStretch();box->addLayout(hint);box->addSpacing(30);
    auto *add=button(page,text("Add subscription"),"submit");add->setFixedHeight(49);add->setMaximumWidth(260);
    auto *center=new QHBoxLayout;center->setSpacing(0);
    add->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    center->addStretch();center->addWidget(add,20);center->addStretch();box->addLayout(center);box->addStretch(9);
    QObject::connect(add,&QPushButton::clicked,action,&QAction::trigger);polish(page);return page;
}

class PageScroll final : public QScrollArea {
public:
    explicit PageScroll(QWidget *host):QScrollArea(host) {
        setObjectName("subscriptionScroll");setWidgetResizable(true);setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
protected:
    void resizeEvent(QResizeEvent *event) override {
        QScrollArea::resizeEvent(event);
        if(!widget())return;
        const int edge=qBound(15,(viewport()->width()-190)/8,42);
        widget()->layout()->setContentsMargins(edge,qBound(14,viewport()->height()/23,34),edge,18);
    }
};
class HwidConsent final : public QWidget {
    PageScroll *pane;
    QWidget *scene;
public:
    HwidConsent(QWidget *owner,QWidget *landscape,const std::function<void(bool)> &choose)
        : QWidget(owner),pane(new PageScroll(this)),scene(landscape) {
        setObjectName("hwidConsent");
        scene->setParent(this);
        scene->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *body=new QWidget;
        auto *box=new QVBoxLayout(body);
        box->setSpacing(12);box->addStretch();
        pane->setWidget(body);
        const auto accent=palette().link().color();
        auto *lock=new QLabel(body);
        lock->setPixmap(icon(Symbol::Lock,accent,44).pixmap(QSize(44,44),devicePixelRatioF()));
        box->addWidget(lock);
        auto add=[=](const char *source,const char *id) {
            box->addWidget(label(body,QCoreApplication::translate("MainWindow",source),id));
        };
        add("Share your device ID?","pageTitle");
        add("Some providers use HWID to link a subscription to one device.","muted");
        box->addSpacing(2);
        add("If enabled, providers receive:","legend");
        add("Device ID (HWID), device model, operating system and its version.","hwidFields");
        box->addSpacing(6);
        auto *skip=button(body,QCoreApplication::translate("MainWindow","Do not send"),"hwidSkip");
        auto *allow=button(body,QCoreApplication::translate("MainWindow","Enable HWID"),"hwidAllow");
        for (auto *b:{skip,allow}) {
            b->setMinimumHeight(44);box->addWidget(b);
            connect(b,&QPushButton::clicked,this,[=]{choose(b==allow);});
        }
        add("Off by default. Change it in Settings → Subscriptions or for individual subscriptions.","privacy");
        box->addStretch();
        polish(this);
        setStyleSheet(styleSheet()+QStringLiteral(R"(
            #hwidConsent #subscriptionScroll {border-right:1px solid palette(midlight);}
            #hwidConsent #legend {color:palette(link);font-weight:600;}
            #hwidConsent QPushButton {border-radius:9px;font-size:15px;font-weight:600;padding:0;
                border:1px solid palette(midlight);background:transparent;color:palette(text);}
            #hwidConsent QPushButton:hover {background:palette(highlight);}
            #hwidConsent QPushButton#hwidSkip {background:palette(link);color:%1;}
            #hwidConsent QPushButton:hover,#hwidConsent QPushButton:focus {border:2px solid palette(text);}
        )").arg(actionInk(palette()).name()));
        setFocusProxy(skip);
        qApp->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *,QEvent *event) override {
        // Don't let window shortcuts open an editor behind the first page.
        return event->type()==QEvent::Shortcut && isVisible() && window()->isActiveWindow();
    }
    void resizeEvent(QResizeEvent *) override {
        const int split=qMin(width(),qBound(324,qRound(width()*.39),544));
        pane->setGeometry(0,0,split,height());
        scene->setGeometry(split,0,width()-split,height());
    }
};

// Keep the same line edits, completers and buttons as the group editor, including
// their validators and advanced settings. Only their layout and presentation change.
template<class Fields> void buildEditor(QDialog *page, Fields *ui) {
    page->setObjectName("subscriptionPage");page->setMinimumSize(0,0);
    auto *root=ui->verticalLayout;root->setContentsMargins(0,0,0,0);root->setSpacing(0);
    ui->cat_common->hide();ui->cat_sub->hide();ui->cat_share->hide();ui->buttonBox->hide();
    auto *scroll=new PageScroll(page);root->addWidget(scroll,1);
    auto *body=new QWidget;body->setObjectName("subscriptionBody");body->setMinimumWidth(0);
    auto *box=new QVBoxLayout(body);box->setSpacing(0);box->setContentsMargins(36,30,36,18);
    auto *back=button(body,text("Back"),"subBack");back->setFixedSize(105,30);box->addWidget(back);
    QObject::connect(back,&QPushButton::clicked,page,&QDialog::reject);
    auto *escape=new QShortcut(QKeySequence(Qt::Key_Escape),page);escape->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(escape,&QShortcut::activated,page,&QDialog::reject);
    box->addSpacing(14);box->addStretch(1);
    box->addWidget(label(body,text("New subscription"),"pageTitle"));box->addSpacing(10);
    box->addWidget(label(body,text("Copy the link from your provider's account page and paste it here."),"muted"));box->addSpacing(30);
    auto *urlLabel=label(body,text("Subscription link"),"legend");box->addWidget(urlLabel);box->addSpacing(10);
    auto *url=ui->url;url->setFixedHeight(48);url->setAccessibleName(urlLabel->text());
    const auto muted=page->palette().placeholderText().color();
    auto *link=url->addAction(icon(Symbol::Link,muted),QLineEdit::LeadingPosition);link->setEnabled(false);
    auto *paste=url->addAction(icon(Symbol::Paste,muted),QLineEdit::TrailingPosition);paste->setToolTip(text("Paste from clipboard"));
    QObject::connect(paste,&QAction::triggered,url,[url]{url->setText(QApplication::clipboard()->text().trimmed());url->setFocus();});
    box->addWidget(url);url->show();box->addSpacing(25);
    auto *summary=new LinkSummary(url);
    QObject::connect(ui->revealUrl,&QPushButton::toggled,summary,&LinkSummary::sync);
    auto *nameLabel=label(body,text("Name (optional)"),"legend");box->addWidget(nameLabel);box->addSpacing(10);
    ui->name->setFixedHeight(48);ui->name->setAccessibleName(nameLabel->text());ui->name->setPlaceholderText(text("Provider name"));
    box->addWidget(ui->name);ui->name->show();box->addSpacing(32);
    auto *expand=button(body,text("Additional settings"),"expand");expand->setCheckable(true);expand->setFixedHeight(54);
    // Draw the arrow independently: the label stays left aligned in narrow panels.
    auto *arrow=new QLabel(expand);arrow->setAttribute(Qt::WA_TransparentForMouseEvents);
    const auto chevron=icon(Symbol::Chevron,muted).pixmap(QSize(18,18),page->devicePixelRatioF());arrow->setPixmap(chevron);
    auto *arrowRow=new QHBoxLayout(expand);arrowRow->setContentsMargins(0,0,0,0);arrowRow->addStretch();arrowRow->addWidget(arrow);
    box->addWidget(expand);
    auto *extra=new QWidget(body);auto *options=new QVBoxLayout(extra);options->setSpacing(11);options->setContentsMargins(0,14,0,4);
    for (auto *c:{ui->skip_auto_update,ui->import_sub_route,ui->hide_card,ui->auto_clear_unavailable}) {
        auto *row=new QHBoxLayout;auto *caption=new OptionCaption(c,extra);
        c->setAccessibleName(c->text());c->setText({});row->addWidget(c,0,Qt::AlignVCenter);c->show();row->addWidget(caption,1);options->addLayout(row);
    }
    const auto field=[&](QLabel *key,QComboBox *combo){
        options->addWidget(label(extra,key->text(),"legend"));combo->setAccessibleName(key->text());
        combo->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);combo->setFixedHeight(38);options->addWidget(combo);combo->show();
    };
    field(ui->front_proxy_l,ui->front_proxy);field(ui->landing_proxy_l,ui->landing_proxy);field(ui->route_l,ui->route);
    for(auto *b:{ui->revealUrl,ui->advanced}) { b->setAutoDefault(false);options->addWidget(b);b->show(); }
    box->addWidget(extra);extra->hide();
    QObject::connect(expand,&QPushButton::toggled,extra,[=](bool visible){
        // Mask a revealed URL before capturing the outgoing state.
        if (!visible) ui->revealUrl->setChecked(false);
        PageTurn::from(scroll->viewport(), {0,visible ? -4 : 4});
        extra->setVisible(visible);
        arrow->setPixmap(visible?chevron.transformed(QTransform().rotate(180)):chevron);
        QTimer::singleShot(0,scroll,[=]{
            if (visible==expand->isChecked())
                scroll->ensureWidgetVisible(visible?static_cast<QWidget*>(ui->skip_auto_update):expand,0,30);
        });
    });
    auto *error=label(body,{},"subError");error->hide();box->addWidget(error);box->addSpacing(24);
    auto *submit=button(body,text("Add subscription"),"submit");submit->setFixedHeight(46);box->addWidget(submit);
    QObject::connect(submit,&QPushButton::clicked,ui->buttonBox,&QDialogButtonBox::accepted);
    for (auto *input:{static_cast<QLineEdit*>(url),ui->name}) {
        QObject::connect(input,&QLineEdit::returnPressed,submit,&QPushButton::click);
        QObject::connect(input,&QLineEdit::textChanged,error,&QWidget::hide);
    }
    box->addSpacing(15);auto *foot=new QHBoxLayout;foot->setSpacing(6);foot->addStretch();
    auto *lock=new QLabel;lock->setObjectName("lock");foot->addWidget(lock);
    auto *privacy=label(body,text("The link is stored only on this device."),"privacy");
    privacy->setAlignment(Qt::AlignCenter);privacy->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);

    foot->addWidget(privacy,16);foot->addStretch();box->addLayout(foot);
    box->addStretch(4);scroll->setWidget(body);page->setFocusProxy(url);
    QWidget::setTabOrder(back,url);QWidget::setTabOrder(url,ui->name);QWidget::setTabOrder(ui->name,expand);
    polish(page);
    privacy->ensurePolished();
    privacy->setMaximumWidth(privacy->fontMetrics().horizontalAdvance(privacy->text())+12);
}
} // namespace Onboarding
} // namespace Noctwade
