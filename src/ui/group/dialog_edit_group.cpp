#include "include/ui/group/dialog_edit_group.h"

#include <QClipboard>
#include "include/ui/widget/SubscriptionPages.hpp"
#include <QMessageBox>
#include <QHash>
#include <QStringListModel>
#include <QCompleter>
#include <QTimer>
#include <QAbstractItemView>
#include <QUrl>

#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/engine/Lifecycle.h"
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
    loadedFrontProxy = CACHE.front_proxy = ent->front_proxy_id;
    loadedLandingProxy = LANDING.landing_proxy = ent->landing_proxy_id;

    if (ent->id >= 0) { // already a group
        ui->type->setDisabled(true);
        if (!ent->Profiles().isEmpty()) {
            ui->cat_share->setVisible(true);
        }
    }

    auto proxyListRaw = Configs::dataManager->profilesRepo->GetAllProfileIDNameMapped();
    QHash<int, QString> idToName;
    idToName.reserve(proxyListRaw.size());
    for (const auto& [id, name] : proxyListRaw) idToName.insert(id, name);
    QList<std::pair<int, QString>> proxyList;
    // An auto selector moves server on its own, so it cannot hold a fixed front/landing slot.
    const auto selectorIDsRaw = Configs::dataManager->profilesRepo->GetProfileIdsByType("autoselector");
    const QSet<int> selectorIDs(selectorIDsRaw.begin(), selectorIDsRaw.end());
    auto groupIDs = Configs::dataManager->groupsRepo->GetGroupsTabOrder();
    for (auto groupID: groupIDs) {
        auto group = Configs::dataManager->groupsRepo->GetGroup(groupID);
        if (!group) continue;
        const QString prefix = "[" + group->name + "] ";
        for (int profileID : group->DisplayedProfiles()) {
            if (selectorIDs.contains(profileID)) continue;
            auto it = idToName.constFind(profileID);
            if (it == idToName.constEnd()) continue;
            proxyList << std::make_pair(profileID, prefix + it.value());
        }
    }
    QStringList proxyNameList;
    proxyNameToId.clear();
    proxyNameToId.insert("None", -1);
    proxyNameToId.insert(tr("None"), -1);
    ui->front_proxy->setMaxCount(200);
    ui->landing_proxy->setMaxCount(200);
    ui->front_proxy->blockSignals(true);
    ui->landing_proxy->blockSignals(true);
    ui->front_proxy->setUpdatesEnabled(false);
    ui->landing_proxy->setUpdatesEnabled(false);
    ui->front_proxy->addItem(tr("None"), QVariant(-1));
    ui->landing_proxy->addItem(tr("None"), QVariant(-1));
    // Listed and selected, so OK keeps the stored id of a deleted profile unless another entry is picked.
    const auto addMissingProfile = [this](QComboBox *combo, int id) {
        if (id < 0 || Configs::dataManager->profilesRepo->GetProfile(id) != nullptr) return;
        combo->addItem(get_proxy_name(id), QVariant(id));
        combo->setCurrentIndex(combo->count() - 1);
    };
    addMissingProfile(ui->front_proxy, CACHE.front_proxy);
    addMissingProfile(ui->landing_proxy, LANDING.landing_proxy);
    const int comboCap = ui->front_proxy->maxCount();
    int comboCount = 1; // "None" already added
    for (const auto&[id, name] : proxyList) {
        proxyNameList.append(name);
        if (!proxyNameToId.contains(name)) {
            proxyNameToId.insert(name, id);
        }
        if (comboCount < comboCap) {
            ui->front_proxy->addItem(name, QVariant(id));
            ui->landing_proxy->addItem(name, QVariant(id));
            ++comboCount;
        }
    }
    ui->front_proxy->blockSignals(false);
    ui->landing_proxy->blockSignals(false);
    ui->front_proxy->setUpdatesEnabled(true);
    ui->landing_proxy->setUpdatesEnabled(true);

    auto proxyCompleterModel = new QStringListModel(proxyNameList, this);

    auto attachDebouncedCompleter = [this](QComboBox* combo, QCompleter* completer) {
        auto* lineEdit = combo->lineEdit();
        completer->setWidget(lineEdit);
        auto* debounce = new QTimer(this);
        debounce->setSingleShot(true);
        debounce->setInterval(300);
        connect(debounce, &QTimer::timeout, completer, [completer, lineEdit] {
            const QString text = lineEdit->text();
            if (text.isEmpty()) return;
            completer->setCompletionPrefix(text);
            completer->complete();
        });
        connect(lineEdit, &QLineEdit::textEdited, debounce, [debounce, completer](const QString& text) {
            if (text.isEmpty()) {
                debounce->stop();
                completer->popup()->hide();
                return;
            }
            debounce->start();
        });
        connect(completer, qOverload<const QString&>(&QCompleter::activated),
                         lineEdit, [combo, lineEdit](const QString& text) {
            lineEdit->setText(text);
            const int index = combo->findText(text, Qt::MatchExactly);
            if (index >= 0) {
                combo->setCurrentIndex(index);
            }
        });
    };

    ui->front_proxy->setEditable(true);
    ui->front_proxy->setCurrentText(get_proxy_name(CACHE.front_proxy));
    ui->front_proxy->setInsertPolicy(QComboBox::NoInsert);
    auto frontCompleter = new QCompleter(this);
    frontCompleter->setModel(proxyCompleterModel);
    frontCompleter->setCompletionMode(QCompleter::PopupCompletion);
    frontCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    frontCompleter->setFilterMode(Qt::MatchContains);
    ui->front_proxy->setCompleter(nullptr);
    attachDebouncedCompleter(ui->front_proxy, frontCompleter);
    connect(ui->front_proxy, &QComboBox::currentIndexChanged, this, [=,this](int index){
        CACHE.front_proxy = ui->front_proxy->itemData(index).value<int>();
    });

    ui->landing_proxy->setEditable(true);
    ui->landing_proxy->setCurrentText(get_proxy_name(LANDING.landing_proxy));
    ui->landing_proxy->setInsertPolicy(QComboBox::NoInsert);
    auto landingCompleter = new QCompleter(this);
    landingCompleter->setModel(proxyCompleterModel);
    landingCompleter->setCompletionMode(QCompleter::PopupCompletion);
    landingCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    landingCompleter->setFilterMode(Qt::MatchContains);
    ui->landing_proxy->setCompleter(nullptr);
    attachDebouncedCompleter(ui->landing_proxy, landingCompleter);
    connect(ui->landing_proxy, &QComboBox::currentIndexChanged, this, [=,this](int index){
        LANDING.landing_proxy = ui->landing_proxy->itemData(index).value<int>();
    });

    const auto proxyRule = [this](QComboBox *combo, const QString &loaded) {
        return [this, combo, loaded](const QString &text) {
            const QString trimmed = text.trimmed();
            // An untouched name keeps the stored selection, which may sit outside the listed groups.
            if (trimmed.isEmpty() || trimmed == "None" || trimmed == tr("None") || text == loaded) return QString();
            for (const auto &name : {text, trimmed}) {
                if (combo->findText(name, Qt::MatchExactly) >= 0 || proxyNameToId.contains(name)) return QString();
            }
            return tr("No profile named \"%1\". Pick one from the list.").arg(trimmed);
        };
    };
    form->bind(ui->front_proxy, proxyRule(ui->front_proxy, ui->front_proxy->currentText())).raw();
    form->bind(ui->landing_proxy, proxyRule(ui->landing_proxy, ui->landing_proxy->currentText())).raw();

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

