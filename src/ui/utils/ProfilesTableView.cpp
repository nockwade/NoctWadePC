#include <QTextDocument>
#include "include/ui/widget/FlagTile.hpp"
#include "include/ui/utils/LatencyGrade.h"
#include "include/global/CountryHelper.hpp"
#include <QMouseEvent>
#include <QRegularExpression>
#include "include/ui/utils/ProfilesTableView.h"
#include "include/ui/utils/MotionPrefs.h"
#include "include/ui/utils/ProfilesTableMotion.h"
#include "include/ui/utils/ProfilesTableVerticalHeader.h"
#include "include/ui/utils/ProfilesTableFilterHeader.h"
#include "include/ui/utils/ProfilesFilterProxyModel.h"
#include "include/ui/utils/ProfilesTableModel.h"
#include "include/ui/utils/ServiceIcons.h"
#include "include/ui/utils/ItemViewFit.h"
#include "include/ui/setting/ThemeManager.hpp"
#include <QApplication>
#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QPaintEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <QToolButton>
#include <QPainterPath>
#include <optional>
#include <cmath>

QString Noctwade::nodeFlag(const QString &title, const QString &tested) {
    static const QRegularExpression flags(QStringLiteral("[\\x{1F1E6}-\\x{1F1FF}]{2}"));
    const auto match = flags.match(title);
    if (match.hasMatch()) return match.captured();
    // Only match complete country names, never host suffixes or arbitrary pairs in a UUID.
    static const QHash<QString, QString> countries = [] {
        QHash<QString, QString> result;

        for (auto it = CountryMap.cbegin(); it != CountryMap.cend(); ++it) {
            result.insert(it.key().toCaseFolded(),it.value());

        }
        const QStringList names=QStringLiteral("Швеция SE|Латвия LV|Эстония EE|Польша PL|Финляндия FI|Италия IT|Норвегия NO|Швейцария CH|Великобритания GB|Франция FR|Канада CA|Беларусь BY|Австрия AT|Бельгия BE|Болгария BG|Грузия GE|Турция TR|Украина UA|Казахстан KZ|Япония JP|Китай CN|Испания ES|Сингапур SG|Израиль IL|Индия IN|ОАЭ AE|Австралия AU|Румыния RO|Чехия CZ|Литва LT|Кипр CY|Венгрия HU|Дания DK|Армения AM|Молдова MD|Бразилия BR|Португалия PT|Ирландия IE|Греция GR|Гонконг HK|Сербия RS|Южная Корея KR|Тайвань TW|USA US|UK GB").split('|');
        for (const auto &pair:names) result.insert(pair.chopped(3).toCaseFolded(),pair.right(2));
        result.insert(QStringLiteral("сша"),QStringLiteral("US"));
        result.insert(QStringLiteral("россия"),QStringLiteral("RU"));
        result.insert(QStringLiteral("англия"),QStringLiteral("GB"));
        result.insert(QStringLiteral("германия"),QStringLiteral("DE"));
        result.insert(QStringLiteral("нидерланды"),QStringLiteral("NL"));
        return result;
    }();
    static const QRegularExpression separators(QStringLiteral("[^\\p{L}]+"));
    const auto words = title.toCaseFolded().split(separators, Qt::SkipEmptyParts);
    for (int i=0;i<words.size();++i) {
        for (int n=qMin(3,int(words.size())-i);n>=1;--n) {
            const auto code = countries.value(words.mid(i,n).join(' '));
            if (!code.isEmpty()) return CountryCodeToFlag(code);
        }
    }
    return tested.size()==2 && !CountryCodeToName(tested).isEmpty() ? CountryCodeToFlag(tested.toUpper()) : QString();
}

namespace {
    QRect starArea(const QRect &cell) {
        return {cell.right()-39,cell.center().y()-18,32,37};
    }
    constexpr int kProfilesTableServiceIconSize = 16;
    constexpr char16_t kUploadArrow = u'↑';

    QList<ServiceIcons::Item> profilesTableServiceItems(const QModelIndex &index) {
        if (index.column() != ProfilesTableModel::ColExitIP) return {};
        return index.data(ProfilesTableModel::ServiceItemsRole).value<QList<ServiceIcons::Item>>();
    }

    QStyle *profilesTableCellStyle(const QStyleOptionViewItem &option) {
        return option.widget != nullptr ? option.widget->style() : QApplication::style();
    }

    QRect profilesTableServiceArea(const QStyleOptionViewItem &cell) {
        return profilesTableCellStyle(cell)->subElementRect(QStyle::SE_ItemViewItemDecoration, &cell, cell.widget);
    }

    QPalette::ColorRole profilesTableInkRole(const QStyleOptionViewItem &cell) {
        return cell.state & QStyle::State_Selected && !themeManager()->softTableSelection() ? QPalette::HighlightedText : QPalette::Text;
    }

    class RowBackgroundDelegate : public QStyledItemDelegate {
    public:
        RowBackgroundDelegate(const ProfilesTableMotion *motion, QObject *parent)
            : QStyledItemDelegate(parent), m_motion(motion) {}

        static QColor washed(QColor c, int alpha) { c.setAlpha(qBound(0,alpha,255));return c; }

