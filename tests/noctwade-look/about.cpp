#include "NkrVersion.h"
#include "Origin.hpp"
#include "include/ui/app/dialog_about.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QThread>
#include <cstdio>

namespace Configs {
QString FindCoreRealPath() { return QCoreApplication::applicationFilePath(); }
}

int main(int argc, char **argv) {
    if (argc == 2 && QByteArray(argv[1]) == "--version") {
        std::puts("sing-box: test-box\nXray-core: test-xray\nGo: test-go");
        return 0;
    }
    QApplication app(argc, argv);
    QWidget settings;
    settings.setAttribute(Qt::WA_DontShowOnScreen);
    QLineEdit draft(&settings);
    draft.setText("unsaved");
    settings.show();
    DialogAbout dialog(&settings);
    dialog.setAttribute(Qt::WA_DontShowOnScreen);
    dialog.open();
    if (!dialog.isVisible() || dialog.windowModality() != Qt::WindowModal) return 5;
    const auto *core = dialog.findChild<QProcess *>();
    if (!core) return 1;
    QElapsedTimer timer;
    timer.start();
    while (core->state() != QProcess::NotRunning && timer.elapsed() < 4000) {
        app.processEvents();
        QThread::msleep(5);
    }
    QString text;
    bool icon = false;
    for (auto *label : dialog.findChildren<QLabel *>()) {
        text += label->text() + "\n";
        icon |= !label->pixmap().isNull();
    }
    if (!icon || !text.contains(QStringLiteral(NKR_VERSION)) || !text.contains("NoctWadePC") || !text.contains(QLatin1String(Origin::project)) ||
        !text.contains("Thank you") || !text.contains("Nekoray")) return 2;
    if (!text.contains("test-box") || !text.contains("test-xray") || !text.contains("test-go")) return 3;
    auto *support=dialog.findChild<QPushButton*>("supportNoctWade");
    auto *channel=dialog.findChild<QPushButton*>("noctChannel");
    auto *upstream=dialog.findChild<QPushButton*>("supportThrone");
    if (!support || support->isEnabled() || support->toolTip().contains("://")) return 7;
    if (!channel || channel->toolTip()!="https://t.me/NOCTWADE") return 8;
    if (!upstream || !upstream->toolTip().startsWith(QString::fromLatin1(Origin::repository)+"/")) return 9;
    dialog.reject();
    if (dialog.isVisible() || !settings.isVisible() || draft.text() != "unsaved") return 6;
    for (auto *button : dialog.findChildren<QPushButton *>()) {
        if (button->toolTip() == QLatin1String(Origin::repository)) return 0;
    }
    return 4;
}
