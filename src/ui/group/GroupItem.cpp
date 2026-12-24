#include <QProgressBar>
#include <QListWidget>
#include <QUrl>
#include "include/ui/group/GroupItem.h"

#include "include/ui/group/dialog_edit_group.h"
#include "include/ui/group/dialog_manage_groups.h"
#include "include/ui/utils/GuiUtils.hpp"
#include "include/configs/sub/GroupUpdater.hpp"

#include <QMessageBox>
#include <QPointer>

#include "include/database/GroupsRepo.h"
#include "include/engine/EngineHost.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/GroupService.h"
#include "include/ui/stats/dialog_endpoint_details.h"
#include "include/ui/widget/SubscriptionInfoCard.hpp"

namespace {
    QString ParseSubInfo(const Configs::Group &group) {
        const auto &sub = group.sub_info;
        QStringList parts;
        if (sub.valid && sub.has_quota) {
            QString remainStr = (sub.total > 0) ? QuotaSize(sub.remaining()) : QString::fromUtf8("\u221E");
            QString expireStr = (sub.expire > 0) ? DisplayTime(sub.expire, QLocale::ShortFormat) : QObject::tr("None");
            parts << QObject::tr("Used: %1 Remain: %2 Expire: %3").arg(QuotaSize(sub.used()), remainStr, expireStr);
        }
        if (sub.valid && sub.expire > 0) {
            parts << SubscriptionInfoCard::expiryText(sub.expire);
        }
        if (const auto plan = Subscription::ResolveAutoUpdate(group); plan.interval > 0) {
            parts << QObject::tr("Auto-update: every %1").arg(Stats::HumanizeDuration(plan.interval));
        }
        return parts.join(" | ");
    }
}

GroupItem::GroupItem(QWidget *parent, const std::shared_ptr<Configs::Group> &ent, QListWidgetItem *item) : QWidget(parent), ui(new Ui::GroupItem) {
    ui->setupUi(this);
    this->setLayoutDirection(Qt::LeftToRight);

    setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    ui->verticalLayout->setContentsMargins(15,13,15,13);
    ui->verticalLayout->setSpacing(8);
    ui->horizontalLayout->removeWidget(ui->name);
    ui->horizontalLayout->insertWidget(0,ui->name,1);
    auto heading=ui->name->font();
    heading.setWeight(QFont::DemiBold);
    heading.setPixelSize(17);
    ui->name->setFont(heading);
    for(auto *label:{ui->name,ui->url,ui->subinfo}) {
        label->setWordWrap(true);
        label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        label->setMinimumWidth(0);
    }
    auto *quota=new QProgressBar(this);
    quota->setObjectName("quota");
    quota->setAccessibleName(QStringLiteral("Использовано трафика"));
    quota->setFixedHeight(5);
    quota->setTextVisible(false);
    ui->verticalLayout->addWidget(quota);
    auto *actions=new QHBoxLayout;
    for(auto *button:{ui->update_sub,ui->edit,ui->remove}) {
        ui->horizontalLayout->removeWidget(button);
        button->setCursor(Qt::PointingHandCursor);
        actions->addWidget(button);
    }
    actions->insertStretch(1);
    ui->verticalLayout->addLayout(actions);
    this->parentWindow = parent;
    this->ent = ent;
    this->item = item;
    if (ent == nullptr) return;

    ui->name->setTextFormat(Qt::PlainText);
    ui->url->setTextFormat(Qt::PlainText);
    ui->subinfo->setTextFormat(Qt::PlainText);

    connect(this, &GroupItem::edit_clicked, this, &GroupItem::on_edit_clicked);
    connect(Subscription::updater(), &Subscription::GroupUpdater::asyncUpdateCallback, this, [=,this](int gid) { if (gid == this->ent->id) refresh_data(); });

    refresh_data();
}

GroupItem::~GroupItem() {
    delete ui;
}

