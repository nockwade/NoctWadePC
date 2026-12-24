#include <QScopeGuard>
#include "include/ui/mainwindow.h"
#include "NkrVersion.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QThread>
#include <QUrl>
#include <array>
#include <optional>

#include "include/api/RPC.h"
#include "include/api/remote/Server.hpp"
#include "include/configs/generate.h"
#include "include/engine/EditLocks.h"
#include "include/engine/EngineHost.h"
#include "include/engine/Lifecycle.h"
#include "include/engine/ThreadCheck.h"
#include "include/engine/app/ExitController.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/Dashboard.h"
#include "include/engine/services/RouteService.h"
#include "include/engine/supervisor/CoreSupervisor.h"
#include "include/global/Configs.hpp"
#include "include/global/HTTPRequestHelper.hpp"
#include "include/global/LocalNetwork.hpp"
#include "include/global/Logger.hpp"
#include "include/scanner/ScanManager.h"
#include "include/sys/HostPresence.hpp"
#include "include/sys/KillSwitch.hpp"
#include "include/sys/SystemProxy.hpp"
#include "include/ui/mainWindow/MainWindowInternal.h"

#include "include/ui/app/dialog_update.h"
#include "include/ui/group/dialog_manage_groups.h"
#include "include/ui/setting/dialog_basic_settings.h"
#include "include/ui/setting/dialog_integration.h"
#include "include/ui/setting/dialog_manage_routes.h"
#include "include/ui/setting/dialog_otp_manager.h"
#include "include/ui/setting/dialog_preset_settings.h"
#include "include/ui/setting/dialog_vpn_settings.h"
#include "include/ui/setting/RawRouteItem.h"
#include "include/ui/setting/RouteItem.h"
#include "include/database/RoutesRepo.h"

#ifdef Q_OS_WIN
#include "3rdparty/WinCommander.hpp"
#include "include/sys/CoreElevation.hpp"
#include "include/sys/windows/guihelper.h"
#include "include/sys/windows/WinVersion.h"
#endif

void MainWindow::on_menu_basic_settings_triggered() {
    USE_DIALOG(DialogBasicSettings)
}

void MainWindow::on_menu_manage_groups_triggered() {
    USE_DIALOG(DialogManageGroups)
}

void MainWindow::on_menu_routing_settings_triggered() {
    if (dialog_is_using) return;
    setDialogInUse(true);
    auto dialog = new DialogManageRoutes(this);
    connect(dialog, &QDialog::finished, this, [=,this] {
        dialog->deleteLater();
        setDialogInUse(false);
    });
    dialog->show();
}

void MainWindow::openRouteProfileEditor(int routeId) {
    // Also keeps the routing dialog from saving its stale copy over this edit.
    if (dialog_is_using) return;
    const auto profile = Configs::dataManager->routesRepo->GetRouteProfile(routeId);
    if (profile == nullptr) return;
    setDialogInUse(true);

    const auto onSaved = [](const std::shared_ptr<Configs::RouteProfile>& chain) {
        if (const auto error = Engine::RouteService::Save(chain)) MW_show_log(error->message);
    };
    QDialog* editor;
    if (profile->isRaw) {
        auto* raw = new RawRouteItem(this, profile);
        connect(raw, &RawRouteItem::settingsChanged, this, onSaved);
        editor = raw;
    } else {
        auto* item = new RouteItem(this, profile);
        connect(item, &RouteItem::settingsChanged, this, onSaved);
        editor = item;
    }
    // The API must not edit what this editor saves back on OK.
    auto routeLock = std::make_shared<Engine::EditLock>(Engine::EditTarget::Routes, routeId);
    connect(editor, &QDialog::finished, this, [this, editor, routeLock]() mutable {
        routeLock.reset();
        editor->deleteLater();
        setDialogInUse(false);
    });
    editor->setWindowModality(Qt::ApplicationModal);
    editor->show();
}

void MainWindow::on_menu_vpn_settings_triggered() {
    USE_DIALOG(DialogVPNSettings)
}

void MainWindow::on_menu_preset_settings_triggered() {
    USE_DIALOG(DialogPresetSettings)
}

void MainWindow::on_menu_otp_manager_triggered() {
    USE_DIALOG(DialogOtpManager)
}

