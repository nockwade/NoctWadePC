#include "include/ui/group/dialog_edit_group.h"

#include <QClipboard>
#include "include/ui/widget/SubscriptionPages.hpp"
#include <QMessageBox>
#include <QHash>
#include <QCompleter>
#include <QTimer>
#include <QAbstractItemView>
#include <QAbstractProxyModel>
#include <QUrl>

#include <algorithm>

#include "include/configs/HopPath.h"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/engine/Lifecycle.h"
#include "include/global/Common.h"
#include "include/global/RunningProfiles.hpp"
#include "include/global/Validation.hpp"
#include "include/ui/group/dialog_edit_group_advanced.h"
#include "include/ui/utils/ValidationForm.h"


#define ADJUST_SIZE runOnThread([=,this] { adjustSize(); adjustPosition(mainwindow); }, this);

DialogEditGroup::DialogEditGroup(const std::shared_ptr<Configs::Group> &ent, QWidget *parent, Presentation mode) : QDialog(parent), ui(new Ui::DialogEditGroup) {
    const bool embedded = mode==Presentation::SubscriptionPage;
    if (embedded) setWindowFlags(Qt::Widget);
    ui->setupUi(this);
    connect(ui->revealUrl, &QPushButton::toggled, this, [this](bool show) {
        ui->url->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
        ui->revealUrl->setText(show ? tr("Hide URL") : tr("Show URL"));
    });
    connect(ui->type, &QComboBox::currentIndexChanged, this, [this] { ui->revealUrl->setChecked(false); });
    this->ent = ent;
    if (ent->id >= 0) editLock.emplace(Engine::EditTarget::Group, ent->id);
    form = new Validation::Form(this);
    if (!embedded) form->attachStatus(ui->buttonBox);

    connect(ui->type, &QComboBox::currentIndexChanged, this, [=,this](int index) {
        ui->cat_sub->setHidden(index == 0);
        ui->advanced->setHidden(index == 0);
        if (!embedded) { ADJUST_SIZE }
    });
    form->bind(ui->url, [](const QString &text) {
        // The fetcher's QNetworkAccessManager reads file:// URLs too, and those carry no host.
        if (QUrl(text.trimmed()).isLocalFile()) return QString();
        return Validation::Url(text, {QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("file")}, Validation::Empty::Required);
    }).when([this] { return ui->type->currentIndex() == 1; });

    ui->name->setText(ent->name);
    ui->auto_clear_unavailable->setChecked(ent->auto_clear_unavailable);
    ui->skip_auto_update->setChecked(ent->skip_auto_update);
    ui->import_sub_route->setChecked(ent->import_sub_route);
    ui->hide_card->setChecked(ent->sub_options.hide_card);

    const auto &routesRepo = Configs::dataManager->routesRepo;
    const auto globalRoute = routesRepo->GetRouteProfile(Configs::dataManager->settingsRepo->current_route_id);
    ui->route->addItem(globalRoute != nullptr ? tr("Global (%1)").arg(globalRoute->name) : tr("Global"), QVariant(-1));
    for (const auto &route : routesRepo->GetAllRouteProfiles()) {
        const bool owned = ent->id >= 0 && route->source_gid == ent->id;
        ui->route->addItem(owned ? tr("%1 (from this subscription)").arg(route->name) : route->name, QVariant(route->id));
    }
    // A dangling id builds with the global routing profile, so it shows as Global.
    ui->route->setCurrentIndex(std::max(0, ui->route->findData(QVariant(ent->route_id))));
    loadedRoute = ui->route->currentData().toInt();
    subOptions = ent->sub_options;
    connect(ui->advanced, &QPushButton::clicked, this, [this] {
        auto dialog = new DialogEditGroupAdvanced(subOptions, this->ent->sub_info.server_interval,
                                                  static_cast<int>(this->ent->Profiles().size()), this);
        connect(dialog, &QDialog::accepted, this, [this, dialog] { subOptions = dialog->Options(); });
        connect(dialog, &QDialog::finished, dialog, &QDialog::deleteLater);
        dialog->open();
    });
    ui->url->setText(ent->url);
    ui->type->setCurrentIndex(ent->url.isEmpty() ? 0 : 1);
    ui->type->currentIndexChanged(ui->type->currentIndex());
    ui->cat_share->setVisible(false);

    if (ent->id >= 0) { // already a group
        ui->type->setDisabled(true);
        if (!ent->Profiles().isEmpty()) {
            ui->cat_share->setVisible(true);
        }
    }

    auto storedNames = Configs::dataManager->profilesRepo->GetAllProfileIDNameMapped();
    QHash<int, QString> profileNames;
    for (const auto &[id, name] : FixProfileDisplayName(storedNames)) profileNames.insert(id, name);
    const auto unusableFronts = Configs::UnusableGroupProxies(Configs::HopRole::Front);
    const auto unusableLandings = Configs::UnusableGroupProxies(Configs::HopRole::Landing);
    for (const int groupID : Configs::dataManager->groupsRepo->GetGroupsTabOrder()) {
        const auto group = Configs::dataManager->groupsRepo->GetGroup(groupID);
        if (!group) continue;
        const QString prefix = "[" + group->name + "] ";
        for (const int profileID : group->DisplayedProfiles()) {
            const auto it = profileNames.constFind(profileID);
            if (it == profileNames.constEnd()) continue;
            const std::pair<int, QString> choice(profileID, prefix + it.value());
            if (!unusableFronts.contains(profileID)) frontProxy.offered << choice;
            if (!unusableLandings.contains(profileID)) landingProxy.offered << choice;
        }
    }
    frontProxy.combo = ui->front_proxy;
    frontProxy.loaded = ent->front_proxy_id;
    setupProxyBox(frontProxy);
    landingProxy.combo = ui->landing_proxy;
    landingProxy.loaded = ent->landing_proxy_id;
    setupProxyBox(landingProxy);

    connect(ui->copy_links, &QPushButton::clicked, this, [=] {
        QStringList links;
        auto profiles = Configs::dataManager->profilesRepo->GetProfileBatch(ent->Profiles());
        for (const auto &profile: profiles) {
            if (profile->outbound->invalid) continue;
            auto link = profile->outbound->ExportToLink();
            if (link.isEmpty()) link = profile->outbound->ExportJsonLink();
            links += link;
        }
        QApplication::clipboard()->setText(links.join("\n"));
        MessageBoxInfo(software_name, tr("Copied"));
    });
    connect(ui->copy_links_nkr, &QPushButton::clicked, this, [=] {
        QStringList links;
        auto profiles = Configs::dataManager->profilesRepo->GetProfileBatch(ent->Profiles());
        for (const auto &profile: profiles) {
            if (!profile->outbound->invalid) links += profile->outbound->ExportJsonLink();
        }
        QApplication::clipboard()->setText(links.join("\n"));
        MessageBoxInfo(software_name, tr("Copied"));
    });

    if (embedded) {
        ui->type->setCurrentIndex(1);
        Noctwade::Onboarding::buildEditor(this,ui);
        return;
    }
    ui->name->setFocus();
    form->markAll();

    ADJUST_SIZE
}