int DialogEditGroup::resolve_proxy_selection(QComboBox *combo, int fallback) const {
    const QString text = combo->currentText().trimmed();
    if (text.isEmpty() || text == "None" || text == tr("None")) {
        return -1;
    }

    const int index = combo->findText(text, Qt::MatchExactly);
    if (index >= 0) {
        return combo->itemData(index).value<int>();
    }

    auto it = proxyNameToId.constFind(text);
    if (it != proxyNameToId.constEnd()) {
        return it.value();
    }

    return fallback;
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
    if (const auto started = Configs::dataManager->profilesRepo->GetProfile(Engine::Lifecycle::ResumeTargetId());
        ent->id >= 0 && started != nullptr && started->gid == ent->id && Configs::RunningRouteId() >= 0 &&
        Configs::ResolveRouteId(routeId) != Configs::RunningRouteId()) {
        restartNeeded = true;
    }
    ent->route_id = routeId;
    ent->import_sub_route = !newUrl.isEmpty() && ui->import_sub_route->isChecked();
    // Written only when changed from the loaded value: deleting the profile meanwhile cleared the live pointer, and OK must not restore it.
    if (const int front = resolve_proxy_selection(ui->front_proxy, CACHE.front_proxy); front != loadedFrontProxy) ent->front_proxy_id = front;
    if (const int landing = resolve_proxy_selection(ui->landing_proxy, LANDING.landing_proxy); landing != loadedLandingProxy) {
        ent->landing_proxy_id = landing;
    }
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
        return QString("[" + group->name + "] ") + profile->name;
    }
    return tr("Missing profile (#%1)").arg(id);
}