        void paintSignalBars(QPainter *p, const QRect &box, const QModelIndex &idx, const QPalette &palette) const {
            using M=ProfilesTableModel;
            const int ms=idx.data(M::LatencyMsRole).toInt();
            const int id=idx.data(M::ProfileIdRole).toInt();
            const auto state=m_motion->cellState(id,M::ColLatency);
            const bool hot=m_motion->latencyHovered(idx.row());
            const bool down=static_cast<ProfilesTableView *>(parent())->pressingLatency(id);
            const bool dark=palette.base().color().lightness()<128;
            const QColor accent=palette.link().color();
            auto color=palette.placeholderText().color();
            int bars=0;
            switch (latencyGradeOf(ms)) {
            case LatencyGrade::Good: bars=4; color=QColor(dark?"#66e6af":"#066b45"); break;
            case LatencyGrade::Fair: bars=3; color=QColor(dark?"#ffd07a":"#865100"); break;
            case LatencyGrade::Slow: bars=2; color=QColor(dark?"#ff968b":"#a82919"); break;
            case LatencyGrade::Stalled:
            case LatencyGrade::Failed:
                if (ms!=Configs::kLatencyInconclusive) { color=QColor(dark?"#ff968b":"#a82919"); bars=1; }
                break;
            case LatencyGrade::ConnectOnly: bars=4; color=accent; break;
            case LatencyGrade::None: break;
            }
            const qreal angle=state.pending && MotionPrefs::enabled() ? m_motion->spinnerAngle() : 0;
            const qreal t=state.flash<0 ? 1 : state.flash;
            const qreal pulse=1-t;
            if (state.pending || (!ms && hot)) color=accent;
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            p->setClipRect(box, Qt::IntersectClip);
            const int mid=box.center().y();
            // QRect::center rounds down on even widths, putting half the left stroke outside the dirty clip.
            const int w=qMin(77,box.width()-5);
            QRectF plate(QRectF(box).center().x()-w*.5,mid-11.5,w,23);
            if (down) plate.adjust(1,1,-1,-1);
            const int radius=parent()->property("terminalStyle").toBool()?0:6;
            const int opacity=down?54:hot?35:state.pending?28:ms?19:12;
            p->setPen(QPen(washed(color,(hot?104:24)+int(85*pulse)),1));
            p->setBrush(washed(color,opacity+int(49*pulse)));
            if (hot || down || state.pending || pulse>0 || !radius) p->drawRoundedRect(plate,radius,radius);
            else if (bars==4) color=washed(accent,205);
            if (pulse>0) {
                p->save();
                QPainterPath clip;clip.addRoundedRect(plate,radius,radius);p->setClipPath(clip,Qt::IntersectClip);
                const qreal pos=plate.left()+t*(w+36)-18;
                QLinearGradient sweep(pos-16,0,pos+16,0);
                sweep.setColorAt(0,washed(color,0));sweep.setColorAt(.5,washed(color,62));sweep.setColorAt(1,washed(color,0));
                p->fillRect(plate,sweep);p->restore();
            }
            const bool tiny=w<65;
            const int x=int(plate.right())-(tiny?19:26);
            const QString text=ms>0 ? QString::number(ms)+(tiny?QString():QStringLiteral(" ms")) : ms==Configs::kLatencyConnectOnly ? QStringLiteral("OK") :
                               ms==Configs::kLatencyStalled ? QStringLiteral("!") :
                               ms==Configs::kLatencyInconclusive ? QStringLiteral("?") : ms<0 ? QStringLiteral("×") : QStringLiteral("—");
            QRect txt(int(plate.left())+2,mid-10,x-int(plate.left())-5,20);
            if (state.pending) {
                p->setBrush(Qt::NoBrush);
                p->setPen(QPen(color,1.7,Qt::SolidLine,Qt::RoundCap));
                p->drawArc(QRectF(txt.center().x()-5,mid-5,10,10),int(-16*angle),232*16);
            } else if (w>40) {
                QFont f=p->font(); f.setPixelSize(tiny?10:13); f.setWeight(QFont::Medium); p->setFont(f);
                if (p->fontMetrics().horizontalAdvance(text)>txt.width()) { f.setPixelSize(10);p->setFont(f); }
                p->setPen(radius && ms>0 ? palette.text().color() : color);
                p->drawText(txt.translated(0,qRound(3*pulse*pulse)),Qt::AlignCenter,text);
            }
            p->setPen(Qt::NoPen);
            const auto off=washed(palette.text().color(),dark?52:54);
            for(int i=0;i<4;i++) {
                const qreal wave=.5+.5*std::cos(angle*.01745329-i*1.35);
                const qreal bounce=std::sin(qBound(0.,(t-i*.07)*1.6,1.)*3.141593);
                const qreal h=state.pending ? 4+wave*12 : (4+i*3.5)+bounce*3.5;
                p->setBrush(state.pending ? washed(color,85+int(170*wave)) : i<bars ? color : off);
                p->drawRoundedRect(QRectF(x+i*(tiny?3.5:5),mid+7-h,tiny?2.45:3.3,h),1.1,1.1);
            }
            p->restore();
        }