DialogEditGroup::~DialogEditGroup() {
    delete ui;
}

void DialogEditGroup::focusSubscription(const QString &url) {
    if (!url.isEmpty()) ui->url->setText(url);
    ui->url->setFocus();
}

void DialogEditGroup::setupProxyBox(ProxyBox &box) {
    auto *combo = box.combo;
    combo->addItem(tr("None"), -1);
    for (const auto &[id, name] : box.offered) {
        if (combo->count() >= 200) break;
        combo->addItem(name, id);
    }
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    combo->setCompleter(nullptr);
    const auto select = [combo](int id, const QString &name) {
        if (combo->findData(id) < 0) combo->insertItem(1, name, id);
        combo->setCurrentIndex(combo->findData(id));
    };
    select(box.loaded, get_proxy_name(box.loaded));

    QStringList names;
    names.reserve(box.offered.size());
    for (const auto &choice : std::as_const(box.offered)) names << choice.second;
    auto *lineEdit = combo->lineEdit();
    auto *completer = new QCompleter(names, this);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setWidget(lineEdit);
    auto *debounce = new QTimer(this);
    debounce->setSingleShot(true);
    debounce->setInterval(300);
    connect(debounce, &QTimer::timeout, completer, [completer, lineEdit] {
        const QString text = lineEdit->text();
        if (text.isEmpty()) return;
        completer->setCompletionPrefix(text);
        completer->complete();
    });
    connect(lineEdit, &QLineEdit::textEdited, debounce, [debounce, completer](const QString &text) {
        if (text.isEmpty()) {
            debounce->stop();
            completer->popup()->hide();
            return;
        }
        debounce->start();
    });
    connect(completer, qOverload<const QModelIndex &>(&QCompleter::activated), combo, [&box, completer, select](const QModelIndex &index) {
        if (!index.isValid()) return;
        const auto *matches = static_cast<QAbstractProxyModel *>(completer->completionModel());
        const auto &[id, name] = box.offered.at(matches->mapToSource(index).row());
        select(id, name);
    });

    form->bind(combo, [this, &box](const QString &text) {
        return pickedProxy(box) ? QString() : tr("No profile named \"%1\". Pick one from the list.").arg(text.trimmed());
    }).raw();
}

