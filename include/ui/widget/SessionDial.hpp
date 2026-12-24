#pragma once
#include <QLabel>
#include "include/ui/setting/NoctwadeLook.hpp"

namespace Noctwade {
// Keep the full elapsed time in QLabel for accessibility and the existing session timer.
class SessionDial final : public QLabel {
public:
    explicit SessionDial(QWidget *parent=nullptr) : QLabel("00:00:00",parent) {}
    void configure(const Look &s,int size) {
        face=s.dial; pixels=size; ink=s.text; accent=s.accent; update();
    }
    static void draw(QPainter &p,QRect area,const QString &value,int face,int pixels,QColor ink,QColor accent,bool left=false);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    int face=Classic,pixels=32;
    QColor ink,accent;
};
}