        void paintNode(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const {
            using M = ProfilesTableModel;
            const bool selected=opt.state.testFlag(QStyle::State_Selected);
            const bool running=idx.data(M::RunningRole).toBool();
            const bool terminal=parent()->property("terminalStyle").toBool();
            const qreal hover=m_motion->hoverLevel(idx.row());
            const QColor accent=opt.palette.link().color(), muted=opt.palette.placeholderText().color();
            const QColor base=terminal ? opt.palette.base().color() : opt.palette.window().color(), ink=opt.palette.text().color();
            const QRect r=opt.rect.adjusted(2,3,-2,-3);
            const int radius=terminal?0:8;
            const int mid=r.top()+r.height()/2;
            const bool narrow=r.width()<305;
            const auto chip=ProfilesTableMotion::latencyArea(opt.rect,true);
            p->save();p->setRenderHint(QPainter::Antialiasing);
            p->fillRect(opt.rect,base);
            p->setClipRect(r,Qt::IntersectClip);
            const auto tone=selected || running ? accent : ink;
            p->setBrush(washed(tone,(selected ? 27 : running ? 13 : 0)+qRound(hover*10)));
            p->setPen(Qt::NoPen);
            p->drawRoundedRect(QRectF(r).adjusted(.5,.5,-.5,-.5),radius,radius);
            if (selected && terminal) {
                // A crescent inset into the edge marks selection; the flag dot means connected.
                const QRectF disc(r.left()-8,mid-10,15,20);
                QPainterPath outer,cut;
                outer.addEllipse(disc);
                cut.addEllipse(disc.translated(-3.5,-2));
                p->fillPath(outer.subtracted(cut),accent);
            }
            paintSignalBars(p,chip,idx,opt.palette);
            // The view preserves the actual dirty bounds: QPainter's clip excludes Qt's system clip.
            if (static_cast<ProfilesTableView *>(parent())->isChipPaint(p,chip)) {p->restore();return;}
            const auto protocol=idx.siblingAtColumn(M::ColType).data().toString();
            const auto address=parent()->property("concealAddress").toBool() ? QString() : idx.siblingAtColumn(M::ColAddress).data().toString();
            const auto name=idx.data().toString().simplified();
            const auto flag=Noctwade::nodeFlag(name,idx.data(M::CountryCodeRole).toString());
            const int side=narrow?26:32;
            const int left=r.left()+(narrow?8:12);
            const QRect tile(left,mid-side/2,side,side);
            Noctwade::paintFlagTile(*p,tile,flag,opt.palette);
            if (running && (narrow || terminal)) {
                p->setPen(QPen(base,2));p->setBrush(accent);
                p->drawEllipse(tile.bottomRight(),5,5);
            }
            const int from=tile.right()+(narrow?8:12);
            const auto star=starArea(opt.rect);
            const bool showingSignal=running && !terminal && !narrow;
            const int room=qMax(0,chip.left()-from-(showingSignal ? 30 : 4));
            if (showingSignal) {
                p->setPen(QPen(accent,1.9,Qt::SolidLine,Qt::RoundCap));
                int x=chip.left()-23;
                for (int half:{2,6,4,2}) {
                    p->drawLine(x,mid-half,x,mid+half); x+=5;
                }
            }
            const bool pinned=idx.data(M::PinnedRole).toBool();
            QPolygonF shape;
            for(int i=0;i<10;++i) {
                const double angle=i*0.62831853, size=i%2 ? 4.3 : 9;
                shape << QPointF(star.center())+QPointF(size*std::sin(angle),-size*std::cos(angle));
            }
            p->setPen(QPen(pinned || hover>.5 ? accent : muted,1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p->setBrush(pinned ? QBrush(accent) : QBrush(Qt::NoBrush));
            p->drawPolygon(shape);
            QFont label=opt.font;
            label.setPixelSize(narrow?13:15);label.setWeight(QFont::DemiBold);
            p->setFont(label);p->setPen(selected||running?accent:ink);
            QString title=name;
            if (!flag.isEmpty() && title.startsWith(flag)) title=title.mid(flag.size()).trimmed();
            // Avoid repeating decorative subscription prefixes, without changing stored names.
            static const QRegularExpression badges(QStringLiteral("^[🎮⚡⭐️ ]+"));
            const auto plain=title.mid(badges.match(title).capturedLength());
            if (!plain.isEmpty()) title=plain;
            if (title.isEmpty()) title=name.isEmpty() ? (address.isEmpty()?protocol:address) : name;
            p->drawText(QRect(from,mid-21,room,22),Qt::AlignVCenter|Qt::AlignLeft,p->fontMetrics().elidedText(title,Qt::ElideRight,room));
            if (!terminal) {
                QFont detail=opt.font; detail.setPixelSize(narrow?11:13);
                p->setFont(detail); p->setPen(muted);
                QString description=protocol.toUpper();
                if (!address.isEmpty()) description+=QStringLiteral("  ·  ")+address;
                p->drawText(QRect(from,mid+1,room,21),Qt::AlignVCenter|Qt::AlignLeft,
                            p->fontMetrics().elidedText(description,Qt::ElideMiddle,room));
                p->restore(); return;
            }
            QFont small(QStringLiteral("Consolas"));small.setPixelSize(11);small.setLetterSpacing(QFont::AbsoluteSpacing,.3);
            p->setFont(small);
            const int tagWidth=qMin(room,p->fontMetrics().horizontalAdvance(protocol.toUpper())+10);
            const QRect tag(from,mid+4,tagWidth,16);
            p->setPen(Qt::NoPen);p->setBrush(washed(selected?accent:muted,26));
            p->drawRoundedRect(tag,terminal?0:3,terminal?0:3);
            p->setPen(selected?accent:muted);
            p->drawText(tag,Qt::AlignCenter,p->fontMetrics().elidedText(protocol.toUpper(),Qt::ElideRight,qMax(0,tagWidth-6)));
            const int available=room-tagWidth-7;
            if (!address.isEmpty() && available>12) {
                p->setPen(muted);
                p->drawText(QRect(tag.right()+7,mid+2,available,20),Qt::AlignVCenter|Qt::AlignLeft,p->fontMetrics().elidedText(address,Qt::ElideMiddle,available));
            }
            p->restore();
        }

        void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
            if (parent()->property("nodeList").toBool()) {
                paintNode(painter, option, index);
                return;
            }
            if (m_motion->paintsCells() || index.column()==ProfilesTableModel::ColLatency) {
                paintMoving(painter, option, index);
                return;
            }
            if (const QVariant fill = index.data(Qt::BackgroundRole); fill.canConvert<QBrush>()) {
                painter->fillRect(option.rect, qvariant_cast<QBrush>(fill));
            }
            if (const auto items = profilesTableServiceItems(index); !items.isEmpty()) {
                paintWithServices(painter, option, index, items);
            } else if (!paintSpeed(painter, option, index)) {
                QStyledItemDelegate::paint(painter, option, index);
            }
            if (ProfilesTableModel::endsPinnedBlock(index)) {
                painter->fillRect(QRect(option.rect.left(), option.rect.bottom() - 1, option.rect.width(), 2), themeManager()->tokens.muted);
            }
        }

        QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
            const auto items = profilesTableServiceItems(index);
            QStyleOptionViewItem cell(option);
            if (items.isEmpty()) initStyleOption(&cell, index);
            else cell = serviceCell(option, index, items.size());
            auto size=ItemViewFit::SizeHint(cell);
            if(index.column()==ProfilesTableModel::ColLatency) size.setWidth(qMax(94,size.width()));
            return size;
        }

        bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option, const QModelIndex &index) override {
            if (event != nullptr && view != nullptr && event->type() == QEvent::ToolTip) {
                const bool compact=parent()->property("nodeList").toBool();
                if ((compact || index.column()==ProfilesTableModel::ColLatency) && ProfilesTableMotion::latencyArea(option.rect,compact).contains(event->pos())) {
                    const auto value=index.siblingAtColumn(ProfilesTableModel::ColLatency).data().toString();
                    const bool running=m_motion->rowPing(index.data(ProfilesTableModel::ProfileIdRole).toInt());
                    const auto action=running ? QStringLiteral("Отменить проверку") : QStringLiteral("Проверить задержку");
                    QToolTip::showText(event->globalPos(),value.isEmpty()?action:value+" · "+action,
                                       view->viewport(),ProfilesTableMotion::latencyArea(option.rect,compact));
                    return true;
                }
                if (compact) {
                    const auto name=index.data().toString().simplified();
                    const auto tip = parent()->property("concealAddress").toBool() ? Qt::convertFromPlainText(name) :
                        index.siblingAtColumn(ProfilesTableModel::ColType).data(Qt::ToolTipRole).toString();
                    if (!tip.isEmpty()) {
                        QToolTip::showText(event->globalPos(),tip,view->viewport(),option.rect);
                        return true;
                    }
                }
                const auto items = profilesTableServiceItems(index);
                const auto icons = items.isEmpty() ? QList<QRect>()
                                                   : ServiceIcons::StripRects(profilesTableServiceArea(serviceCell(option, index, items.size())),
                                                                              items.size(), kProfilesTableServiceIconSize);
                for (qsizetype i = 0; i < items.size(); ++i) {
                    if (!icons[i].contains(event->pos())) continue;
                    // The viewport gets the mouse moves that hide the tip once the pointer leaves the icon.
                    QToolTip::showText(event->globalPos(), items[i].toolTip, view->viewport(), icons[i]);
                    return true;
                }
            }
            return QStyledItemDelegate::helpEvent(event, view, option, index);
        }

