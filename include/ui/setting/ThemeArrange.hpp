#pragma once

#include "include/ui/setting/NoctwadeLook.hpp"
#include <QPixmap>
#include <functional>

class QWidget;
namespace Noctwade {
    enum class ArrangeResult { Cancel, ToStudio, Apply };
    using SaveCopy = std::function<bool(QWidget *, const Look &)>;
    QPixmap layoutPreview(const Look &draft, bool connected, QSize area);
    ArrangeResult arrangeWindow(QWidget *parent, Look &draft, bool connected, QSize target, const SaveCopy &saveCopy);
}
