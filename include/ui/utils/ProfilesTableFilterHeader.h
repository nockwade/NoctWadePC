#pragma once

#include <algorithm>
#include <array>
#include <memory>

#include <QCoreApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QVector>
#include <QScrollBar>
#include <QToolButton>
#include <QStyle>

#include "include/ui/utils/HeaderSortArrow.h"
#include "include/ui/utils/ProfilesTableModel.h"
#include "include/ui/widget/SubscriptionInfoCard.hpp"

namespace Configs {
    class Group;
}

class ProfilesTableFilterHeader : public QHeaderView {
    Q_OBJECT
public:
    // A table child spans the row-number gutter and stays fixed during horizontal scrolling.
    explicit ProfilesTableFilterHeader(QWidget *parent = nullptr)
        : QHeaderView(Qt::Horizontal, parent), m_subCard(new SubscriptionInfoCard(parent)) {
        setSectionsClickable(true);
        setDefaultAlignment(Qt::AlignHCenter | Qt::AlignTop);

        // Clicks on the band must not reach QHeaderView, which would sort by the section under them.
        m_subCard->setAttribute(Qt::WA_NoMousePropagation, true);
        m_subCard->installEventFilter(this);
        connect(m_subCard, &SubscriptionInfoCard::cardVisibilityChanged, this, [this] {
            emit geometriesChanged();
            adjustPositions();
        });

        type_filter = new QLineEdit(this->viewport()); 
        type_filter->setPlaceholderText(tr("Filter..."));
        type_filter->setAccessibleName(tr("Filter by type"));
        type_filter->setClearButtonEnabled(true);
        connect(type_filter, &QLineEdit::textChanged, [this](const QString &text) {
            emit typeFilterChanged(text);
        });

        address_filter = new QLineEdit(this->viewport());
        address_filter->setPlaceholderText(tr("Filter..."));
        address_filter->setAccessibleName(tr("Filter by address"));
        address_filter->setClearButtonEnabled(true);
        connect(address_filter, &QLineEdit::textChanged, [this](const QString &text) {
            emit addressFilterChanged(text);
        });

        name_filter = new QLineEdit(this->viewport()); 
        name_filter->setPlaceholderText(tr("Filter..."));
        name_filter->setAccessibleName(tr("Filter by name"));
        name_filter->setClearButtonEnabled(true);
        connect(name_filter, &QLineEdit::textChanged, [this](const QString &text) {
            emit nameFilterChanged(text);
        });

        test_filter = new QLineEdit(this->viewport()); 
        test_filter->setPlaceholderText(tr("Filter by country or service..."));
        test_filter->setAccessibleName(tr("Filter by test result"));
        test_filter->setToolTip(tr("Countries or working services, e.g. \"!RU gemini+US\" (Gemini sees US); \"=netflix\" skips partial; \"!netflix\" finds refusals."));
        test_filter->setClearButtonEnabled(true);
        connect(test_filter, &QLineEdit::textChanged, [this](const QString &text) {
            emit testFilterChanged(text);
        });

        for (QLineEdit *edit : filterEdits()) {
            edit->installEventFilter(this);
            edit->setObjectName("nwFilterField");
            if(edit->toolTip().isEmpty()) edit->setToolTip(edit->accessibleName());
            edit->setFrame(false);
        }

        connect(this, &QHeaderView::sectionResized, this, &ProfilesTableFilterHeader::adjustPositions);
        connect(this, &QHeaderView::sectionMoved, this, [this] {
            adjustPositions();
            updateFilterTabOrder();
        });

        setFiltersVisible(false);
    }

    void setGroup(const std::shared_ptr<Configs::Group> &group) {
        m_subCard->setGroup(group);
    }

    void setLastFilterColumn(int column) {
        // The former combined test column (3) held the country filter.
        if (column == ProfilesTableModel::ColLatency) column = ProfilesTableModel::ColExitIP;
        m_lastFilterColumn = editForColumn(column) ? column : ProfilesTableModel::ColName;
    }

    bool filtersVisible() const { return m_filtersVisible; }

    // Logical columns in display order; empty while that is the model order.
    QList<int> columnOrder() const {
        QList<int> order;
        bool moved = false;
        for (int visual = 0; visual < count(); ++visual) {
            order << logicalIndex(visual);
            moved |= order.last() != visual;
        }
        return moved ? order : QList<int>{};
    }

    // Unknown and repeated columns are skipped; the ones left out follow in model order.
    void setColumnOrder(const QList<int> &order) {
        QList<int> wanted;
        for (const int column : order) {
            if (column >= 0 && column < count() && !wanted.contains(column)) wanted << column;
        }
        for (int column = 0; column < count(); ++column) {
            if (!wanted.contains(column)) wanted << column;
        }
        bool moved = false;
        for (int visual = 0; visual < wanted.size(); ++visual) {
            const int from = visualIndex(wanted[visual]);
            if (from == visual) continue;
            moveSection(from, visual);
            moved = true;
        }
        if (moved) emit columnOrderChanged();
    }