void MainWindow::on_menu_integration_settings_triggered() {
    if (dialog_is_using) return;
    setDialogInUse(true);
    auto dialog = new DialogIntegration(this, getActionsForShortcut());
    connect(dialog, &QDialog::finished, this, [=,this]
    {
        dialog->deleteLater();
        setDialogInUse(false);
    });
    dialog->show();
}

void MainWindow::saveWindowState() {
    auto* settings = Configs::dataManager->settingsRepo.get();

    settings->mainWindowGeometry = this->saveGeometry().toBase64(QByteArray::Base64Encoding);
    if (!isMaximized()) {
        auto news = QString("%1x%2").arg(size().width()).arg(size().height());
        if (settings->mw_size != news) settings->mw_size = news;
    }
    settings->splitter_state = ui->splitter->saveState().toBase64();
}

void MainWindow::saveColumnWidths() {
    const auto group = std::exchange(m_columnWidthGroup, nullptr);
    if (group == nullptr) return;
    m_columnWidthSave->stop();
    // A backup restore leaves this group older than its row until the restart.
    if (Configs::dataManager->settingsRepo->noSave) return;
    Configs::dataManager->groupsRepo->SaveView(group);
}

void MainWindow::on_commitDataRequest() {
    saveWindowState();
    saveColumnWidths();
    exitController()->persistSessionState();
}

void MainWindow::on_menu_exit_triggered() {
    // A teardown already running quits on its own; a second request would cut its nested waits short.
    if (Configs::dataManager->settingsRepo->prepare_exit || exitController()->exitInProgress()) return;
    exitController()->setExitInProgress(true);
    // A request made during the teardown below may overwrite exit_reason.
    const auto reason = exit_reason;
    const bool unattended = m_exitUnattended;
    const bool restart = reason == ExitReason::Restart || reason == ExitReason::RestartWithTun ||
                         reason == ExitReason::RestartElevated;
    const auto program = QApplication::applicationFilePath();
    QStringList arguments;
    if (restart) {
        arguments = LaunchArgs_WithoutPayload(Configs::dataManager->settingsRepo->argv);
        if (arguments.length() > 0) {
            arguments.removeFirst();
            arguments.removeAll("-tray");
            arguments.removeAll("-flag_restart_tun_on");
        }
        if (reason == ExitReason::RestartWithTun) arguments << "-flag_restart_tun_on";
        if (unattended && m_exitKeepTray) arguments << "-tray";
    }

    bool relaunched = false;
#ifdef Q_OS_WIN
    if (reason == ExitReason::RestartWithTun || reason == ExitReason::RestartElevated) {
        // Asked before the teardown so a declined UAC prompt leaves this instance running; the new one waits for this pid to exit.
        const auto elevatedArguments = arguments + QStringList{QString("-wait_pid=%1").arg(QCoreApplication::applicationPid())};
        const bool launched = WinCommander::runProcessElevated(program, elevatedArguments, QApplication::applicationDirPath(), 1, false) == 0;
        if (!launched) {
            exitController()->setExitInProgress(false);
            exit_reason = ExitReason::None;
            MW_show_log(tr("Restart as administrator was cancelled, Throne keeps running"));
            return;
        }
        relaunched = true;
    }
#endif

    Engine::host()->shutdown(!unattended);
    if (restart && !relaunched) {
        QDir::setCurrent(QApplication::applicationDirPath());
        // Until this process exits it holds the data dir lock and still answers on the instance socket.
        arguments << QString("-wait_pid=%1").arg(QCoreApplication::applicationPid());
        QProcess::startDetached(program, arguments);
    }
    QCoreApplication::quit();
}

void MainWindow::request_unattended_exit(ExitReason reason) {
    if (Configs::dataManager->settingsRepo->prepare_exit || exitController()->exitInProgress()) return;
    m_exitUnattended = true;
    m_exitKeepTray = isHidden();
    exit_reason = reason;
    on_menu_exit_triggered();
}

void MainWindow::toggle_system_proxy() {
    auto currentState = Configs::dataManager->settingsRepo->spmode_system_proxy;
    if (currentState) {
        connection()->setSystemProxy(false);
    } else {
        connection()->setSystemProxy(true);
    }
}

void MainWindow::toggle_tun() {
    const auto state = connection()->connectionState();
    if (state == ConnectionState::Connecting || state == ConnectionState::Stopping) return;
    connection()->setTun(!Configs::dataManager->settingsRepo->spmode_vpn);
}

bool MainWindow::StopVPNProcess() {
    supervisor()->killForPrivilegeChange();
    return true;
}