    protected:
        // Also feeds sizeHint and the column fit, so it changes no text: pending cells blank theirs in paint.
        void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override {
            if (m_motion->refined()) {
                QStyledItemDelegate::initStyleOption(option, index);
                const int column = index.column();
                if (column == ProfilesTableModel::ColLatency || column == ProfilesTableModel::ColSpeed || column == ProfilesTableModel::ColTraffic) {
                    option->displayAlignment = Qt::AlignRight | Qt::AlignVCenter;
                }
                return;
            }
            if (!m_motion->classicFading()) {
                QStyledItemDelegate::initStyleOption(option, index);
                return;
            }
            // Read before the base copies ForegroundRole into Text.
            const QColor viewText = option->palette.color(QPalette::Text);
            QStyledItemDelegate::initStyleOption(option, index);
            const qreal look = m_motion->classicLook(index.data(ProfilesTableModel::ProfileIdRole).toInt());
            if (look < 0) return;
            const QVariant idle = index.data(ProfilesTableModel::IdleForegroundRole);
            const QVariant running = index.data(ProfilesTableModel::RunningForegroundRole);
            option->palette.setColor(QPalette::Text, ProfilesTableMotion::mixed(idle.isValid() ? idle.value<QColor>() : viewText,
                                                                                running.isValid() ? running.value<QColor>() : viewText, look));
        }

