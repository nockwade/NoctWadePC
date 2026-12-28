#pragma once

#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include "include/ui/setting/NoctwadeLook.hpp"

// The main window, editable preview and preset tiles use the same scene and coordinates.
class SessionPanel : public QWidget {
public:
    explicit SessionPanel(QWidget *parent, QWidget *button);
    void setPreviewPaused(bool pause);
    void setLook(const Noctwade::Look &look);
    QRect buttonRect() const;
    QRect layerRect(int index) const;
    static QPoint anchorFor(const QRect &area, const QSize &item, const QPoint &topLeft);
    QRect artArea() const;
    QPoint panOffset(QPoint pixels) const;
    QSize pictureSize() const;
    bool editable(int index) const;
    void showSelection(int index); // -2: none; -1: button; 0+: image layer
    void setEmbedded(bool embedded) { m_embedded = embedded; update(); }

protected:
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;

private:
    QRect place(const QSize &size, QPoint anchor) const;
    QSize layerSize(int index) const;
    void positionButton();
    void rebuildNight();
    void paintScenery(QPainter &p);
    void paintImages(QPainter &p);
    void paintEffect(QPainter &p, qreal seconds);
    Noctwade::Look m_look;
    QWidget *m_button;
    QPixmap m_night, m_art, m_backdrop;
    int m_selection = -2;
    bool m_embedded = false;
    qint64 m_pausedAt = -1, m_pausedDuration = 0;
    QTimer m_tick;
    QElapsedTimer m_clock;
};