void MainWindow::show_startstop_menu() {
    const bool running = runningSnapshot() != nullptr;
    const bool killSwitch = Configs::dataManager->settingsRepo->kill_switch;
    if (!running && !killSwitch) return;
    QMenu menu(this);
    if (running) menu.addAction(ui->actionGo_to_Running_Profile);
    if (running && killSwitch) menu.addSeparator();
    if (killSwitch) connect(menu.addAction(tr("Disable kill switch")), &QAction::triggered, this, [this] { confirm_disable_kill_switch(); });
    auto *button = ui->toolButton_startstop;
    menu.exec(button->mapToGlobal(QPoint(0, button->height())));
}

void MainWindow::confirm_disable_kill_switch() {
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Disable kill switch"),
                                tr("Turn off the kill switch? Traffic that does not go through Throne will no longer be blocked."),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    auto *disable = box->addButton(tr("Disable kill switch"), QMessageBox::DestructiveRole);
    auto *cancel = box->addButton(QMessageBox::Cancel);
    // Cancel is the default, so a stray Enter cannot complete the two-step disable.
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    connect(box, &QMessageBox::finished, this, [this, box, disable] {
        if (box->clickedButton() == disable) connection()->disableKillSwitch();
    });
    box->open();
}

namespace {

constexpr auto dashboardDownloadURL = "https://github.com/SagerNet/sing-box-dashboard/archive/refs/heads/gh-pages.zip";

} // namespace

void MainWindow::OpenDashboard() {
    const auto &settings = *Configs::dataManager->settingsRepo;
    const auto port = settings.core_box_api_port;
    if (port <= 0) {
        MessageBoxWarning(software_name, tr("The sing-box API is disabled. Set a listen port in Settings > Integration Settings > Core APIs."));
        return;
    }
    if (Engine::Lifecycle::RunningProfileId() < 0) {
        MessageBoxWarning(software_name, tr("Start a profile first; the dashboard is served by the running core."));
        return;
    }

    const auto show = [this, port] {
        Engine::Dashboard::SeedApi();
        // Fragment, not query: browsers never send it to the server.
        QUrl url(QString("http://127.0.0.1:%1/dashboard/throne.html").arg(port));
        url.setFragment(QString("secret=%1&url=127.0.0.1:%2")
                            .arg(QString::fromUtf8(QUrl::toPercentEncoding(Configs::dataManager->settingsRepo->core_box_api_secret)))
                            .arg(port),
                        QUrl::StrictMode);
        QDesktopServices::openUrl(url);
    };

    Engine::Dashboard::SeedApi();
    if (QFile::exists(QDir(Configs::apiDashboardDir).filePath("index.html"))) {
        show();
        return;
    }

    if (QMessageBox::question(this, tr("Web dashboard"),
                              tr("The dashboard is not installed yet. Download it now?"))
        != QMessageBox::StandardButton::Yes) {
        return;
    }

    runOnNewThread([=, this] {
        if (!mu_download_dashboard.tryLock()) {
            runOnUiThread([=, this] {
                MessageBoxWarning(tr("Cannot start"), tr("A dashboard download is already running"));
            });
            return;
        }
        const auto archive = QString("throne-dashboard.zip");
        auto error = NetworkRequestHelper::DownloadAsset(dashboardDownloadURL, archive, true);
        if (error.isEmpty()) {
            bool ok = false;
            error = API::defaultClient->InstallDashboard(&ok, Configs::GetBasePath() + "/" + archive,
                                                         QDir(Configs::apiDashboardDir).absolutePath());
            if (!ok && error.isEmpty()) error = tr("The core did not answer.");
        }
        QFile::remove(Configs::GetBasePath() + "/" + archive);
        mu_download_dashboard.unlock();

        runOnUiThread([=, this] {
            if (!error.isEmpty()) {
                MessageBoxWarning(tr("Failed to install the dashboard"), error);
                return;
            }
            show();
        });
    });
}

#include <QProgressDialog>
#include <QTemporaryDir>
#include <QJsonDocument>