std::optional<int> DialogEditGroup::pickedProxy(const ProxyBox &box) const {
    const QString text = box.combo->currentText();
    // Only the current entry tells two profiles with the same name apart.
    if (text == box.combo->itemText(box.combo->currentIndex())) return box.combo->currentData().toInt();
    for (const auto &name : {text, text.trimmed()}) {
        if (name.isEmpty() || name == "None") return -1;
        if (const int index = box.combo->findText(name); index >= 0) return box.combo->itemData(index).toInt();
        for (const auto &[id, offered] : box.offered) {
            if (offered == name) return id;
        }
    }
    return std::nullopt;
}

void DialogEditGroup::accept() {
    auto showError=[this](const QString &message) {
        auto *error=findChild<QLabel*>("subError");
        error->setText(message);error->show();
        QTimer::singleShot(0,error,[error,this]{findChild<QScrollArea*>("subscriptionScroll")->ensureWidgetVisible(error);});
    };
    if (saveSubscription) {
        // Validate collapsed proxy fields too. Show failures inline rather than opening another dialog.
        auto *expand=findChild<QPushButton*>("expand");
        const bool expanded=expand->isChecked();
        auto *extra=ui->front_proxy->parentWidget();
        extra->show();
        const auto issues=form->issues();
        extra->setVisible(expanded);
        for (const auto &issue:issues) {
            if (issue.severity!=Validation::Severity::Error) continue;
            if (issue.widget && extra->isAncestorOf(issue.widget)) expand->setChecked(true);
            if (issue.widget) issue.widget->setFocus();
            showError(issue.message);
            return;
        }
    } else if (!form->validateAll()) return;
    // A box left alone follows the stored id: an update may have linked the subscription's own routing profile meanwhile.
    if (ui->route->currentData().toInt() == loadedRoute) ui->route->setItemData(ui->route->currentIndex(), ent->route_id);
    // A basic group keeps no URL, even one typed before switching the type back.
    const QString newUrl = ui->type->currentIndex() == 1 ? ui->url->text().trimmed() : QString();
    if (newUrl != ent->url && QUrl(newUrl).scheme() == QStringLiteral("http")) {
        if (QMessageBox::warning(this, tr("Unencrypted subscription"),
                tr("HTTP exposes the link and allows profiles to be changed in transit. Use HTTPS if available. Continue?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    }
    const bool urlChanged = ent->url != newUrl;
    if (urlChanged) {
        ent->sub_info = Configs::SubUserInfo{};
        ent->sub_last_update = 0;
        ent->info.clear();
    }
    ent->name = ui->name->text().trimmed();
    if (ent->name.isEmpty() && !newUrl.isEmpty()) ent->name = QUrl(newUrl).host();
    ent->auto_clear_unavailable = ui->auto_clear_unavailable->isChecked();
    ent->url = newUrl;
    ent->skip_auto_update = ui->skip_auto_update->isChecked();
    refreshNeeded = ent->id >= 0 && !newUrl.isEmpty() && !ent->archive && (urlChanged || !ent->sub_options.SameFilters(subOptions));
    subOptions.hide_card = ui->hide_card->isChecked();
    ent->sub_options = subOptions;
    const int routeId = ui->route->currentData().toInt();
    const auto held = Engine::Lifecycle::HeldProfileIds();
    if (const auto started = Configs::dataManager->profilesRepo->GetProfile(held.value(0, -1));
        ent->id >= 0 && started != nullptr && started->gid == ent->id && Configs::RunningRouteId() >= 0 &&
        Configs::ResolveRouteId(routeId) != Configs::RunningRouteId()) {
        restartNeeded = true;
    }
    ent->route_id = routeId;
    ent->import_sub_route = !newUrl.isEmpty() && ui->import_sub_route->isChecked();
    const auto profiles = ent->Profiles();
    const bool inUse = std::any_of(profiles.cbegin(), profiles.cend(), [&held](int id) { return held.contains(id) || Configs::RunningUsesProfile(id); });
    // Written only when changed from the loaded value: deleting the profile meanwhile cleared the live pointer, and OK must not restore it.
    const auto write = [&](const ProxyBox &box, int &stored) {
        const int picked = pickedProxy(box).value_or(box.loaded);
        if (picked == box.loaded) return;
        stored = picked;
        restartNeeded |= inUse;
    };
    write(frontProxy, ent->front_proxy_id);
    write(landingProxy, ent->landing_proxy_id);
    if (saveSubscription) {
        const QString message=saveSubscription();
        if (!message.isEmpty()) {showError(message);return;}
    }
    QDialog::accept();
}

QString DialogEditGroup::get_proxy_name(int id) {
    if (id == -1) return tr("None");
    if (auto profile = Configs::dataManager->profilesRepo->GetProfile(id)) {
        auto group = Configs::dataManager->groupsRepo->GetGroup(profile->gid);
        if (group == nullptr) return tr("INVALID");
        const auto name = profile->name.trimmed().isEmpty() ? profile->outbound->DisplayTypeAndName() : profile->name;
        return "[" + group->name + "] " + name;
    }
    return tr("Missing profile (#%1)").arg(id);
}
