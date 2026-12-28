#pragma once
#include <QPainter>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>
#include <utility>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
// One outgoing image per region. The destination is live, including its focus
// and shortcuts. Do not spend the animation budget constructing the next page.
class PageTurn final : public QWidget {
    QPixmap previous;
    QVariantAnimation flight;
    QPoint direction;
    QColor surface;
    bool started = false;

    PageTurn(QWidget *owner, const QRect &box, QPixmap image, QPoint shift, QColor background)
        : QWidget(owner), previous(std::move(image)), direction(shift), surface(background) {
        setObjectName("nwPageTurn");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setGeometry(box);
        flight.setDuration(shift.isNull() ? 150 : shift.x() ? 210 : 165);
        flight.setEasingCurve(QEasingCurve::OutQuad);
        flight.setStartValue(0.); flight.setEndValue(1.);
        connect(&flight,&QVariantAnimation::valueChanged,this,[this]{update();});
        connect(&flight,&QVariantAnimation::finished,this,[this]{dismiss();});
        owner->installEventFilter(this);
        show();raise();
    }
    void dismiss() {
        flight.stop();
        hide();
        previous = {};
        deleteLater();
    }
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::Hide || (started && event->type()==QEvent::Resize)) dismiss();
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        if (!started) {
            started=true;
            QTimer::singleShot(0,this,[this]{if (isVisible()) flight.start();});
        }
        QPainter p(this);
        const qreal t=flight.currentValue().toReal();
        // A single dissolve for palette changes. For navigation, lift the
        // outgoing text away early, keeping the incoming page stationary.
        const qreal fade=t*t*(3.-2.*t);
        if (!direction.isNull()) {
            p.setOpacity(.48*(1.-fade));
            p.fillRect(rect(),surface);
        }
        p.setOpacity(1.-fade);
        const qreal dpr=devicePixelRatioF();
        const auto offset=[=](int d){return qRound(d*t*dpr)/dpr;};
        p.drawPixmap(QPointF(offset(direction.x()),offset(direction.y())),previous);
    }
    static PageTurn *active(QWidget *owner) {
        for (auto *w:owner->findChildren<QWidget*>("nwPageTurn",Qt::FindDirectChildrenOnly))
            if (w->isVisible()) return static_cast<PageTurn*>(w);
        return nullptr;
    }
public:
    static bool raiseOver(QWidget *owner) {
        if (auto *turn=active(owner)) {turn->raise();return true;}
        return false;
    }
    static void enter(QWidget *workspace) {
        // A direct jump from another editor already has its outgoing image.
        if (!raiseOver(workspace->parentWidget())) from(workspace);
    }
    static void from(QWidget *source, QPoint shift={-7,0}) {
        if (!source || !source->isVisible() || source->size().isEmpty()) return;
        auto *owner=source->parentWidget();
        if (!owner) return;
        auto *old=active(owner);
        if (!MotionPrefs::enabled()) {
            if (old) old->dismiss();
            return;
        }
        // Reverse a rapid click from the pixels currently on screen, not
        // from the still-covered page. Don't stack full-size pixmaps.
        const auto box=source->geometry();
        // Include the backdrop behind transparent scroll viewports, otherwise
        // both sets of labels are visible before the first frame.
        auto image=owner->grab(box);
        if (old) old->dismiss();
        if (!image.isNull()) new PageTurn(owner,box,std::move(image),shift,source->palette().window().color());
    }
};

// QDialog::finished fires *after* hiding the form. Capture the complete
// embedded page at done(), after validation, for Back, Esc and Save alike.
template<class Dialog>
class ReturningPage final : public Dialog {
    QWidget *panel;
public:
    template<class... Args>
    explicit ReturningPage(QWidget *shell, Args&&... args)
        : Dialog(std::forward<Args>(args)...), panel(shell ? shell : this) {}
    void done(int result) override {
        PageTurn::from(panel,{7,0});
        Dialog::done(result);
    }
};
}