void MainWindow::CheckUpdate() {
    const QString title=QStringLiteral("Обновления NoctWadePC");
    const auto root=QCoreApplication::applicationDirPath();
    const auto helper=root+"/NoctWadePCUpdate.exe";
    QFile channel(root+"/updates.txt");
    if (!channel.open(QIODevice::ReadOnly) || channel.readAll().trimmed().isEmpty()) {
        QMessageBox::information(this,title,QStringLiteral("Версия %1\n\nКанал пока не подключён. После публикации укажите владельца и репозиторий в updates.txt рядом с NoctWadePC.exe в формате OWNER/REPO. Используйте только доверенный источник.").arg(NKR_VERSION));
        return;
    }
    auto *action=ui->actionCheck_For_Update;
    if(!action->isEnabled()) return;
    action->setEnabled(false);
    const auto done=qScopeGuard([action]{action->setEnabled(true);});
    auto run=[&](QStringList args,QString text)->QJsonObject {
        QProgressDialog bar(text,QStringLiteral("Отмена"),0,0,this);
        bar.setWindowTitle(title);
        bar.setWindowModality(Qt::WindowModal);
        bar.setAutoClose(false);
        bar.setMinimumDuration(0);
        QProcess job;
        QJsonObject response;
        auto read=[&]{
            while(job.canReadLine()) {
                auto obj=QJsonDocument::fromJson(job.readLine()).object();
                if(obj.contains("progress")) {bar.setMaximum(100); bar.setValue(obj["progress"].toInt());}
                else response=obj;
            }
        };
        connect(&job,&QProcess::readyReadStandardOutput,&bar,read);
        connect(&job,&QProcess::finished,&bar,[&]{read();bar.accept();});
        connect(&job,&QProcess::errorOccurred,&bar,[&]{bar.accept();});
        job.setWorkingDirectory(root);
        job.start(helper,args);
        if(bar.exec()!=QDialog::Accepted){job.kill();job.waitForFinished();return {};}
        if(response.isEmpty() || response.contains("error") || job.exitCode()!=0){
            QMessageBox::warning(this,title,response["error"].toString(QStringLiteral("Проверьте наличие NoctWadePCUpdate.exe и доступ к сети.")));
            return {};
        }
        return response;
    };
    auto info=run({"check",NKR_VERSION},QStringLiteral("Проверяем GitHub Releases…"));
    if(info.isEmpty()) return;
    if(!info["newer"].toBool()) {
        QMessageBox::information(this,title,QStringLiteral("Установлена актуальная версия: %1").arg(NKR_VERSION));return;
    }
    auto busy=[&]{
        auto other=Sys::HostPresence::OtherHeadless();
        if(other && Sys::HostPresence::SameInstall(*other,root)) {
            QMessageBox::warning(this,title,QStringLiteral("Сначала остановите фоновый экземпляр NoctWadePC."));return true;
        }
        return exitController()->exitInProgress();
    };
    if(busy()) return;
    QMessageBox ask(QMessageBox::Information,title,QStringLiteral("%1 → %2\nGitHub: %3 · %4 МБ\n\nСкачать и установить? Клиент перезапустится, соединение прервётся.")
        .arg(NKR_VERSION,info["tag"].toString(),info["repo"].toString(),QString::number(info["size"].toDouble()/1048576,'f',1)),QMessageBox::Cancel,this);
    ask.setTextFormat(Qt::PlainText);
    ask.setDetailedText(info["notes"].toString());
    auto *install=ask.addButton(QStringLiteral("Скачать и установить"),QMessageBox::AcceptRole);
    ask.exec(); if(ask.clickedButton()!=install) return;
    QTemporaryDir stage(root+"/.nw-update-XXXXXX");
    auto copy=stage.filePath("install.exe");
    if(!stage.isValid() || !QFile::copy(helper,copy)) {
        QMessageBox::warning(this,title,QStringLiteral("Нет доступа на запись. Перенесите клиент в доступную папку."));return;
    }
    if(run({"fetch",NKR_VERSION,info["digest"].toString(),info["tag"].toString(),stage.path()},QStringLiteral("Загрузка и проверка SHA-256…")).isEmpty() || busy()) return;
    QStringList args={"install",QString::number(QCoreApplication::applicationPid()),info["digest"].toString()};
    auto restart=LaunchArgs_WithoutPayload(Configs::dataManager->settingsRepo->argv);
    if(!restart.isEmpty()) restart.removeFirst();
    restart.removeAll("-tray");
    if(!QProcess::startDetached(copy,args+restart,root)) {
        QMessageBox::warning(this,title,QStringLiteral("Не удалось запустить установщик."));return;
    }
    stage.setAutoRemove(false);
    on_menu_exit_triggered();
}