void GroupItem::refresh_data() {
    ui->name->setText(ent->name);

    auto type = ent->url.isEmpty() ? tr("Basic") : tr("Subscription");
    if (ent->archive) type = tr("Archive") + " " + type;
    type += " (" + Int2String(ent->Profiles().length()) + ")";
    ui->type->setText(type);

    const bool subscribed=!ent->url.isEmpty();
    ui->url->setVisible(subscribed);
    ui->update_sub->setVisible(subscribed);
    auto *quota=findChild<QProgressBar *>("quota");
    const auto &usage=ent->sub_info;
    quota->setVisible(subscribed && usage.valid && usage.has_quota && usage.total>0);
    quota->setValue(qRound(usage.percentUsed()));
    quota->setToolTip(QString::number(usage.percentUsed(),'f',1)+"%");
    if (ent->url.isEmpty()) {
        ui->url->hide();
        ui->subinfo->hide();
        ui->update_sub->hide();
    } else {
        const QUrl source(ent->url);
        ui->url->setText(source.isLocalFile() ? tr("Local file")
                         : source.host().isEmpty() ? QStringLiteral("…")
                         : source.toString(QUrl::RemoveUserInfo | QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment));
        QStringList info;
        if (ent->sub_last_update != 0) {
            info << tr("Last update: %1").arg(DisplayTime(ent->sub_last_update, QLocale::ShortFormat));
        }
        auto subinfo = ParseSubInfo(*ent);
        if (!subinfo.isEmpty()) {
            info << subinfo;
        }
        if (info.isEmpty()) {
            ui->subinfo->hide();
        } else {
            ui->subinfo->show();
            ui->subinfo->setText(info.join("\n"));
        }
    }
    const QString a11yText = QStringLiteral("%1, %2").arg(ent->name, type);
    setAccessibleName(a11yText);
    if (item != nullptr) item->setData(Qt::AccessibleTextRole, a11yText);
    fitRow();
}

void GroupItem::fitRow() {
    if (!item || !item->listWidget()) return;
    auto *list=item->listWidget();
    const int width=qMax(360,list->viewport()->width()-2*list->spacing());
    const auto margins=ui->verticalLayout->contentsMargins();
    const int inner=width-margins.left()-margins.right();
    const int titleWidth=qMax(1,inner-ui->type->sizeHint().width()-16);
    const auto fit=[](QLabel *label,int room) {
        // Do not use QLabel::heightForWidth after setFixedHeight: Qt clamps it to the previous minimum.
        const auto fm=label->fontMetrics();
        const int textHeight=fm.boundingRect(QRect(0,0,qMax(40,room-6),10000),Qt::TextWordWrap,label->text()).height();
        label->setFixedHeight(qMax(fm.height(),textHeight)+4);
    };
    fit(ui->name,titleWidth);
    fit(ui->url,inner);
    fit(ui->subinfo,inner);
    layout()->invalidate();
    const QSize size(width,layout()->sizeHint().height()+4);
    if(item->sizeHint()!=size) item->setSizeHint(size);
}

void GroupItem::on_update_sub_clicked() {
    Subscription::updater()->RefreshGroup(ent->id, nullptr, true);
}

void GroupItem::on_edit_clicked() {
    auto dialog = new DialogEditGroup(ent, parentWindow);
    connect(dialog, &QDialog::finished, this, [=,this] {
        dialog->deleteLater();
        if (dialog->result() != QDialog::Accepted) return;
        if (Engine::GroupService::Save(ent, dialog->RestartNeeded())) {
            MessageBoxWarning(software_name, tr("This group was deleted while you were editing it."));
            return;
        }
        if (dialog->RefreshNeeded()) Subscription::updater()->RefreshGroup(ent->id, nullptr, true);
    });
    dialog->show();
}

void GroupItem::on_remove_clicked() {
    auto *manage = qobject_cast<DialogManageGroups *>(parentWindow);
    if (manage == nullptr) return;
    const int id = ent->id;
    if (const auto error = manage->deleteGroup(id, true)) {
        if (error->code != QLatin1String("last_group")) MessageBoxWarning(software_name, GroupDeleteRefusalText(*error));
        return;
    }
    // The question box and a blocking stop run nested loops, where a refresh may remove this row; the box hangs off the dialog.
    const QPointer<GroupItem> self(this);
    if (QMessageBox::question(manage, tr("Confirmation"), tr("Remove %1?").arg(ent->name) + HopReferenceWarning(ent->Profiles(), id)) != QMessageBox::StandardButton::Yes || self == nullptr) {
        return;
    }
    if (const auto running = Engine::host()->connection()->runningSnapshot(); running != nullptr && running->gid == id) {
        Engine::host()->connection()->stop({.block = true});
        if (self == nullptr) return;
    }
    if (const auto error = manage->deleteGroup(id)) {
        MessageBoxWarning(software_name, GroupDeleteRefusalText(*error));
        return;
    }
    manage->refreshGroups();
}