    private:
        void paintMoving(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
            const auto state = m_motion->cellsMoving()
                                   ? m_motion->cellState(index.data(ProfilesTableModel::ProfileIdRole).toInt(), index.column())
                                   : ProfilesTableMotion::CellState{};
            const ThemeTokens &tokens = themeManager()->tokens;
            constexpr QStyle::State owned = QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus;
            std::optional<QStyleOptionViewItem> stripped;
            if ((option.state & owned) && m_motion->ownsSelection()) {
                stripped.emplace(option);
                stripped->state &= ~owned;
                if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver)) {
                    // The view drew this cell's row panel selected before calling here: redraw it as an unselected row's.
                    const QPalette::ColorGroup group = !(option.state & QStyle::State_Enabled) ? QPalette::Disabled
                                                       : option.state & QStyle::State_Active   ? QPalette::Active
                                                                                               : QPalette::Inactive;
                    painter->fillRect(option.rect, option.palette.brush(group, QPalette::Base));
                    profilesTableCellStyle(option)->drawPrimitive(QStyle::PE_PanelItemViewRow, &*stripped, painter, option.widget);
                }
            }
            const QStyleOptionViewItem &view = stripped ? *stripped : option;
            if (state.look >= 0 && tokens.runningRow.isValid()) {
                // Classic on a stylesheet theme: the running fill fades over the row's own.
                if (index.data(ProfilesTableModel::PinnedRole).toBool()) painter->fillRect(option.rect, tokens.pinnedRow);
                if (state.look > 0) {
                    painter->fillRect(option.rect, ProfilesTableMotion::withAlpha(tokens.runningRow, tokens.runningRow.alphaF() * state.look));
                }
            } else if (const QVariant fill = index.data(Qt::BackgroundRole); fill.canConvert<QBrush>()) {
                painter->fillRect(option.rect, qvariant_cast<QBrush>(fill));
            }
            if (m_motion->refined()) m_motion->paintBands(painter, option, index.row());
            if (state.flash >= 0) {
                const QVariant color = index.data(Qt::ForegroundRole);
                const qreal fade = 1 - state.flash;
                painter->fillRect(option.rect, ProfilesTableMotion::withAlpha(color.isValid() ? color.value<QColor>() : tokens.accent, 0.32 * fade * fade));
            }
            if (state.pending && index.column()!=ProfilesTableModel::ColLatency) {
                QStyleOptionViewItem cell(view);
                initStyleOption(&cell, index);
                cell.text.clear();
                profilesTableCellStyle(view)->drawControl(QStyle::CE_ItemViewItem, &cell, painter, view.widget);
                // The view's own text colour: initStyleOption put the latency colour into the cell's.
                const QColor ink = view.palette.color(profilesTableInkRole(view));
                ProfilesTableMotion::paintSpinner(painter, ProfilesTableMotion::spinnerCenter(option.rect, m_motion->refined()),
                                                  m_motion->spinnerAngle(), ProfilesTableMotion::withAlpha(ink, ink.alphaF() * 0.6));
            } else if (index.column()==ProfilesTableModel::ColLatency) {
                QStyleOptionViewItem cell(view);
                initStyleOption(&cell,index);
                cell.text.clear();
                profilesTableCellStyle(view)->drawControl(QStyle::CE_ItemViewItem,&cell,painter,view.widget);
                paintSignalBars(painter,view.rect,index,view.palette);
            } else if (const auto items = profilesTableServiceItems(index); !items.isEmpty()) {
                paintWithServices(painter, view, index, items);
            } else if (!paintSpeed(painter, view, index)) {
                if (state.flash < 0) {
                    QStyledItemDelegate::paint(painter, view, index);
                } else {
                    // A fresh result fades in over the flash's first quarter.
                    QStyleOptionViewItem cell(view);
                    initStyleOption(&cell, index);
                    const qreal hidden = 1 - std::min<qreal>(1, state.flash / 0.25);
                    const qreal reveal = 1 - hidden * hidden * hidden;
                    for (const QPalette::ColorRole role : {QPalette::Text, QPalette::HighlightedText}) {
                        const QColor ink = cell.palette.color(role);
                        cell.palette.setColor(role, ProfilesTableMotion::withAlpha(ink, ink.alphaF() * reveal));
                    }
                    profilesTableCellStyle(view)->drawControl(QStyle::CE_ItemViewItem, &cell, painter, view.widget);
                }
            }
            if (ProfilesTableModel::endsPinnedBlock(index)) {
                painter->fillRect(QRect(option.rect.left(), option.rect.bottom() - 1, option.rect.width(), 2), tokens.muted);
            }
        }

        // The strip rides as an empty trailing decoration, so the style lays out, aligns and elides the text in what is left.
        QStyleOptionViewItem serviceCell(const QStyleOptionViewItem &option, const QModelIndex &index, qsizetype count) const {
            QStyleOptionViewItem cell(option);
            initStyleOption(&cell, index);
            cell.features |= QStyleOptionViewItem::HasDecoration;
            cell.icon = QIcon();
            cell.decorationPosition = QStyleOptionViewItem::Right;
            cell.decorationAlignment = Qt::AlignCenter;
            cell.decorationSize = QSize(ServiceIcons::StripWidth(count, kProfilesTableServiceIconSize), kProfilesTableServiceIconSize);
            return cell;
        }

        // The selection and hover panel still spans the whole cell: only the text gives way to the icons.
        void paintWithServices(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index,
                               const QList<ServiceIcons::Item> &items) const {
            const QStyleOptionViewItem cell = serviceCell(option, index, items.size());
            profilesTableCellStyle(option)->drawControl(QStyle::CE_ItemViewItem, &cell, painter, option.widget);

            const auto group = !(option.state & QStyle::State_Enabled) ? QPalette::Disabled
                               : option.state & QStyle::State_Active   ? QPalette::Active
                                                                       : QPalette::Inactive;
            painter->save();
            painter->setClipRect(option.rect, Qt::IntersectClip);
            ServiceIcons::PaintStrip(painter, profilesTableServiceArea(cell), items, kProfilesTableServiceIconSize,
                                     option.palette.color(group, profilesTableInkRole(option)));
            painter->restore();
        }

        // Download and upload wear the speed test panel's colours; a selected row keeps the style's text colour, as Latency does.
        bool paintSpeed(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
            if (index.column() != ProfilesTableModel::ColSpeed || option.state & QStyle::State_Selected) return false;
            QStyleOptionViewItem cell(option);
            initStyleOption(&cell, index);
            const QString text = cell.text;
            if (text.isEmpty()) return false;
            const QWidget *widget = option.widget;
            QStyle *style = profilesTableCellStyle(option);
            const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, widget) + 1;
            const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &cell, widget).adjusted(textMargin, 0, -textMargin, 0);
            const QFontMetrics metrics = cell.fontMetrics;
            const QString shown = metrics.elidedText(text, cell.textElideMode, qMax(0, textRect.width()));
            cell.text.clear();
            style->drawControl(QStyle::CE_ItemViewItem, &cell, painter, widget);

            const ThemeTokens &tokens = themeManager()->tokens;
            const QVariant fill = index.data(Qt::BackgroundRole);
            const QColor backdrop = fill.canConvert<QBrush>() ? qvariant_cast<QBrush>(fill).color() : QColor();
            const auto runColor = [&](const QString &run, const QColor &color) {
                const QColor base = run.mid(1).trimmed() == QLatin1String("N/A") ? tokens.muted : color;
                return backdrop.isValid() && backdrop.alpha() == 255 ? ContrastSeparated(base, backdrop, 4.0) : base;
            };
            const qsizetype upAt = text.indexOf(kUploadArrow);
            const QColor downColor = runColor(upAt < 0 ? text : text.left(upAt), tokens.info);
            const QColor upColor = runColor(upAt < 0 ? QString() : text.mid(upAt), tokens.success);
            qsizetype split = shown.indexOf(kUploadArrow);
            if (split < 0) split = upAt == 0 ? 0 : shown.size();

            const QRect area = QStyle::alignedRect(cell.direction, cell.displayAlignment,
                                                   QSize(metrics.horizontalAdvance(shown), metrics.height()), textRect);
            painter->save();
            painter->setClipRect(option.rect, Qt::IntersectClip);
            painter->setFont(cell.font);
            painter->setLayoutDirection(Qt::LeftToRight);
            int x = area.left();
            for (const auto &[run, color] : {std::pair{shown.left(split), downColor}, std::pair{shown.mid(split), upColor}}) {
                painter->setPen(color);
                painter->drawText(QPoint(x, area.top() + metrics.ascent()), run);
                x += metrics.horizontalAdvance(run);
            }
            painter->restore();
            return true;
        }

        const ProfilesTableMotion *m_motion;
    };
}

