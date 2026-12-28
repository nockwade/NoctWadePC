#include "include/ui/mainwindow.h"

#include <QApplication>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLabel>
#include <QPainterPath>
#include "include/ui/widget/LaunchVeil.hpp"
#include "include/ui/utils/MotionPrefs.h"
#include "include/global/Configs.hpp"
#include <QCursor>
#include <QHelpEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QResizeEvent>
#include <QTabBar>
#include <QTimer>
#include <QToolTip>

#include "include/engine/connection/ConnectionManager.h"
#include "include/ui/utils/ProcessIcon.h"
#include "include/ui/widget/TrayOtpCodes.hpp"
#include "include/ui/widget/TrayProfileSelector.hpp"

#ifdef Q_OS_MACOS
#include "include/sys/macos/MacOS.h"
#endif

namespace {
    void applyNativeWindowTitle(QWidget *window) {
#ifdef Q_OS_MACOS
        // Hidden rather than cleared, so the title still names the window in the Dock, Mission Control and VoiceOver.
        Mac_HideWindowTitle(window->winId());
#else
        Q_UNUSED(window)
#endif
    }
}

void MainWindow::trayClickEvent() {
    constexpr qint64 recentlyActiveMs = 350;
    const bool wasRecentlyActive = isActiveWindow() ||
        (sinceWindowDeactivated.isValid() && sinceWindowDeactivated.elapsed() <= recentlyActiveMs);

    if (isVisible() && !isMinimized() && wasRecentlyActive) {
        HideWindow(this);
    } else {
        ActivateWindow(this);
        refresh_proxy_list_column_size();
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (tray->isVisible()) {
        HideWindow(this);
        event->ignore();
    } else {
        on_menu_exit_triggered();
    }
}

void MainWindow::changeEvent(QEvent *event) {
    const QEvent::Type type = event->type();

    if (type == QEvent::FontChange) {
        // QStyleSheetStyle caches font metrics and ignores FontChange; toggling the stylesheet repolishes.
        auto refreshStylesheetCache = [](QWidget *w) {
            const QString ss = w->styleSheet();
            if (ss.isEmpty()) return;
            w->setStyleSheet("");
            w->setStyleSheet(ss);
        };
        const auto allChildren = findChildren<QWidget*>();
        for (QWidget *w : allChildren) {
            refreshStylesheetCache(w);
        }
        // Never clear the app sheet first: that runs setStyle() and refills Qt's per-class font table over the new font (#1829).
        const QString appSheet = qApp->styleSheet();
        if (!appSheet.isEmpty()) {
            qApp->setStyleSheet(appSheet);
        }
        // After the repolish: with no font rule, QStyleSheetStyle resets a setFont() font to the parent's.
        applyLogBrowserFont();

        // Qt skips setFont when unchanged, so bump the point size to force a real FontChange.
        auto forceFontReapply = [](QWidget *w) {
            if (!w) return;
            const QFont currentFont = QApplication::font();
            QFont diffFont = currentFont;
            diffFont.setPointSize(currentFont.pointSize() + 1);
            w->setFont(diffFont);
            w->setFont(QFont());
            w->updateGeometry();
        };
        forceFontReapply(ui->profilesTableView);

        applyTopBarMetrics();
    }
    if (type == QEvent::FontChange ||
        type == QEvent::PaletteChange ||
        type == QEvent::StyleChange) {
        scheduleProxyListRefresh();
        refreshConnectionIcons();
    }
    if (type == QEvent::WindowStateChange) {
        syncConnectionViewState();
        if (m_columnRefitPending) refresh_proxy_list_column_size();
    }
    if (type == QEvent::ActivationChange) {
        // Not stamped from WindowDeactivate in eventFilter(): that only reaches visible filtered children.
        if (isActiveWindow()) sinceWindowDeactivated.invalidate();
        else sinceWindowDeactivated.start();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::showEvent(QShowEvent *event) {
    QMainWindow::showEvent(event);
    applyNativeWindowTitle(this);
    if (!m_presented && !isMinimized()) {
        m_presented=true;
        auto *veil=MotionPrefs::enabled() ? new Noctwade::LaunchVeil(this) : nullptr;
        if (veil) {
            if (auto *outline=findChild<QWidget *>("nwWindowOutline",Qt::FindDirectChildrenOnly)) veil->stackUnder(outline);
        }
        const auto consent=[this] {
            auto &settings=Configs::dataManager->settingsRepo;
            if (!isVisible() || isMinimized()) { m_presented=false;return; }
            if (settings->hwid_choice_made || settings->sub_send_hwid || settings->prepare_exit) return;
            auto *dialog=new QDialog(this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->setObjectName("hwidConsent");
            dialog->setWindowTitle(tr("Subscription privacy"));
            dialog->setWindowFlag(Qt::WindowContextHelpButtonHint, false);
            auto *box = new QVBoxLayout(dialog);
            box->setSizeConstraint(QLayout::SetFixedSize);
            box->setContentsMargins(24,22,24,22);
            box->setSpacing(14);
            const auto label = [dialog](const QString &text, int size, bool strong=false) {
                auto *line = new QLabel(text, dialog);
                line->setTextFormat(Qt::PlainText);
                line->setWordWrap(true);
                auto font = line->font();
                font.setPixelSize(size);
                font.setWeight(strong ? QFont::DemiBold : QFont::Normal);
                line->setFont(font);
                return line;
            };
            auto *heading = new QHBoxLayout;
            heading->setSpacing(12);
            auto *badge = new QLabel(dialog);
            QPixmap art(132,132);
            art.fill(Qt::transparent);
            {
                QPainter painter(&art);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.scale(3,3);
                auto accent = dialog->palette().link().color();
                auto tint = accent;
                tint.setAlpha(29);
                painter.setPen(Qt::NoPen);
                painter.setBrush(tint);
                painter.drawRoundedRect(QRectF(0,0,44,44),14,14);
                painter.setPen(QPen(accent,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                QPainterPath shield;
                shield.moveTo(22,10);
                shield.quadTo(27,13,32,14);
                shield.lineTo(32,21);
                shield.quadTo(32,29,22,34);
                shield.quadTo(12,29,12,21);
                shield.lineTo(12,14);
                shield.quadTo(17,13,22,10);
                painter.drawPath(shield);
                painter.drawPolyline(QPolygonF{{17.7,21.5},{20.8,24.6},{26.6,18.8}});
            }
            art.setDevicePixelRatio(3);
            badge->setPixmap(art);
            heading->addWidget(badge);
            heading->addWidget(label(tr("Share your device ID?"),20,true),1);
            box->addLayout(heading);
            auto *intro = label(tr("Some providers use HWID to link a subscription to one device."),14);
            intro->setFixedWidth(396);
            box->addWidget(intro);
            auto *details = new QFrame(dialog);
            details->setObjectName("hwidDetails");
            auto *fields = new QVBoxLayout(details);
            fields->setContentsMargins(14,12,14,12);
            fields->setSpacing(5);
            fields->addWidget(label(tr("If enabled, providers receive:"),13,true));
            auto *data = label(tr("Device ID (HWID), device model, operating system and its version."),13);
            data->setFixedWidth(368);
            fields->addWidget(data);
            box->addWidget(details);
            auto *hint = label(tr("Off by default. Change it in Settings → Subscriptions or for individual subscriptions."),13);
            hint->setFixedWidth(396);
            hint->setForegroundRole(QPalette::PlaceholderText);
            box->addWidget(hint);
            auto *actions = new QHBoxLayout;
            actions->setSpacing(10);
            box->addLayout(actions);
            auto *skip = new QPushButton(tr("Do not send"),dialog);
            auto *allow = new QPushButton(tr("Enable HWID"),dialog);
            skip->setObjectName("hwidSkip");
            allow->setObjectName("hwidAllow");
            for (auto *button : {skip,allow}) {
                button->setMinimumHeight(38);
                button->setCursor(Qt::PointingHandCursor);
                actions->addWidget(button,1);
            }
            dialog->setStyleSheet(R"(
                QFrame#hwidDetails {background:palette(base); border:none; border-radius:11px;}
                QDialog#hwidConsent QLabel {background:transparent; border:none; padding:0;}
                QDialog#hwidConsent QPushButton {border-radius:9px; font-size:14px; padding:0 10px; border:1px solid palette(midlight);}
                QDialog#hwidConsent QPushButton:hover {background:palette(highlight);}
                QDialog#hwidConsent QPushButton:focus {border:1px solid palette(link);}
                QDialog#hwidConsent QPushButton#hwidSkip {background:palette(link); color:palette(window); font-weight:600;}
                QDialog#hwidConsent QPushButton#hwidSkip:hover {border:2px solid palette(text);}
                QDialog#hwidConsent QPushButton:pressed {padding-top:2px;}
            )");
            skip->setDefault(true);
            skip->setFocus();
            allow->setAutoDefault(false);
            connect(skip,&QPushButton::clicked,dialog,&QDialog::reject);
            connect(allow,&QPushButton::clicked,dialog,&QDialog::accept);
            connect(dialog,&QDialog::finished,this,[](int result){
                auto &repo=Configs::dataManager->settingsRepo;
                repo->sub_send_hwid=result==QDialog::Accepted;
                repo->hwid_choice_made=true;
                repo->Save();
            });
            dialog->open();
        };
        if (veil) connect(veil,&QObject::destroyed,this,consent,Qt::QueuedConnection);
        else QTimer::singleShot(0,this,consent);
    }
    syncConnectionViewState();
    scheduleProxyListRefresh();
    if (m_columnRefitPending) refresh_proxy_list_column_size();
}

void MainWindow::hideEvent(QHideEvent *event) {
    QMainWindow::hideEvent(event);
    syncConnectionViewState();
}

void MainWindow::syncConnectionViewState() {
    const bool inView = isVisible() && !isMinimized()
        && ui->stats_widget->isVisible() && ui->stats_widget->currentWidget() == ui->connections_tab;
    Stats::connection_lister->SetInView(inView);
    if (!inView) ProcessIcon::DropCachedPixmaps();
}

void MainWindow::scheduleProxyListRefresh() {
    constexpr int proxyListRefreshDebounceMs = 200;
    if (m_proxyListRefreshDebounce) m_proxyListRefreshDebounce->start(proxyListRefreshDebounceMs);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasText()) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void MainWindow::dropEvent(QDropEvent* event)
{
    const auto mimeData = event->mimeData();

    if (mimeData->hasUrls()) {
        QStringList paths;
        for (const QUrl &url : mimeData->urls()) {
            if (url.isLocalFile()) paths << url.toLocalFile();
        }
        if (!paths.isEmpty()) {
            importFromFiles(paths);
            event->acceptProposedAction();
            return;
        }
    }

    if (mimeData->hasText()) {
        import_or_handle_deeplink(mimeData->text());
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::openTraySelector(bool routing) {
    // Recreated on each open; WA_DeleteOnClose frees the old one and clears the QPointer.
    if (traySelector) traySelector->close();

    TrayProfileSelector::Callbacks cb;
    cb.startProfile = [this](int id) { profile_start(id); };
    cb.stopProfile = [this]() { profile_stop(false, false, true); };
    cb.chooseRoute = [this](int id) { connection()->chooseRoute(id); };
    cb.isRunning = [this]() { return runningSnapshot() != nullptr; };
    cb.runningId = [this]() {
        const auto running = runningSnapshot();
        return running ? running->id : -1;
    };
    cb.runningGid = [this]() {
        const auto running = runningSnapshot();
        return running ? running->gid : -1;
    };
    cb.runningName = [this]() {
        const auto running = runningSnapshot();
        return running ? running->name : QString();
    };

    traySelector = new TrayProfileSelector(
        routing ? TrayProfileSelector::Routing : TrayProfileSelector::Server, cb, this);
    traySelector->popupAt(QCursor::pos());
}

void MainWindow::openTrayOtpCodes() {
    if (trayOtpCodes) trayOtpCodes->close();
    trayOtpCodes = new TrayOtpCodes(this);
    trayOtpCodes->popupAt(QCursor::pos());
}

void MainWindow::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (!qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
            profile_start();
            return;
        }
    }
    QMainWindow::keyPressEvent(event);
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event) {
    const QEvent::Type type = event->type();

    // Accepting the override keeps any window-level Esc shortcut from taking the key first.
    if ((type == QEvent::ShortcutOverride || type == QEvent::KeyPress) && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape
        && obj->isWidgetType() && ui->logToolbar->isAncestorOf(static_cast<QWidget *>(obj))) {
        if (type == QEvent::ShortcutOverride) event->accept();
        else logFilterButton->setChecked(false);
        return true;
    }

    if (type == QEvent::Resize && obj == ui->tabWidget->tabBar()) refresh_group_list_button();
    if (type == QEvent::ToolTip && obj == ui->tabWidget->tabBar()) {
        auto *bar = ui->tabWidget->tabBar();
        const auto *help = static_cast<QHelpEvent *>(event);
        if (const int index = bar->tabAt(help->pos()); index >= 0) {
            QToolTip::showText(help->globalPos(), groupTabToolTip(bar->tabData(index).toInt()), bar, bar->tabRect(index));
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    // The viewport, not the window: splitter moves and scrollbar toggles change its width too.
    if (type == QEvent::Resize && obj == ui->profilesTableView->viewport()) {
        const auto *resize = static_cast<QResizeEvent *>(event);
        // A taller viewport shows rows no refit has measured yet.
        if (resize->size().width() != resize->oldSize().width() || resize->size().height() > resize->oldSize().height()) {
            refresh_proxy_list_column_size();
        }
    }
    // QMenu triggers an action on a right-button release too, which would switch to the profile instead of editing it.
    auto *routeMenu = qobject_cast<QMenu *>(obj);
    const bool isRoutingMenu = routeMenu != nullptr && (routeMenu == ui->menuRouting_Menu || routeMenu->parent() == ui->menuRouting_Menu);
    if ((type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease) && isRoutingMenu
        && static_cast<QMouseEvent *>(event)->button() == Qt::RightButton) {
        const QAction *action = routeMenu->actionAt(static_cast<QMouseEvent *>(event)->position().toPoint());
        if (const QVariant routeId = action != nullptr ? action->property("routeProfileId") : QVariant(); routeId.isValid()) {
            if (type == QEvent::MouseButtonRelease) {
                routeMenu->close();
                ui->menuRouting_Menu->close();
                QTimer::singleShot(0, this, [this, id = routeId.toInt()] { openRouteProfileEditor(id); });
            }
            return true;
        }
    }
    if (type == QEvent::KeyPress && isRoutingMenu) {
        const auto *keyEvent = static_cast<QKeyEvent *>(event);
        const bool editKey = keyEvent->key() == Qt::Key_Menu
            || keyEvent->key() == Qt::Key_F2
            || (keyEvent->key() == Qt::Key_F10 && keyEvent->modifiers().testFlag(Qt::ShiftModifier));
        if (editKey) {
            if (const QAction *action = routeMenu->activeAction()) {
                if (const QVariant routeId = action->property("routeProfileId"); routeId.isValid()) {
                    routeMenu->close();
                    ui->menuRouting_Menu->close();
                    QTimer::singleShot(0, this, [this, id = routeId.toInt()] { openRouteProfileEditor(id); });
                    return true;
                }
            }
        }
    }
    if (type == QEvent::MouseButtonPress) {
        auto mouseEvent = dynamic_cast<QMouseEvent *>(event);
        if (obj == ui->label_running && mouseEvent->button() == Qt::LeftButton && runningSnapshot() != nullptr) {
            url_test_current();
            return true;
        } else if (obj == ui->label_inbound && mouseEvent->button() == Qt::LeftButton) {
            on_menu_basic_settings_triggered();
            return true;
        }
    } else if (type == QEvent::MouseButtonDblClick) {
        if (obj == ui->splitter) {
            const auto size = ui->splitter->size();
            ui->splitter->setSizes({size.height() / 2, size.height() / 2});
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::start_select_mode(QObject *context, const std::function<void(int)> &callback) {
    if (m_serverTab && m_serverTab->isVisible()) m_serverTab->click();
    select_mode = true;
    if (shortcut_select_cancel == nullptr) {
        shortcut_select_cancel = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        shortcut_select_cancel->setContext(Qt::WindowShortcut);
        connect(shortcut_select_cancel, &QShortcut::activated, this, [this] {
            if (select_mode) finish_select_mode(-1);
        });
    }
    shortcut_select_cancel->setEnabled(true);
    connectOnce(this, &MainWindow::profile_selected, context, callback);
    refresh_status();
}

void MainWindow::finish_select_mode(int profileId) {
    if (shortcut_select_cancel != nullptr) shortcut_select_cancel->setEnabled(false);
    emit profile_selected(profileId);
    select_mode = false;
    refresh_status();
}