    // Section -1 hides the arrow. Returns whether the section moved, which changes the reserved room and so the fitted widths.
    bool setSortSection(int section, bool descending) {
        if (section == m_sortSection && descending == m_sortDescending) return false;
        const int previous = m_sortSection;
        m_sortSection = section;
        m_sortDescending = descending;
        if (previous >= 0) updateSection(previous);
        if (section >= 0) updateSection(section);
        return previous != section;
    }

    void focusLastFilterField() {
        if (!m_filtersVisible) return;
        QLineEdit *edit = editForColumn(m_lastFilterColumn);
        if (!edit || isSectionHidden(columnOf(edit))) {
            edit = nullptr;
            for (auto *candidate : filterEditsOnScreen()) {
                if (!isSectionHidden(columnOf(candidate))) {
                    edit = candidate;
                    break;
                }
            }
        }
        if (!edit) {
            emit focusTableRequested(false);
            return;
        }
        // Tab/Backtab/Shortcut focus reasons make QLineEdit select all; OtherFocusReason does not.
        edit->setFocus(Qt::OtherFocusReason);
        edit->end(false);
    }

    SubscriptionInfoCard *subscriptionCard() const { return m_subCard; }

    QSize sizeHint() const override {
        QSize s = QHeaderView::sizeHint();
        // Keep a right-clickable header even when every column has been unchecked.
        s.setHeight(qMax(s.height(), fontMetrics().height() + 2 * style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, this)));
        if (m_filtersVisible) {
            s.setHeight(qMax(30,s.height()+5)+filterHeight()+14);
        }
        return s;
    }

protected:
    QSize sectionSizeFromContents(int logicalIndex) const override {
        QSize s = QHeaderView::sectionSizeFromContents(logicalIndex);
        if (logicalIndex == m_sortSection) s.rwidth() += 2 * HeaderSortArrow::kRoom;
        return s;
    }

    void paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const override {
        QRect sectionRect=rect;
        if (m_filtersVisible) {
            painter->save();
            // The search strip is independent of column widths. Keep it
            // above the column labels so each label still sits over its data.
            painter->fillRect(rect,palette().window());
            sectionRect.setTop(rect.top()+filterHeight()+10);
            QColor edge=palette().text().color();edge.setAlpha(25);
            painter->fillRect(rect.left(),rect.bottom(),rect.width(),1,edge);
            auto f=font(); f.setPixelSize(12);f.setWeight(QFont::DemiBold);painter->setFont(f);
            painter->setPen(logicalIndex==m_sortSection ? palette().link().color() : palette().placeholderText().color());
            auto label=model()->headerData(logicalIndex,Qt::Horizontal).toString();
            const int pad=logicalIndex==m_sortSection ? HeaderSortArrow::kRoom : 3;
            const auto room=sectionRect.adjusted(pad,0,-pad,0);
            painter->drawText(room,Qt::AlignCenter,painter->fontMetrics().elidedText(label,Qt::ElideRight,room.width()));
            painter->restore();
        } else QHeaderView::paintSection(painter,sectionRect,logicalIndex);
        if (logicalIndex == m_sortSection) HeaderSortArrow::paint(this, painter, sectionRect, logicalIndex, m_sortDescending);
    }

    void updateGeometries() override {
        QHeaderView::updateGeometries();
        adjustPositions();
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        QHeaderView::mouseReleaseEvent(event);
        emit mouseReleased();
    }

    bool eventFilter(QObject *obj, QEvent *event) override {
        // WA_NoMousePropagation stops the wheel at the band too.
        if (obj == m_subCard && event->type() == QEvent::Wheel) {
            if (auto *view = qobject_cast<QAbstractScrollArea*>(parentWidget())) return QCoreApplication::sendEvent(view->viewport(), event);
        }
        if (!qobject_cast<QLineEdit*>(obj)) return QHeaderView::eventFilter(obj, event);

        // Window shortcuts resolve before the key reaches the field, so bare Return/Del would fire menu actions.
        if (event->type() == QEvent::ShortcutOverride) {
            if (!isTextEditingKey(static_cast<QKeyEvent*>(event))) {
                return QHeaderView::eventFilter(obj, event);
            }
            event->accept();
            return true;
        }

        if (event->type() == QEvent::KeyPress) {
            switch (static_cast<QKeyEvent*>(event)->key()) {
            case Qt::Key_Escape:
                emit closeRequested();
                return true;
            case Qt::Key_Down:
                emit focusTableRequested(true);
                return true;
            default:
                break;
            }
        }
        return QHeaderView::eventFilter(obj, event);
    }