ProfilesTableView::ProfilesTableView(QWidget *parent)
    : QTableView(parent) {
    setMouseTracking(true);
    setDragDropMode(InternalMove);
    setDropIndicatorShown(true);
    setSelectionBehavior(SelectRows);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDefaultDropAction(Qt::MoveAction);
    m_motion = new ProfilesTableMotion(this);
    setItemDelegate(new RowBackgroundDelegate(m_motion, this));

    m_verticalHeader = new ProfilesTableVerticalHeader(this);
    m_verticalHeader->setMotion(m_motion);
    setVerticalHeader(m_verticalHeader);
    m_filterHeader = new ProfilesTableFilterHeader(this);
    setHorizontalHeader(m_filterHeader);
    m_signalClock.start();
    m_signalTimer.setInterval(40);
    connect(&m_signalTimer, &QTimer::timeout, this, [this] {
        const QRect area = signalArea();
        if (property("nodeList").toBool() || !isVisible() || window()->isMinimized() || area.isEmpty() || !MotionPrefs::enabled()) {
            m_signalTimer.stop();
            return;
        }
        viewport()->update(area);
    });
}

ProfilesTableView::~ProfilesTableView() {
    // It calls back into the view and its headers, so it goes before they do.
    m_verticalHeader->setMotion(nullptr);
    delete m_motion;
    m_motion = nullptr;
}

void ProfilesTableView::setModel(QAbstractItemModel *model) {
    QTableView::setModel(model);
    m_filterProxy = qobject_cast<ProfilesFilterProxyModel*>(model);
    auto *pm = m_filterProxy ? m_filterProxy->profilesModel()
                             : qobject_cast<ProfilesTableModel*>(model);
    m_verticalHeader->setProfilesModel(pm, m_filterProxy);
    m_motion->setModels(pm, m_filterProxy);
    m_motion->snap();
    if (pm) {
        connect(pm, &QAbstractItemModel::modelReset, this, &ProfilesTableView::updatePinnedIndicator);
        connect(pm, &ProfilesTableModel::pinnedCountChanged, this, &ProfilesTableView::updatePinnedIndicator);
    }
    updatePinnedIndicator();
}

void ProfilesTableView::updatePinnedIndicator() {
    auto *source = m_filterProxy ? m_filterProxy->profilesModel()
                                 : qobject_cast<ProfilesTableModel *>(model());
    if (m_verticalHeader->setPinnedVisible(source && source->pinnedCount() > 0)) {
        updateGeometries();
        horizontalHeader()->updateGeometry();
        viewport()->update();
    }
}

void ProfilesTableView::applyLook() {
    m_motion->snap();
}

void ProfilesTableView::updateGeometries() {
    QTableView::updateGeometries();
    if (m_motion) m_motion->viewGeometryChanged();
}

// Reserve a strip below the last profile, never behind cells or the empty-state prompt.
QRect ProfilesTableView::signalArea() const {
    if (!model() || !model()->rowCount() || m_filterHeader->filtersVisible()) return {};
    const int rows = model()->rowCount();
    const int bottom = viewport()->height();
    const int top = rows ? verticalHeader()->length() - verticalHeader()->offset() + 8
                         : bottom / 2 + 4 * fontMetrics().lineSpacing();
    const int height = qMin(154, bottom - top);
    if (height < 70) return {};
    return {0, bottom - height, viewport()->width(), height};
}

void ProfilesTableView::paintSignal(const QRect &area) {
    QPainter p(viewport());
    p.setClipRect(area);
    QFont cell(QStringLiteral("Consolas"));
    cell.setPixelSize(13);
    p.setFont(cell);
    const int step = qMax(7, p.fontMetrics().horizontalAdvance('x'));
    const qreal t = MotionPrefs::enabled() ? m_signalClock.elapsed() / 1550.0 : 0.0;
    const QColor accent = palette().color(QPalette::Link);
    p.setPen(accent);
    // Layered ASCII contours with continuous vertical movement, no random flicker.
    for (int layer = 0; layer < 5; ++layer) {
        p.setOpacity(0.10 + 0.065 * layer);
        for (int x = 0; x < area.width(); x += step) {
            const qreal phase = x * 0.017 + 0.46 * layer;
            const qreal wave = std::sin(phase + t) + 0.53 * std::cos(phase * 1.65 - t);
            const qreal slope = std::cos(phase + t) - 0.87 * std::sin(phase * 1.65 - t);
            const qreal y = area.top() + area.height() * (0.32 + layer * 0.10 + wave * 0.145);
            const QChar ch = layer < 2 ? '.' : layer < 4 ? ':' : slope < -0.65 ? '/' : slope > 0.65 ? '\\' : '-';
            p.drawText(QPointF(x, y), QString(ch));
        }
    }
}

void ProfilesTableView::setEmptyAction(QAction *action) {
    if (!m_emptyAction) {
        m_emptyAction = new QToolButton(viewport());
        m_emptyAction->setObjectName("nwFirstServer");
        m_emptyAction->setCursor(Qt::PointingHandCursor);
        m_emptyAction->setToolButtonStyle(Qt::ToolButtonTextOnly);
        m_emptyAction->hide();
    }
    m_emptyAction->setDefaultAction(action);
    m_emptyAction->setText(QStringLiteral("+   ") + QCoreApplication::translate("MainWindow","Add subscription"));
}

