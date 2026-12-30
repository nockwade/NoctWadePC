#pragma once
#include <QComboBox>
#include <QFontComboBox>
#include <QListView>
#include <QPainter>
#include <QScreen>
#include <QStyledItemDelegate>

namespace Noctwade {
class ChoiceArrow final : public QWidget {
public:
    explicit ChoiceArrow(QComboBox *box):QWidget(box) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedSize(24,18);
        box->installEventFilter(this);
    }
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::Resize || event->type()==QEvent::Show) {
            move(parentWidget()->width()-27,(parentWidget()->height()-height())/2);
            raise();
        }
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().text(),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{8,7},{12,11},{16,7}});
    }
};
// Keep Qt's model, keyboard navigation, activation and editable font search.
class ChoiceMenu final : public QStyledItemDelegate {
    QComboBox *box;
    bool fonts;
    QWidget *popup;
public:
    explicit ChoiceMenu(QComboBox *combo):QStyledItemDelegate(combo),box(combo),
        fonts(qobject_cast<QFontComboBox*>(combo)),popup(combo->view()->window()) {
        combo->setMaxVisibleItems(8);
        if (combo->styleSheet().isEmpty()) {
            combo->setStyleSheet("QComboBox::drop-down{width:28px;border:none;}QComboBox::down-arrow{image:none;}");
            new ChoiceArrow(combo);
        }
        auto *list=combo->view();
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setStyleSheet("QAbstractItemView {background:palette(base);color:palette(text);border:1px solid palette(midlight);padding:4px;outline:none;}");
        combo->setItemDelegate(this);
        popup->installEventFilter(this);
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        if (obj==popup && event->type()==QEvent::Show) {
            // QFontComboBox normally opens a popup 5/3 as wide as the field.
            const auto bounds=box->screen()->availableGeometry().adjusted(4,4,-4,-4);
            const int width=qMin(bounds.width(),qMax(100,box->width()));
            const int x=qBound(bounds.left(),box->mapToGlobal(QPoint()).x(),bounds.right()-width+1);
            popup->setMinimumWidth(width);
            popup->resize(width,popup->height());
            popup->move(x,popup->y());
        }
        return QStyledItemDelegate::eventFilter(obj,event);
    }
    QSize sizeHint(const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        return {opt.fontMetrics.horizontalAdvance(index.data().toString())+54,qMax(36,opt.fontMetrics.height()+14)};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &idx) const override {
        p->save();p->setRenderHint(QPainter::Antialiasing);
        p->setClipRect(opt.rect,Qt::IntersectClip);
        const auto r=opt.rect.adjusted(0,1,0,-1);
        const auto pal=box->palette();
        const bool current=box->currentIndex()==idx.row();
        p->setPen(Qt::NoPen);
        if (opt.state&(QStyle::State_MouseOver|QStyle::State_Selected)) {
            p->setBrush(pal.highlight());p->drawRoundedRect(r,6,6);
        }
        if (!(opt.state&QStyle::State_Enabled))p->setOpacity(.5);
        if (current) {
            auto c=r.center();c.setX(r.right()-16);
            p->setPen(QPen(pal.link(),2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p->drawPolyline(QPolygon{c+QPoint(-5,0),c+QPoint(-2,3),c+QPoint(5,-4)});
        }
        auto text=r.adjusted(10,0,-30,0);
        auto name=idx.data().toString();
        auto font=box->font();
        if (fonts && text.width()>200) {
            QFont sample(name);sample.setPixelSize(17);
            p->setFont(sample);p->setPen(pal.text().color());
            p->drawText(text,Qt::AlignVCenter|Qt::AlignRight,"Aa");text.adjust(0,0,-46,0);
        } else if (!fonts) {
            const auto icon=idx.data(Qt::DecorationRole).value<QIcon>();
            if(!icon.isNull()){icon.paint(p,text.left(),r.center().y()-8,16,16);text.adjust(24,0,0,0);}
        }
        p->setFont(font);p->setPen(pal.text().color());
        p->drawText(text,Qt::AlignVCenter|Qt::AlignLeft,QFontMetrics(font).elidedText(name,Qt::ElideRight,text.width()));
        p->restore();
    }
};
inline void styleChoices(QWidget *page) {
    for (auto *box:page->findChildren<QComboBox*>()) {
        if (qobject_cast<QListView*>(box->view()) && !dynamic_cast<ChoiceMenu*>(box->itemDelegate()))
            new ChoiceMenu(box);
    }
}
}
