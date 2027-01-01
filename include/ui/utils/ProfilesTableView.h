#pragma once

#include <QTableView>
#include <QPainter>
#include <QElapsedTimer>
#include <QTimer>
#include <functional>

class ProfilesTableMotion;

class ProfilesTableView : public QTableView {
    Q_OBJECT
public:
    explicit ProfilesTableView(QWidget *parent = nullptr);
    ~ProfilesTableView() override;

    // Drops in source-model rows; target == row count means the unpinned end.
    std::function<void(int from, int target, bool below)> rowDropped;

    std::function<void(int)> testLatency, toggleFavorite;
    bool isChipPaint(const QPainter *p,const QRect &box) const { return m_dirtyLeft>=box.left() && m_dirtyRight<=box.right() && p->device()==viewport(); }
    bool pressingLatency(int profileId) const { return m_pressedLatencyId==profileId; }
    void updatePinnedIndicator();
    void setEmptyAction(QAction *action);

    void setModel(QAbstractItemModel *model) override;

    int firstVisibleRow();

    ProfilesTableMotion *motion() const { return m_motion; }

    // Rereads the table style and the Animations setting.
    void applyLook();

protected:
    bool viewportEvent(QEvent *event) override;
    bool event(QEvent *event) override;
    void updateGeometries() override;
    void paintEvent(QPaintEvent *event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    int m_dirtyLeft = 0, m_dirtyRight = 0;
    int m_pressedStar = -1;
    int m_pressedLatencyId = -1;
    class QToolButton *m_emptyAction = nullptr;
    QRect signalArea() const;
    void paintSignal(const QRect &area);
    QTimer m_signalTimer;
    QElapsedTimer m_signalClock;
    void ensureCurrentRowSelected();
    QPoint contextMenuViewportPos();
    void openMenuFromKeyboard();
    ProfilesTableMotion *m_motion = nullptr;
    class ProfilesTableVerticalHeader *m_verticalHeader = nullptr;
    class ProfilesTableFilterHeader *m_filterHeader = nullptr;
    class ProfilesFilterProxyModel *m_filterProxy = nullptr;
};
