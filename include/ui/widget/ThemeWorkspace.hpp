#pragma once

#include "include/ui/setting/NoctwadeLook.hpp"
#include <QFrame>
#include <functional>

class StartStopButton;
class ConnectionSwitch;
class SessionPanel;
class QLabel;
class QPushButton;

namespace Noctwade {
// Single responsive layout for the running window and the isolated design surface.
// The host supplies the browser, journal and readout contents, not their geometry.
class Workspace final : public QWidget {
public:
    enum Part { None = -20, Columns, Journal, Details, Clock, Modes, Browser, Backdrop, PowerButton = -1 };
    explicit Workspace(QWidget *parent, StartStopButton *power = nullptr,
                       ConnectionSwitch *tun = nullptr, ConnectionSwitch *proxy = nullptr);
    void setLook(const Look &look);
    const Look &look() const { return current; }
    void setEmpty(bool empty);
    void setPage(bool servers);
    void setJournal(bool visible);
    QRect box(int part) const;
    QRect floatingArea() const { return clockArea; }
    void resizePart(Look &out, int part, QPoint delta) const;
    void layoutPanels();
    std::function<void(int)> serverWidthChanged;

    QFrame *browser, *controls, *sideNav, *footerHost, *statusCard, *readout;
    QWidget *modeStrip;
    QLabel *time, *state;
    QPushButton *pickServer;
    StartStopButton *power;
    ConnectionSwitch *tun, *proxy;
    SessionPanel *scene;
private:
    void resizeEvent(QResizeEvent *) override;
    void updateClock(bool floating, int size);
    Look current;
    QRect clockArea;
    QWidget *wordmark;
    QWidget *columns, *journal, *details;
    bool serverPage = false, logOpen = true;
    bool emptySession = false;
    bool preview;
};
}