namespace {
void drawServerMark(QPainter &p,const QRect &box,QColor color) {
    p.save();
    p.translate(QRectF(box).center());
    const auto scale=box.width()/248.;p.scale(scale,scale);
    p.setRenderHint(QPainter::Antialiasing);
    color.setAlpha(196);
    p.setPen(QPen(color,1.9,Qt::SolidLine,Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    for (int y : {-16,16}) {
        p.drawRoundedRect(QRectF(-39,y-13,78,26),6,6);
        p.drawEllipse(QPointF(-26,y),2.6,2.6);
        p.drawLine(-2,y,27,y);
    }
    p.restore();
}
}

void ProfilesTableView::paintEvent(QPaintEvent *event) {
    QElapsedTimer timer;
    timer.start();
    m_dirtyLeft=event->rect().left();
    m_dirtyRight=event->rect().right();
    QTableView::paintEvent(event);
    m_dirtyLeft=0;
    const auto areaBelow = signalArea();
    if (!property("nodeList").toBool() && event->rect().intersects(areaBelow)) {
        if (!m_signalTimer.isActive() && MotionPrefs::enabled()) m_signalTimer.start();
        paintSignal(areaBelow);
    }
    const bool empty = model() && !model()->rowCount() && viewport()->height() >= 105;
    const bool filtered = empty && m_filterProxy && m_filterProxy->profilesModel() && m_filterProxy->profilesModel()->rowCount();
    const bool offer = empty && !filtered && m_emptyAction && viewport()->height() >= 173 && viewport()->width() >= 190;
    if (m_emptyAction && !offer) m_emptyAction->hide();
    if (empty) {
        QPainter p(viewport());
        const QRect area = viewport()->rect().adjusted(9,0,-9,0);
        const int width=qMin(320,area.width());
        const int artWidth=area.height()>=286 ? qMin(248,area.width()) : 0;
        const int artHeight=artWidth*92/248;
        const int center=area.center().x();
        const auto hint=filtered ? tr("Clear the filter to see all profiles.") :
                        offer ? tr("Or paste a profile link with Ctrl+V") : tr("Add a subscription or paste a profile link with Ctrl+V.");
        const int hintHeight=qMin(58,fontMetrics().boundingRect(QRect(0,0,width,0),Qt::TextWordWrap,hint).height()+3);
        const auto text=filtered ? tr("No matching profiles") : tr("This group is empty");
        auto title=font(); title.setBold(true); title.setPixelSize(area.width()>300 ? 22 : 17);
        const int titleHeight=QFontMetrics(title).boundingRect(QRect(0,0,width,0),Qt::TextWordWrap,text).height()+3;
        const int top=qMax(0,(area.height()-(artHeight+titleHeight+hintHeight+(offer ? 74 : 8)))/2);
        if (artWidth && !filtered) drawServerMark(p,{center-artWidth/2,top,artWidth,artHeight},palette().text().color());
        if (artWidth && filtered) {
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(palette().link().color(),2,Qt::SolidLine,Qt::RoundCap));
            const QPoint mark(center,top+artHeight-30);
            p.drawEllipse(mark-QPoint(2,2),10,10); p.drawLine(mark+QPoint(5,5),mark+QPoint(12,12));
        }
        const int y=top+artHeight+(artHeight ? 9 : 0);
        p.setFont(title); p.setPen(palette().text().color());
        p.drawText(QRect(center-width/2,y,width,titleHeight),Qt::AlignCenter|Qt::TextWordWrap,text);
        p.setFont(font()); p.setPen(palette().placeholderText().color());
        const int hintY=y+titleHeight+5;
        p.drawText(QRect(center-width/2,hintY,width,hintHeight),Qt::AlignHCenter|Qt::TextWordWrap,hint);
        if (offer) {
            int w=qMin(area.width(),m_emptyAction->sizeHint().width()+10);
            m_emptyAction->setGeometry(center-w/2,hintY+hintHeight+16,w,42);
            m_emptyAction->show();
        }
    }
    if (m_motion) m_motion->notePaint(event->region(), timer.nsecsElapsed());
    if (m_motion && m_motion->locating()) {
        QPainter painter(viewport());
        m_motion->paintLocate(&painter);
    }
}

int ProfilesTableView::firstVisibleRow() {
    QRect rect = this->viewport()->rect();

    QModelIndex topIndex = indexAt(rect.topLeft());

    if (!topIndex.isValid()) return 0;

    int startRow = topIndex.row();
    return startRow;
}


void ProfilesTableView::ensureCurrentRowSelected() {
    if (!model() || !selectionModel()) return;
    QModelIndex idx = currentIndex();
    if (!idx.isValid() && model()->rowCount() > 0) {
        idx = model()->index(0, 0);
        setCurrentIndex(idx);
    }
    if (idx.isValid() && !selectionModel()->isRowSelected(idx.row(), idx.parent())) {
        selectRow(idx.row());
    }
}

QPoint ProfilesTableView::contextMenuViewportPos() {
    ensureCurrentRowSelected();
    const QModelIndex idx = currentIndex();
    if (idx.isValid()) {
        scrollTo(idx);
        const QRect rect = visualRect(idx);
        if (rect.isValid()) {
            return rect.center();
        }
    }
    return viewport()->rect().center();
}

bool ProfilesTableView::viewportEvent(QEvent *event) {
    const auto type=event->type();
    if(type==QEvent::Hide || type==QEvent::UngrabMouse) m_pressedStar=-1;
    if(type==QEvent::ToolTip && property("nodeList").toBool()) {
        auto *help=static_cast<QHelpEvent *>(event);
        const auto idx=indexAt(help->pos());
        if(idx.isValid() && starArea(visualRect(idx)).contains(help->pos())) {
            QToolTip::showText(help->globalPos(),idx.data(ProfilesTableModel::PinnedRole).toBool() ?
                QStringLiteral("Убрать из избранного") : QStringLiteral("В избранное"),viewport(),starArea(visualRect(idx)));
            return true;
        }
    }
    if (type==QEvent::Leave) viewport()->unsetCursor();
    if ((type==QEvent::Hide || type==QEvent::UngrabMouse) && m_pressedLatencyId>=0) {
        m_pressedLatencyId=-1; viewport()->update();
    }
    if (testLatency && (type==QEvent::MouseMove || type==QEvent::MouseButtonPress || type==QEvent::MouseButtonRelease || type==QEvent::MouseButtonDblClick)) {
        const auto *mouse=static_cast<QMouseEvent *>(event);
        const auto pos=mouse->position().toPoint();
        const auto idx=indexAt(pos);
        const bool compact=property("nodeList").toBool();
        const bool star=compact && idx.isValid() && toggleFavorite && starArea(visualRect(idx)).contains(pos);
        if(type==QEvent::MouseMove && m_pressedStar>=0 && mouse->buttons().testFlag(Qt::LeftButton)) return true;
        if(mouse->button()==Qt::LeftButton) {
            if(star && type==QEvent::MouseButtonDblClick) return true;
            if(star && type==QEvent::MouseButtonPress) {
                m_pressedStar=idx.data(ProfilesTableModel::ProfileIdRole).toInt();
                return true;
            }
            if(type==QEvent::MouseButtonRelease && m_pressedStar>=0) {
                const int id=m_pressedStar; m_pressedStar=-1;
                if(star && idx.data(ProfilesTableModel::ProfileIdRole).toInt()==id) toggleFavorite(id);
                return true;
            }
        }
        const bool hit=idx.isValid() && (compact || idx.column()==ProfilesTableModel::ColLatency) && ProfilesTableMotion::latencyArea(visualRect(idx),compact).contains(pos);
        if(type==QEvent::MouseMove) {
            if(hit || star) viewport()->setCursor(Qt::PointingHandCursor);
            else viewport()->unsetCursor();
            if(m_pressedLatencyId>=0 && mouse->buttons().testFlag(Qt::LeftButton)) return true;
        } else if(mouse->button()==Qt::LeftButton) {
            const int id=hit ? idx.data(ProfilesTableModel::ProfileIdRole).toInt() : -1;
            if(type==QEvent::MouseButtonPress || type==QEvent::MouseButtonDblClick) {
                m_pressedLatencyId=id;
                if(hit) viewport()->update(ProfilesTableMotion::latencyArea(visualRect(idx),compact));
            }
            if(type==QEvent::MouseButtonRelease && m_pressedLatencyId>=0) {
                const int pressed=m_pressedLatencyId;
                m_pressedLatencyId=-1;
                viewport()->update();
                if(id==pressed) testLatency(id);
                return true;
            }
            if(hit && type!=QEvent::MouseButtonRelease) return true;
        }
    }
    return QTableView::viewportEvent(event);
}

void ProfilesTableView::openMenuFromKeyboard() {
    emit customContextMenuRequested(contextMenuViewportPos());
    // Qt's AT-SPI bridge drops the menu-opened event, so a screen reader hears nothing until an item is active.
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (menu == nullptr || menu->activeAction() != nullptr) return;
    for (QAction *action : menu->actions()) {
        if (action->isSeparator() || !action->isVisible() || !action->isEnabled()) continue;
        menu->setActiveAction(action);
        break;
    }
}

bool ProfilesTableView::event(QEvent *event) {
    if (event->type() == QEvent::ShortcutOverride) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Menu
            || (key->key() == Qt::Key_F10 && key->modifiers() == Qt::ShiftModifier)) {
            event->accept();
            return true;
        }
    } else if (event->type() == QEvent::ContextMenu) {
        auto *contextEvent = static_cast<QContextMenuEvent *>(event);
        if (contextEvent->reason() == QContextMenuEvent::Keyboard) {
            openMenuFromKeyboard();
            contextEvent->accept();
            return true;
        }
    }
    return QTableView::event(event);
}