public slots:
    void setFiltersVisible(bool visible) {
        m_filtersVisible = visible;

        QLineEdit *focused = focusedEdit();
        if (!visible) {
            if (focused) {
                m_lastFilterColumn = columnOf(focused);
                emit lastFilterColumnChanged(m_lastFilterColumn);
            }
            for (QLineEdit *edit : filterEdits()) edit->clear();
        }

        if (auto btn = qobject_cast<QToolButton*>(sender())) {
            btn->setToolTip(visible ? tr("Disable Filter") : tr("Enable Filter"));
        }

        for (QLineEdit *edit : filterEdits()) edit->setVisible(visible);

        emit geometriesChanged();
        adjustPositions();

        if (visible) focusLastFilterField();
        else if (focused) emit focusTableRequested(false);
    }

    void adjustPositions() {
        if (!m_filtersVisible || !address_filter || !name_filter || !type_filter
            || !test_filter || count() < ProfilesTableModel::ColumnCount) {
	        return;
	    }

        const int editHeight = filterHeight();
        const int topPos = 7;
        QLineEdit *hiddenFocus = nullptr;

        int slotsLeft=0;
        for (auto *edit:filterEdits()) if(!isSectionHidden(columnOf(edit))) ++slotsLeft;
        int x=3;
        auto place = [&](QLineEdit *edit, int section) {
            const bool visible = !isSectionHidden(section);
            if (!visible) {
                if (edit->hasFocus()) hiddenFocus = edit;
                edit->clear();
            }
            edit->setVisible(visible);
            if (!visible) return;
            const int cell=(viewport()->width()-x)/qMax(1,slotsLeft--);
            const auto text=model()->headerData(section,Qt::Horizontal).toString();
            const auto hint=edit->fontMetrics().elidedText(text,Qt::ElideRight,qMax(1,cell-26));
            if (edit->placeholderText()!=hint) edit->setPlaceholderText(hint);
            edit->setGeometry(x,topPos,qMax(1,cell-7),editHeight);
            x+=cell;
        };
        for(auto *edit:filterEditsOnScreen()) place(edit,columnOf(edit));
        if (hiddenFocus) focusLastFilterField();
    }

signals:
    void typeFilterChanged(const QString &text);
    void addressFilterChanged(const QString &text);
    void nameFilterChanged(const QString &text);
    void testFilterChanged(const QString &text);
    void focusTableRequested(bool selectFirst);
    void lastFilterColumnChanged(int column);
    void columnOrderChanged();
    void mouseReleased();
    // The checkable toolbutton owns the visible state, so it has to be the one to untoggle us.
    void closeRequested();

private:
    int filterHeight() const { return qMax(32,fontMetrics().height()+14); }
    std::array<QLineEdit*, 4> filterEdits() const {
        return {type_filter, address_filter, name_filter, test_filter};
    }

    std::array<QLineEdit*, 4> filterEditsOnScreen() const {
        auto edits = filterEdits();
        std::ranges::sort(edits, {}, [this](QLineEdit *edit) { return visualIndex(columnOf(edit)); });
        return edits;
    }

    void updateFilterTabOrder() {
        const auto edits = filterEditsOnScreen();
        for (size_t i = 1; i < edits.size(); ++i) setTabOrder(edits[i - 1], edits[i]);
    }

    static bool isTextEditingKey(QKeyEvent *key) {
        if (!(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
            return key->key() < Qt::Key_F1 || key->key() > Qt::Key_F35;
        }
        for (auto standard : {QKeySequence::SelectAll, QKeySequence::Copy, QKeySequence::Cut,
                              QKeySequence::Paste, QKeySequence::Undo, QKeySequence::Redo,
                              QKeySequence::MoveToStartOfLine, QKeySequence::MoveToEndOfLine,
                              QKeySequence::SelectStartOfLine, QKeySequence::SelectEndOfLine,
                              QKeySequence::DeleteStartOfWord, QKeySequence::DeleteEndOfWord}) {
            if (key->matches(standard)) return true;
        }
        return false;
    }

    QLineEdit *focusedEdit() const {
        for (QLineEdit *edit : filterEdits()) {
            if (edit->hasFocus()) return edit;
        }
        return nullptr;
    }

    QLineEdit *editForColumn(int column) const {
        switch (column) {
        case ProfilesTableModel::ColType:       return type_filter;
        case ProfilesTableModel::ColAddress:    return address_filter;
        case ProfilesTableModel::ColName:       return name_filter;
        case ProfilesTableModel::ColExitIP:     return test_filter;
        default:                                return nullptr;
        }
    }

    int columnOf(QLineEdit *edit) const {
        if (edit == type_filter)    return ProfilesTableModel::ColType;
        if (edit == address_filter) return ProfilesTableModel::ColAddress;
        if (edit == name_filter)    return ProfilesTableModel::ColName;
        if (edit == test_filter)    return ProfilesTableModel::ColExitIP;
        return -1;
    }

    SubscriptionInfoCard *m_subCard;
    QLineEdit* type_filter;
    QLineEdit* address_filter;
    QLineEdit* name_filter;
    QLineEdit* test_filter;
    bool m_filtersVisible = false;
    int m_lastFilterColumn = ProfilesTableModel::ColName;
    int m_sortSection = -1;
    bool m_sortDescending = false;
};
