#include "Origin.hpp"
#include "include/ui/app/dialog_about.h"

#include <QDesktopServices>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "NkrVersion.h"
#include "include/global/CorePath.hpp"

DialogAbout::DialogAbout(QWidget *parent) : QDialog(parent) {
    setObjectName("noctAbout");
    setWindowTitle(tr("About NoctWadePC"));

    auto *icon = new QLabel(this);
    icon->setPixmap(QIcon(QStringLiteral(":/NoctWadePC/NoctWadePC.png")).pixmap(64));
    icon->setAlignment(Qt::AlignTop);

    auto *title = new QLabel(QStringLiteral("NoctWadePC"), this);
    auto titleFont = title->font();
    titleFont.setBold(true);
    if (titleFont.pointSizeF() > 0) {
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.5);
    } else {
        titleFont.setPixelSize(titleFont.pixelSize() * 3 / 2);
    }
    title->setFont(titleFont);

    const auto valueLabel = [this](const QString &text) {
        auto *label = new QLabel(text, this);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    };
    auto *singBoxVersion = valueLabel(QStringLiteral("…"));
    auto *xrayVersion = valueLabel(QStringLiteral("…"));
    auto *goVersion = valueLabel(QStringLiteral("…"));

    auto *versions = new QFormLayout;
    versions->addRow(tr("Version:"), valueLabel(QStringLiteral(NKR_VERSION)));
    versions->addRow(QStringLiteral("sing-box:"), singBoxVersion);
    versions->addRow(QStringLiteral("Xray-core:"), xrayVersion);
    versions->addRow(QStringLiteral("Qt:"), valueLabel(QString::fromLatin1(qVersion())));
    versions->addRow(QStringLiteral("Go:"), goVersion);

    auto *description = valueLabel(tr("Independent fork of %1 1.5.0 · GNU GPLv3").arg(QLatin1String(Origin::project)));
    auto *thanks = valueLabel(tr("Thank you to the %1 team for the project and to the Nekoray contributors for their work.")
                                  .arg(QLatin1String(Origin::project)));
    thanks->setWordWrap(true);
    thanks->setMinimumWidth(fontMetrics().averageCharWidth() * 48);

    auto *text = new QVBoxLayout;
    text->addWidget(title);
    text->addWidget(description);
    text->addSpacing(fontMetrics().height() / 2);
    text->addLayout(versions);
    text->addSpacing(fontMetrics().height() / 2);
    text->addWidget(thanks);

    auto *top = new QHBoxLayout;
    top->setSpacing(fontMetrics().height());
    top->addWidget(icon);
    top->addLayout(text, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24,22,24,20);
    layout->setSpacing(12);
    layout->addLayout(top);
    const auto link = [this](const QString &label, const QUrl &url) {
        auto *button = new QPushButton(label, this);
        button->setAutoDefault(false);
        button->setMinimumHeight(34);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(url.toString());
        connect(button, &QPushButton::clicked, this, [url] { QDesktopServices::openUrl(url); });
        return button;
    };
    const auto original = QString::fromLatin1(Origin::repository);
    auto *project = new QHBoxLayout;
    auto *support = new QPushButton(QStringLiteral("Поддержать NoctWadePC"), this);
    support->setObjectName("supportNoctWade");
    support->setToolTip(QStringLiteral("Ссылка для поддержки пока не добавлена"));
    support->setMinimumHeight(38);
    support->setEnabled(false);
    support->setStyleSheet("background:palette(highlight);color:palette(text);border:0;border-radius:8px;padding:0 12px;font-weight:600;");
    project->addWidget(support,1);
    auto *channel = link(QStringLiteral("Telegram"), QUrl(QStringLiteral("https://t.me/NOCTWADE")));
    channel->setObjectName("noctChannel");
    project->addWidget(channel);
    project->addWidget(link(QStringLiteral("GitHub"), QUrl(QStringLiteral("https://github.com/nockwade/NoctWadePC"))));
    layout->addLayout(project);
    auto *upstream = new QHBoxLayout;
    upstream->addWidget(new QLabel(QStringLiteral("Исходный проект"), this),1);
    upstream->addWidget(link(QString::fromLatin1(Origin::project) + QStringLiteral(" · GitHub"), QUrl(original)));
    auto *authors = link(QStringLiteral("Поддержать Throne"), QUrl(original + QStringLiteral("/blob/dev/.github/donate/Donate.md")));
    authors->setObjectName("supportThrone");
    upstream->addWidget(authors);
    layout->addLayout(upstream);
    layout->setSizeConstraint(QLayout::SetMinimumSize);

    // A core predating --version still prints its sing-box and Xray lines before failing for want of a GUI socket.
    auto *core = new QProcess(this);
    core->setStandardInputFile(QProcess::nullDevice());
    const auto showCoreVersions = [=, this](const QByteArray &output) {
        QHash<QString, QString> found;
        for (const auto &line : QString::fromUtf8(output).split(QLatin1Char('\n'))) {
            const auto colon = line.indexOf(QLatin1String(": "));
            if (colon > 0) found.insert(line.left(colon), line.mid(colon + 2).trimmed());
        }
        const auto unknown = tr("Unknown");
        singBoxVersion->setText(found.value(QStringLiteral("sing-box"), unknown));
        xrayVersion->setText(found.value(QStringLiteral("Xray-core"), unknown));
        goVersion->setText(found.value(QStringLiteral("Go"), unknown));
    };
    connect(core, &QProcess::finished, this, [=] { showCoreVersions(core->readAllStandardOutput()); });
    connect(core, &QProcess::errorOccurred, this, [=](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) showCoreVersions({});
    });
    QTimer::singleShot(3000, core, [core] { core->kill(); });
    core->start(Configs::FindCoreRealPath(), {QStringLiteral("--version")});
}