void ProfilesTableView::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Menu
        || (event->key() == Qt::Key_F10 && event->modifiers() == Qt::ShiftModifier)) {
        openMenuFromKeyboard();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape && selectionModel() && selectionModel()->hasSelection()) {
        clearSelection();
        selectionModel()->clearCurrentIndex();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Up && m_filterHeader->filtersVisible()
        && currentIndex().isValid() && currentIndex().row() == 0) {
        m_filterHeader->focusLastFilterField();
        event->accept();
        return;
    }
    QTableView::keyPressEvent(event);
}

void ProfilesTableView::startDrag(Qt::DropActions supportedActions) {
    if (m_filterProxy && m_filterProxy->hasActiveFilter()) return;
    QTableView::startDrag(supportedActions);
}

void ProfilesTableView::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasFormat("application/profile-id")) {
        if (m_filterProxy && m_filterProxy->hasActiveFilter()) { event->ignore(); return; }

        event->accept();
        QTableView::dragEnterEvent(event);
    } else {
        event->ignore();
    }
}

void ProfilesTableView::dragMoveEvent(QDragMoveEvent *event) {
    if (event->mimeData()->hasFormat("application/profile-id")) {
        if (m_filterProxy && m_filterProxy->hasActiveFilter()) { event->ignore(); return; }
        QPoint pos = event->position().toPoint();
        QModelIndex targetIndex = indexAt(pos);
        if (!targetIndex.isValid()) {
            QModelIndex lastRowIndex = model()->index(model()->rowCount() - 1, 0);
            QRect rect = visualRect(lastRowIndex);
            if (event->pos().y() > rect.bottom()) {
                QPoint fakePos(rect.center().x(), rect.bottom() - 5);

                QDragMoveEvent fakeEvent(
                    fakePos,
                    event->possibleActions(),
                    event->mimeData(),
                    event->mouseButtons(),
                    event->keyboardModifiers()
                );
                QTableView::dragMoveEvent(&fakeEvent);
                event->accept();
                return;
            }
        }
        event->accept();
        QTableView::dragMoveEvent(event);
    } else {
        event->ignore();
    }
}

void ProfilesTableView::dropEvent(QDropEvent *event) {
    if (event->source() == this && event->mimeData()->hasFormat("application/profile-id")) {
        if (m_filterProxy && m_filterProxy->hasActiveFilter()) { event->ignore(); return; }
        QByteArray encodedData = event->mimeData()->data("application/profile-id");
        QDataStream stream(&encodedData, QIODevice::ReadOnly);
        int profileId = -1;
        stream >> profileId;
        // Sorting can move the dragged profile while the drag is in progress.
        auto *source = m_filterProxy ? m_filterProxy->profilesModel() : qobject_cast<ProfilesTableModel *>(model());
        const int rowNum = source ? source->indexOfProfile(profileId) : -1;

        QPoint pos = event->position().toPoint();
        QModelIndex targetIndex = indexAt(pos);

        int target = model()->rowCount();
        bool below = true;
        if (targetIndex.isValid()) {
            target = m_filterProxy ? m_filterProxy->toSourceRow(targetIndex.row()) : targetIndex.row();
            below = dropIndicatorPosition() != AboveItem;
        }
        if (rowNum < 0 || rowNum >= model()->rowCount() || target < 0) {
            event->ignore();
            return;
        }
        if (rowDropped) rowDropped(rowNum, target, below);
        event->accept();
    } else {
        QTableView::dropEvent(event);
    }
}
