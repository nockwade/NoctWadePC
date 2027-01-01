#pragma once

#include "include/ui/setting/NoctwadeLook.hpp"
#include <QPixmap>
#include <QIcon>
#include <functional>

class QWidget;
namespace Noctwade {
    enum StudioSymbol { GridIcon, HistoryIcon, StarIcon, FolderIcon, ImportedIcon, DownloadIcon, UploadIcon, ExpandIcon, PauseIcon, PlayIcon, PanelIcon, ArrowIcon, CheckIcon, SearchIcon, UndoIcon, RedoIcon, MoreIcon };
    QIcon studioSymbol(StudioSymbol type, QColor ink);
    enum class ArrangeResult { Cancel, ToStudio, Apply };
    using SaveCopy = std::function<bool(QWidget *, const Look &)>;
    QPixmap layoutPreview(const Look &draft, bool connected, QSize area);
    ArrangeResult arrangeWindow(QWidget *parent, Look &draft, bool connected, QSize target, const SaveCopy &saveCopy);
}
