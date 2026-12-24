#include "include/ui/widget/SessionDial.hpp"
#include "include/ui/utils/MotionPrefs.h"
#include <QVariantAnimation>
#include <QStackedWidget>
#include <QGridLayout>
#include <QPainterPath>
#include "include/ui/setting/ThemeStudio.hpp"
#include "include/ui/setting/ThemeArrange.hpp"
#include <QTimer>

#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/utils/NativeFileDialog.h"
#include "include/ui/widget/ElidingLabel.hpp"
#include "include/ui/widget/SessionPanel.hpp"
#include "include/ui/widget/StartStopButton.hpp"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPixmapCache>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>
#include <vector>

namespace {
    QString tx(const char *text) { return QCoreApplication::translate("ThemeStudio", text); }

    class PresetTile final : public QAbstractButton {
    public:
        PresetTile(const QString &id, Noctwade::Look look, QWidget *parent) : QAbstractButton(parent) {
            setText(id);
            setAccessibleName(id);
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            setFixedHeight(108);
            connect(&lift,&QVariantAnimation::valueChanged,this,[this](QVariant v){zoom=v.toReal();update();});
            lift.setEasingCurve(QEasingCurve::OutCubic);
            accent=look.accent;
            anchor=look.buttonPosition.y()/100.;
            // Render at the same aspect as a session, once. Never stretch a round button.
            const auto render=[&] {
                auto *power=new StartStopButton;
                SessionPanel scene(nullptr,power);
                scene.setPalette(NoctwadePalette(look));
                scene.resize(452,204);
                look.label=false;
                look.buttonSize=qBound(56,look.buttonSize*2/3,119);
                if (look.shape==Noctwade::Sun) look.buttonSize=144;
                look.buttonPosition.setY(qBound(23,look.buttonPosition.y(),81));
                scene.setEmbedded(true);
                scene.setLook(look);
                power->setLook(look,NoctwadePalette(look));
                power->setState(StartStopButton::State::Idle);
                power->setDim(1);
                return scene.grab().scaled(452,204,Qt::KeepAspectRatio,Qt::SmoothTransformation);
            };
            if(parent->objectName()=="builtinThemes") {
                const QString key=QStringLiteral("noctwade-tile:")+id;
                if(!QPixmapCache::find(key,&image)) { image=render();QPixmapCache::insert(key,image); }
            } else image=render();
        }
        QSize sizeHint() const override { return {155,108}; }
        QSize minimumSizeHint() const override { return {90,108}; }
    protected:
        void enterEvent(QEnterEvent *) override { animate(1.); }
        void leaveEvent(QEvent *) override { animate(0.); }
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const QRectF frame=QRectF(rect()).adjusted(2,2,-2,-2);
            QPainterPath edge;edge.addRoundedRect(frame,10,10);
            p.save();p.setClipPath(edge);p.fillRect(frame,palette().base());
            const QRect picture(2,2,width()-4,height()-34);
            p.save();p.setClipRect(picture,Qt::IntersectClip);
            const auto extent=image.size().scaled(picture.size(),Qt::KeepAspectRatioByExpanding)*(1.+zoom*.045);
            QRect destination({},extent);destination.moveCenter(picture.center());
            // Anchor the crop to the scene when the studio is very wide.
            if(destination.height()>picture.height()+8)
                destination.moveTop(picture.top()-qRound((destination.height()-picture.height())*anchor));
            p.drawPixmap(destination,image);p.restore();
            if(isChecked()) {
                auto tint=accent;tint.setAlpha(25);p.fillRect(0,height()-32,width(),32,tint);
                p.setPen(Qt::NoPen);p.setBrush(accent);p.drawEllipse(QPoint(width()-18,18),10,10);
                p.setPen(QPen(accent.lightness()>132?QColor("#121820"):QColor(Qt::white),1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{-4.,0.},{-1.,3.},{4.,-3.}}.translated(width()-18,18));
            }
            p.restore();
            auto f=font();f.setPixelSize(13);f.setBold(true);p.setFont(f);p.setPen(palette().text().color());
            p.drawText(rect().adjusted(7,height()-32,-7,-2),Qt::AlignCenter,p.fontMetrics().elidedText(text(),Qt::ElideRight,width()-14));
            auto border=isChecked()?accent:palette().text().color();
            border.setAlpha(isChecked() ? 235 : underMouse() || hasFocus() ? 143 : 34);
            p.setBrush(Qt::NoBrush);p.setPen(QPen(border,isChecked()?2:1));p.drawPath(edge);
        }
    private:
        void animate(double target) {
            lift.stop(); lift.setStartValue(zoom); lift.setEndValue(target);
            lift.setDuration(MotionPrefs::enabled()?200:0); lift.start();
        }
        QVariantAnimation lift;
        qreal zoom=0,anchor=.5;
        QPixmap image;
        QColor accent;
    };

    class LayoutPreview final : public QAbstractButton {
    public:
        explicit LayoutPreview(QWidget *parent) : QAbstractButton(parent) {
            setAccessibleName(tx("Edit window"));
            setToolTip(tx("Edit window")+"  Ctrl+Shift+E");
            setCursor(Qt::PointingHandCursor);
            setMinimumHeight(100);
            setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        }
        void setImage(QPixmap image) { snapshot=std::move(image); update(); }
    private:
        QPixmap snapshot;
        void paintEvent(QPaintEvent *) override {
            if (snapshot.isNull()) return;
            QPainter p(this);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto extent=snapshot.size().scaled(size()-QSize(4,4),Qt::KeepAspectRatio);
            QRect frame({},extent); frame.moveCenter(rect().center());
            p.drawPixmap(frame,snapshot);
            if (underMouse() || hasFocus()) {
                p.setPen(palette().link().color());
                p.drawRect(frame.adjusted(-1,-1,0,0));
            }
        }
    };

    class DragPreview final : public SessionPanel {
    public:
        DragPreview(QWidget *parent, StartStopButton *button) : SessionPanel(parent, button) {
            button->setAttribute(Qt::WA_TransparentForMouseEvents);
            button->setFocusPolicy(Qt::NoFocus);
            setFocusPolicy(Qt::StrongFocus);
            setAcceptDrops(true);
            setAccessibleName(tx("Position preview"));
            setMouseTracking(true);
        }
        int count = 0;
        int selection = -2;
        std::function<void(int)> select;
        std::function<void(int,QPoint)> moveItem;
        std::function<void(int,int)> scaleItem;
        std::function<void(const QString &)> dropFile;
        std::function<void()> endGesture;
    protected:
        void enterEvent(QEnterEvent *) override { showSelection(selection); }
        void leaveEvent(QEvent *) override { if(moving==-2) showSelection(-2); }
        void mousePressEvent(QMouseEvent *e) override {
            if (e->button() != Qt::LeftButton || !select) return;
            const auto pt = e->position().toPoint();
            resizing = isHandle(pt);
            moving = resizing ? selection : at(pt);
            if (moving == -2) return;
            if (endGesture) endGesture();
            start = pt;
            original = geometryOf(moving);
            offset = pt - original.topLeft();
            select(moving);
            setCursor(resizing ? Qt::SizeFDiagCursor : Qt::ClosedHandCursor);
        }
        void mouseMoveEvent(QMouseEvent *e) override {
            const auto pt = e->position().toPoint();
            if (moving == -2 || !(e->buttons() & Qt::LeftButton)) {
                setCursor(isHandle(pt) ? Qt::SizeFDiagCursor : at(pt)!=-2 ? Qt::OpenHandCursor : Qt::ArrowCursor);
                return;
            }
            if (resizing && scaleItem) {
                const int dx = (pt.x()-start.x()) * (start.x()<original.center().x() ? -1 : 1);
                const int dy = (pt.y()-start.y()) * (start.y()<original.center().y() ? -1 : 1);
                const int delta = std::abs(dx) > std::abs(dy) ? dx : dy;
                const int value = moving == -1 ? delta : qRound(100.*delta/qMax(1,qMin(artArea().height(),artArea().width())));
                scaleItem(moving,value-applied);
                applied = value;
            } else if (moveItem) {
                moveItem(moving,anchorFor(artArea(),geometryOf(moving).size(),pt-offset));
            }
        }
        void mouseReleaseEvent(QMouseEvent *e) override {
            if (e->button() != Qt::LeftButton) return;
            moving = -2;
            applied = 0;
            if (endGesture) endGesture();
            setCursor(Qt::OpenHandCursor);
        }
        void wheelEvent(QWheelEvent *e) override {
            if (selection == -2 || !editable(selection) || !scaleItem) { e->ignore(); return; }
            scaleItem(selection, e->angleDelta().y()>0 ? 2 : -2);
            e->accept();
        }
        void keyPressEvent(QKeyEvent *e) override {
            if (selection != -2 && editable(selection) && moveItem) {
                QPoint delta;
                if (e->key()==Qt::Key_Left) delta.setX(-1);
                if (e->key()==Qt::Key_Right) delta.setX(1);
                if (e->key()==Qt::Key_Up) delta.setY(-1);
                if (e->key()==Qt::Key_Down) delta.setY(1);
                if (!delta.isNull()) {
                    const auto box = geometryOf(selection);
                    const auto next = anchorFor(artArea(),box.size(),box.topLeft())+delta*(e->modifiers()&Qt::ShiftModifier ? 5 : 1);
                    moveItem(selection,{qBound(0,next.x(),100),qBound(0,next.y(),100)});
                    return;
                }
            }
            SessionPanel::keyPressEvent(e);
        }
        void dragEnterEvent(QDragEnterEvent *e) override {
            const auto urls = e->mimeData()->urls();
            if (urls.size()==1 && urls.first().isLocalFile()) { e->setDropAction(Qt::CopyAction); e->accept(); }
        }
        void dropEvent(QDropEvent *e) override {
            const auto url = e->mimeData()->urls().value(0);
            if (dropFile && url.isLocalFile()) { e->setDropAction(Qt::CopyAction); e->accept(); dropFile(url.toLocalFile()); }
        }
    private:
        QRect geometryOf(int item) const { return item == -1 ? buttonRect() : layerRect(item); }
        bool isHandle(const QPoint &pt) const {
            if (selection == -2 || selection>=count || !editable(selection)) return false;
            const auto box = geometryOf(selection).adjusted(-3,-3,3,3);
            return (qAbs(pt.x()-box.left())<=6 || qAbs(pt.x()-box.right())<=6) &&
                   (qAbs(pt.y()-box.top())<=6 || qAbs(pt.y()-box.bottom())<=6);
        }
        int at(const QPoint &pt) const {
            if (selection >= 0 && selection < count && editable(selection) && layerRect(selection).contains(pt)) return selection;
            if (buttonRect().contains(pt)) return -1;
            for (int i=count-1; i>=0; --i) if (editable(i) && layerRect(i).contains(pt)) return i;
            return -2;
        }
        QPoint offset, start;
        QRect original;
        int moving = -2, applied = 0;
        bool resizing = false;
    };
    ElidingLabel *lineLabel(const QString &text, QWidget *parent) {
        auto *label = new ElidingLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        return label;
    }

    QString imageFilter() { return tx("Images (*.png *.jpg *.jpeg)"); }
    QString themeFilter() { return tx("Noctwade themes (*.nwtheme)"); }
}

ThemeStudio::ThemeStudio(const Noctwade::Look &look, QWidget *parent) : QDialog(parent), draft(look) {}

int ThemeStudio::edit(bool layoutFirst) {
    using namespace Noctwade;
    QObject connections; // Disconnect stack-capturing slots once the modal editor closes.
    setObjectName("themeStudio");
    setWindowTitle(tx("Theme Studio"));
    const auto available = screen()->availableGeometry().size()-QSize(26,64);
    resize(QSize(1090,785).boundedTo(available));
    const auto accent = palette().link().color();
    setStyleSheet(QStringLiteral(R"(
        #studioHeader { font-size: 22px; font-weight: 600; }
        #themeStudio QPushButton {border-radius:6px;}
        #themeStudio QPushButton:disabled {color:%2; border-color:%3;}
        #studioShelf {background:%4;border-radius:8px;}
        #studioShelf QPushButton:checked {background:%5; color:%1; font-weight:600;}
        #studioTabs QTabBar::tab:hover {color:%1;}
        #studioTabs QSlider::handle:horizontal:hover {border:1px solid %4;}
        #studioTabs QSlider::groove:horizontal {border-radius:2px;}
        #studioTabs QTabBar {font-size:12px;}
        #studioTabs QLineEdit, #studioTabs QSpinBox, #studioTabs QComboBox {padding: 5px 8px;}
        #studioTabs QAbstractSpinBox QLineEdit {padding:0px;}
        #studioTabs QPushButton:hover {border-color:%1;}
        #studioTabs QCheckBox::indicator {width:15px;height:15px;}
        #studioTabs QToolButton:checked {background:%5;}
        #studioTabs QScrollArea {background:transparent;}
        #studioTabs QTabBar::tab:selected {font-weight:600;}
        #studioTabs QSlider::handle:horizontal:disabled {background:%2;}
        #studioShelf QPushButton { padding: 6px 12px; border-radius: 6px; border: 1px solid transparent; }
        #studioShelf QPushButton:checked, #studioTabs QToolButton:checked { color:%1; background:%5; border:1px solid %1; }
        #studioShelf QPushButton:hover { border:1px solid %1; }
        #studioTabs QToolButton { border-radius:6px; border:1px solid %3; }
        #studioTabs QLineEdit, #studioTabs QComboBox, #studioTabs QSpinBox, #studioTabs QPushButton { border-radius:6px; }
        #studioTabs QScrollArea > QWidget > QWidget { background:transparent; }
        #studioTabs QCheckBox::indicator:unchecked { border: 1px solid %2; border-radius:3px; }
        #studioTabs QCheckBox::indicator:unchecked:hover { border-color:%1; }
        #studioNote { color: %2; }
        #studioHint { color: %2; font-size: 12px; }
        #studioTabs::pane { border: 0; }
        #studioTabs QTabBar::tab { padding: 7px 6px; color:%2; border:0; border-bottom:2px solid transparent; }
        #studioTabs QTabBar::tab:selected { border-bottom-color:%1; color:%1; }
        #studioTabs QScrollArea { border: none; }
        #studioTabs QComboBox, #studioTabs QSpinBox { min-height: 24px; }
        #studioTabs QSlider::groove:horizontal { height: 4px; background: %3; }
        #studioTabs QSlider::sub-page:horizontal { background: %1; }
        #studioTabs QSlider::handle:horizontal { width: 14px; border-radius:7px; margin: -5px 0; background: %1; }
        #studioTabs QToolButton { padding: 2px; }
        #studioTabs QToolButton:hover { border: 1px solid %1; }
        #studioPreview { background: transparent; }
    )").arg(accent.name(),palette().placeholderText().color().name(),palette().mid().color().name(),palette().base().color().name(),palette().highlight().color().name()));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(17,14,17,14);
    root->setSpacing(12);
    auto *top = new QHBoxLayout;
    root->addLayout(top);
    auto *header = new QLabel(tx("Theme Studio"),this);
    header->setObjectName("studioHeader");
    top->addWidget(header);
    top->addStretch(1);
    auto *undo = new QPushButton(QStringLiteral("↶"),this);
    auto *redo = new QPushButton(QStringLiteral("↷"),this);
    auto *restore = new QPushButton(tx("Reset"),this);
    auto *library = new QPushButton(tx("My themes"),this);
    auto *importButton = new QPushButton(tx("Import…"),this);
    auto *share = new QPushButton(tx("Export…"),this);
    for (auto *b : {undo,redo}) {
        b->setFixedSize(33,30);
        b->setStyleSheet(QStringLiteral("font-size: 19px; padding: 1px;"));
    }
    undo->setToolTip(tx("Undo")+"  Ctrl+Z"); redo->setToolTip(tx("Redo")+"  Ctrl+Y");
    undo->setAccessibleName(tx("Undo")); redo->setAccessibleName(tx("Redo"));
    undo->setShortcut(QKeySequence::Undo); redo->setShortcut(QKeySequence::Redo);
    for (auto *b : {undo,redo,restore,importButton,share}) top->addWidget(b);
    auto *shelfBar=new QFrame(this);shelfBar->setObjectName("studioShelf");
    auto *switcher=new QHBoxLayout(shelfBar);switcher->setContentsMargins(5,4,5,4);
    auto *builtIns=new QPushButton(tx("Presets"));
    for(auto *b:{builtIns,library}) { b->setCheckable(true);b->setCursor(Qt::PointingHandCursor);switcher->addWidget(b); }
    builtIns->setChecked(true);
    auto *create=new QPushButton(tx("+ New theme"));
    auto *saveCopy=new QPushButton(tx("Save to My themes"));
    auto *erase=new QPushButton(tx("Delete"));
    switcher->addStretch(1);switcher->addWidget(erase);switcher->addWidget(create);switcher->addWidget(saveCopy);
    erase->hide();
    saveCopy->setStyleSheet(QStringLiteral("#studioShelf QPushButton { color:%1; font-weight:bold; border:1px solid %1; }").arg(accent.name()));
    root->addWidget(shelfBar);
    auto *shelves=new QStackedWidget(this); shelves->setFixedHeight(110);root->addWidget(shelves);
    auto *stock=new QWidget;stock->setObjectName("builtinThemes"); shelves->addWidget(stock);
    auto *gallery = new QHBoxLayout(stock);gallery->setContentsMargins(0,0,0,0);gallery->setSpacing(10);
    QList<PresetTile *> tiles;
    for (const auto &id : presets()) {
        auto *tile = new PresetTile(id,preset(id),stock);
        gallery->addWidget(tile,1);
        tiles << tile;
    }
    auto *personal=new QWidget; shelves->addWidget(personal);
    auto *copies=new QHBoxLayout(personal);copies->setContentsMargins(0,0,0,0);copies->setSpacing(10);
    auto *prevPage=new QPushButton(QStringLiteral("‹")),*nextPage=new QPushButton(QStringLiteral("›"));
    for(auto *b:{prevPage,nextPage}) b->setFixedSize(32,44);
    auto *cards=new QHBoxLayout;
    copies->addWidget(prevPage);copies->addLayout(cards,1);copies->addWidget(nextPage);
    QString selectedFile;
    int shelfPage=0;
    QList<PresetTile *> userTiles;
    auto *content = new QHBoxLayout;
    content->setSpacing(18);
    root->addLayout(content,1);
    auto *tabs = new QTabWidget(this);
    tabs->setObjectName("studioTabs");
    tabs->setMinimumWidth(325);
    content->addWidget(tabs,43);
    auto *previewColumn = new QVBoxLayout;
    content->addLayout(previewColumn,57);
    auto *demoHead = new QHBoxLayout;
    auto *previewLabel = lineLabel({},this);
    previewLabel->setStyleSheet(QStringLiteral("font-size:15px;font-weight:600;"));
    previewLabel->setProperty("colorRole","tag");
    auto *demoState = new QCheckBox(tx("Connected"),this);
    demoHead->addWidget(previewLabel,1);
    demoHead->addWidget(demoState);
    auto *arrange=new QPushButton(tx("Edit window"),this);
    arrange->setCursor(Qt::PointingHandCursor);
    arrange->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E));
    arrange->setToolTip(tx("Move and resize the main screen without connecting")+"  Ctrl+Shift+E");
    arrange->setStyleSheet(QStringLiteral("QPushButton { color:%1; border:1px solid %1; font-weight:bold; padding: 6px 12px; } QPushButton:hover { background:%2; }").arg(accent.name(),palette().highlight().color().name()));
    demoHead->addWidget(arrange);
    previewColumn->addLayout(demoHead);
    auto *preview = new QFrame(this);
    preview->setObjectName("studioPreview");
    preview->setMinimumWidth(280);
    previewColumn->addWidget(preview,1);
    auto *demo = new QVBoxLayout(preview);
    auto *brand = new QHBoxLayout;
    auto *heading = lineLabel({},preview);
    auto *tag = lineLabel({},preview);
    brand->addWidget(heading,1);
    brand->addWidget(tag,1);
    tag->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    demo->addLayout(brand);
    auto *snapshot=new LayoutPreview(preview);
    demo->addWidget(snapshot,1);
    auto *screenSize=new QComboBox(preview);
    screenSize->setAccessibleName(tx("Window size"));
    screenSize->addItem(tx("Current window"));
    screenSize->addItem(tx("Compact"),QSize(712,472));
    screenSize->addItem(tx("Standard"),QSize(1040,680));
    screenSize->addItem(tx("Wide"),QSize(1390,622));
    demo->addWidget(screenSize,0,Qt::AlignHCenter);
    auto *connection = new QVBoxLayout;
    demo->addLayout(connection);
    const auto targetSize=[&] {
        if (screenSize->currentIndex()>0) return screenSize->currentData().toSize();
        auto *source=parentWidget() ? parentWidget()->window()->findChild<QWidget *>("nwWorkspace") : nullptr;
        return source ? source->size() : QSize(1040,680);
    };
    QTimer capture;
    capture.setSingleShot(true);
    capture.setInterval(40);
    connect(&capture,&QTimer::timeout,&connections,[&] {
        if (snapshot->isVisible()) snapshot->setImage(layoutPreview(draft,demoState->isChecked(),targetSize()));
    });
    connect(screenSize,&QComboBox::currentIndexChanged,&connections,[&] { capture.start(); });
    connect(snapshot,&QAbstractButton::clicked,arrange,&QPushButton::click);
    auto *demoStatus = lineLabel({},preview);
    demoStatus->setAlignment(Qt::AlignCenter);
    demoStatus->setFixedHeight(19);
    auto *dialView=new SessionDial(preview);
    dialView->setAlignment(Qt::AlignCenter);
    connection->setSpacing(2);
    connection->addWidget(demoStatus);
    connection->addWidget(dialView);
    auto *demoButton = new StartStopButton(preview);
    demoButton->setState(StartStopButton::State::Idle);
    auto *canvas = new DragPreview(preview,demoButton);
    canvas->setObjectName("studioCanvas");
    connection->addWidget(canvas,1);
    const auto dragTip = tx("Drag to move. Resize with a corner or the mouse wheel. Drop an image or .nwtheme here.");
    auto *hint = new QLabel(dragTip,this);
    hint->setWordWrap(true);
    hint->setObjectName("studioHint");
    hint->setMinimumHeight(hint->fontMetrics().lineSpacing()*2);
    previewColumn->addWidget(hint);
    auto *bottom = new QHBoxLayout;

    auto *note = lineLabel({},this);
    note->setObjectName("studioNote");

    bottom->addWidget(note,1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,this);
    buttons->button(QDialogButtonBox::Save)->setText(tx("Save and apply"));
    auto *apply = buttons->button(QDialogButtonBox::Save);
    apply->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; padding: 8px 18px; font-weight: bold; } QPushButton:hover { background: %3; }")
        .arg(accent.name(),qGray(accent.rgb())>144 ? QStringLiteral("#091210") : QStringLiteral("#ffffff"),accent.darker(110).name()));
    bottom->addWidget(buttons);
    root->addLayout(bottom);

    QList<Look> history{draft};
    int cursor = 0;
    QElapsedTimer lastChange;
    const QObject *lastField = nullptr;
    const auto refresh = [&] {
        const auto pal = NoctwadePalette(draft);
        undo->setEnabled(cursor>0);
        redo->setEnabled(cursor+1<history.size());
        for (auto *button : tiles) button->setChecked(button->text()==draft.base);
        previewLabel->setText(draft.name);
        preview->setPalette(pal);
        const auto font = QFont(NoctwadeFontFamily(draft.font));
        demoButton->setFont(font);
        demoButton->setPalette(pal);
        auto titleFont = font; titleFont.setPixelSize(18); titleFont.setBold(true);
        heading->setFont(titleFont);
        heading->setText(draft.title);
        tag->setText(draft.caption);
        tag->setVisible(!tag->text().isEmpty());
        tag->setFont(font);
        const auto bg = pal.base().color().name();
        const bool layoutMode = tabs->currentIndex()==2;
        snapshot->setVisible(layoutMode);
        screenSize->setVisible(layoutMode);
        demoStatus->setVisible(!layoutMode);
        dialView->setVisible(!layoutMode);
        dialView->configure(draft,qMin(46,draft.clockSize));
        dialView->setFixedHeight(qMin(46,draft.clockSize)*6/5);
        if(!demoState->isChecked()) dialView->setText("00:00:00");
        canvas->setVisible(!layoutMode);
        if (layoutMode) {
            if (!capture.isActive()) capture.start();
            hint->setText(tx("Choose a window size to check the layout. Click the preview to edit it."));
        } else hint->setText(dragTip);
        const auto css=QStringLiteral("#studioPreview {background:%1; border:1px solid %3; border-radius:8px;} QLabel {color:%2;}")
                .arg(bg,pal.text().color().name(),pal.mid().color().name());
        if (preview->styleSheet()!=css) preview->setStyleSheet(css);
        demo->setContentsMargins(draft.padding,draft.padding/2,draft.padding,draft.padding/2);
        if (connection->indexOf(canvas)!=(draft.statusBelow ? 0 : 2)) {
            connection->removeWidget(canvas);connection->insertWidget(draft.statusBelow ? 0 : 2,canvas,1);
        }
        demoStatus->setText(demoState->isChecked() ? QStringLiteral("●  ")+tx("CONNECTED") : QStringLiteral("○  ")+tx("DISCONNECTED"));
        const auto statusStyle = QStringLiteral("color: %1; font-weight: bold;").arg(pal.link().color().name());
        if (demoStatus->styleSheet()!=statusStyle) demoStatus->setStyleSheet(statusStyle);
        demoStatus->setFont(font);
        demoButton->setState(demoState->isChecked() ? StartStopButton::State::Running : StartStopButton::State::Idle);
        demoButton->setLook(draft,pal);
        canvas->count = int(draft.layers.size());
        canvas->setLook(draft);
        canvas->showSelection(canvas->underMouse() ? canvas->selection : -2);
    };
    // Coalesce a slider drag or a typing burst. QImage and QByteArray stay shared between snapshots.
    const auto changed = [&](const QObject *field=nullptr) {
        note->clear();
        while (history.size()>cursor+1) history.removeLast();
        if (field && field==lastField && lastChange.isValid() && lastChange.elapsed()<700 && cursor>0) history[cursor]=draft;
        else {
            history.append(draft);
            if (history.size()>32) history.removeFirst();
            cursor = int(history.size()-1);
        }
        lastField = field;
        lastChange.start();
        refresh();
    };
    std::vector<std::function<void()>> fields;
    const auto page = [&](const QString &title) {
        auto *area = new QScrollArea(tabs);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        auto *inner = new QWidget(area);
        auto *form = new QFormLayout(inner);
        form->setContentsMargins(4,13,8,12);
        form->setVerticalSpacing(9);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setLabelAlignment(Qt::AlignLeft);
        area->setWidget(inner);
        tabs->addTab(area, title);
        return form;
    };
    const auto edit = [&](QFormLayout *f, const QString &label, QString Look::*member, int max, const QString &placeholder = {}) {
        auto *w = new QLineEdit;
        w->setMaxLength(max);
        w->setPlaceholderText(placeholder);
        f->addRow(label, w);
        fields.push_back([this,w,member] { const QSignalBlocker block(w); w->setText(draft.*member); });
        connect(w, &QLineEdit::textEdited, &connections, [this,w,member,changed](const QString &text) { draft.*member = text; changed(w); });
    };
    const auto choice = [&](QFormLayout *f, const QString &label, int Look::*member, const QStringList &names) {
        auto *w = new QComboBox;
        w->addItems(names);
        f->addRow(label,w);
        fields.push_back([this,w,member] { const QSignalBlocker block(w); w->setCurrentIndex(draft.*member); });
        connect(w, &QComboBox::currentIndexChanged, &connections, [this,member,changed](int value) { draft.*member = value; changed(); });
        return w;
    };
    const auto toggle = [&](QFormLayout *f, const QString &label, bool Look::*member) {
        auto *w = new QCheckBox(label);
        f->addRow(w);
        fields.push_back([this,w,member] { const QSignalBlocker block(w); w->setChecked(draft.*member); });
        connect(w, &QCheckBox::toggled, &connections, [this,member,changed](bool value) { draft.*member = value; changed(); });
        return w;
    };
    const auto spin = [&](QFormLayout *f, const QString &label, int min, int max, const QString &unit) {
        auto *w = new QSpinBox;
        w->setRange(min,max);
        w->setSuffix(unit);
        w->setKeyboardTracking(false);
        auto *row = new QHBoxLayout;
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setAccessibleName(label);
        slider->setRange(min,max);
        w->setAccessibleName(label);
        w->setMinimumWidth(75);
        row->addWidget(slider,1);
        row->addWidget(w);
        w->setProperty("formRow",f->rowCount());
        f->addRow(label,row);
        connect(slider,&QSlider::valueChanged,w,&QSpinBox::setValue);
        connect(w,&QSpinBox::valueChanged,slider,&QSlider::setValue);
        w->setProperty("slider", QVariant::fromValue(slider));
        return w;
    };
    const auto syncSlider = [](QSpinBox *w) {
        auto *slider = w->property("slider").value<QSlider *>();
        const QSignalBlocker block(slider);
        slider->setEnabled(w->isEnabled());
        slider->setValue(w->value());
    };
    const auto number = [&](QFormLayout *f, const QString &label, int Look::*member, int min, int max, const QString &unit) {
        auto *w = spin(f, label, min, max, unit);
        fields.push_back([this,w,member,syncSlider] { const QSignalBlocker block(w); w->setValue(draft.*member); syncSlider(w); });
        connect(w, &QSpinBox::valueChanged, &connections, [this,w,member,changed](int value) { draft.*member = value; changed(w); });
        return w;
    };
    const auto color = [&](QFormLayout *f, const QString &label, QColor Look::*member) {
        auto *w = new QPushButton;
        f->addRow(label,w);
        const auto swatch = [this,w,member] {
            QPixmap image(24,16);
            image.fill(draft.*member);
            w->setIcon(QIcon(image));
            w->setText((draft.*member).name().toUpper());
        };
        fields.push_back(swatch);
        connect(w, &QPushButton::clicked, &connections, [this,member,label,swatch,changed] {
            const auto c = QColorDialog::getColor(draft.*member, this, label);
            if (c.isValid()) { draft.*member = c; swatch(); changed(); }
        });
    };
    auto *style = page(tx("Style"));
    edit(style,tx("Theme name"),&Look::name,48);
    auto *swatches = new QHBoxLayout;
    for (const auto *hex : {"#c4f979","#6af3b8","#77e4ff","#899eff","#cfa8ff","#ff86ae","#ff976c","#ffd075","#a73b28"}) {
        auto *button = new QPushButton;
        button->setFixedSize(22,22);
        button->setToolTip(hex);
        button->setAccessibleName(hex);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(QStringLiteral("background: %1; border: 0; border-radius:11px; padding: 0;").arg(QLatin1String(hex)));
        connect(button,&QPushButton::clicked,&connections,[&,hex] {
            draft.accent=QColor(hex);
            for (const auto &field : fields) field();
            changed();
        });
        swatches->addWidget(button);
    }
    swatches->setSpacing(5);swatches->addStretch(1);
    style->addRow(tx("Quick accent"),swatches);
    color(style,tx("Window"),&Look::window);
    color(style,tx("Panels"),&Look::surface);
    color(style,tx("Accent"),&Look::accent);
    color(style,tx("Text"),&Look::text);
    color(style,tx("Secondary text"),&Look::muted);
    choice(style,tx("Typeface"),&Look::font,{tx("Sans serif"),tx("Monospace"),tx("Serif")});
    number(style,tx("Corner radius"),&Look::radius,0,16," px");

    auto *bg = page(tx("Background"));
    auto *sceneChoice = choice(bg,tx("Scene"),&Look::scene,{tx("Moonlit mountains"),tx("Solid color"),tx("Grid"),tx("Dot-matrix world map"),tx("CRT scanlines"),tx("Custom image"),tx("Violet orbit"),tx("Ink mountains"),tx("Sunset city"),tx("Northern lights")});
    toggle(bg,tx("Darken edges"),&Look::vignette);
    toggle(bg,tx("Decorative frame"),&Look::frameArt);
    auto *bgActions = new QHBoxLayout;
    auto *bgFile = new QPushButton(tx("Choose image…"));
    auto *bgClear = new QPushButton(tx("Remove"));
    bgActions->addWidget(bgFile); bgActions->addWidget(bgClear);
    bg->addRow(bgActions);
    auto *fit = choice(bg,tx("Image fit"),&Look::fit,{tx("Fill and crop"),tx("Fit inside"),tx("Stretch")});
    number(bg,tx("Background opacity"),&Look::sceneOpacity,0,100,"%");
    auto *zoom = number(bg,tx("Zoom"),&Look::zoom,100,240,"%");
    auto *fx = spin(bg,tx("Focus X"),0,100,"%");
    auto *fy = spin(bg,tx("Focus Y"),0,100,"%");
    fields.push_back([&] {
        const QSignalBlocker x(fx),y(fy);
        fx->setValue(draft.focus.x()); fy->setValue(draft.focus.y()); syncSlider(fx); syncSlider(fy);
    });
    connect(fx,&QSpinBox::valueChanged,&connections,[&](int v) {draft.focus.setX(v); changed(fx);});
    connect(fy,&QSpinBox::valueChanged,&connections,[&](int v) {draft.focus.setY(v); changed(fy);});
    auto *effect = choice(bg,tx("Effect"),&Look::effect,{tx("No effect"),tx("Stardust"),tx("Snow"),tx("Rain"),tx("Scanlines"),tx("Shooting stars")});
    auto *intensity = number(bg,tx("Intensity"),&Look::intensity,0,100,"%");
    const auto chooseArt = [this](Art &art, QString *name = nullptr) {
        const auto path = NativeFileDialog::getOpenFileName(this, tx("Choose an image"), QDir::homePath(), imageFilter());
        if (path.isEmpty()) return false;
        if (readArtFile(path, art)) {
            if (name) *name = QFileInfo(path).completeBaseName().left(48);
            return true;
        }
        QMessageBox::warning(this, tx("Image not loaded"), tx("Use a PNG or JPEG up to 2 MB, 4096 px per side and 8 megapixels."));
        return false;
    };

    auto *layout = page(tx("Layout"));
    auto *terminal = toggle(layout,tx("Terminal sidebar and bottom journal"),&Look::sidebar);
    auto *swap = toggle(layout,tx("Swap servers and connection panels"),&Look::swap);
    auto *below=toggle(layout,tx("Status below the button"),&Look::statusBelow);
    auto *floating=toggle(layout,tx("Clock on the scene"),&Look::clockOverArt);
    toggle(layout,tx("Switches above the scene"),&Look::modesAbove);
    toggle(layout,tx("Swap switches"),&Look::flipModes);

    number(layout,tx("Switch height"),&Look::modeHeight,MinModes,MaxModes," px");
    auto *navWidth=number(layout,tx("Menu width"),&Look::navWidth,MinNav,MaxNav," px");
    auto *infoWidth=number(layout,tx("Status column"),&Look::infoWidth,MinInfo,MaxInfo,"%");
    auto *logHeight=number(layout,tx("Journal height"),&Look::logHeight,MinLog,MaxLog," px");
    auto *split = number(layout,tx("Server panel width"),&Look::split,MinSplit,MaxSplit,"%");
    number(layout,tx("Panel padding"),&Look::padding,8,24," px");
    edit(layout,tx("Header title"),&Look::title,38);
    edit(layout,tx("Header tagline"),&Look::caption,90);
    edit(layout,tx("Server panel title"),&Look::servers,24,tx("Servers"));

    const auto availableOptions = [&] {
        const bool picture = draft.scene==Image || draft.scene>=Orbit;
        fit->setEnabled(picture);
        for (auto *w : {zoom,fx,fy}) { w->setEnabled(picture); syncSlider(w); }
        intensity->setEnabled(draft.effect!=NoEffect); syncSlider(intensity);
        layout->setRowVisible(swap,!draft.sidebar);
        layout->setRowVisible(floating,!draft.sidebar);
        below->setEnabled(draft.sidebar || !draft.clockOverArt);
        for (auto *w : {navWidth,logHeight,infoWidth,split})
            layout->setRowVisible(w->property("formRow").toInt(),(w==split)!=draft.sidebar);
        split->setEnabled(!draft.sidebar); syncSlider(split);
    };
    fields.push_back(availableOptions);
    connect(floating,&QCheckBox::toggled,&connections,availableOptions);
    connect(terminal,&QCheckBox::toggled,&connections,availableOptions);
    for (auto *box : {sceneChoice,effect}) connect(box,&QComboBox::currentIndexChanged,&connections,availableOptions);
    auto *power = page(tx("Button"));
    choice(power,tx("Shape"),&Look::shape,{tx("Square"),tx("Soft square"),tx("Circle"),tx("Terminal command"),tx("Moon"),tx("Capsule"),tx("Hexagon"),tx("Sun")});
    const auto picker=[&](QFormLayout *form,int Look::*member,const QStringList &names,int columns,bool clocks) {
        auto *grid=new QGridLayout;grid->setSpacing(6);form->addRow(grid);
        for(int i=0;i<names.size();++i) {
            auto *tile=new QToolButton;tile->setText(names[i]);tile->setAccessibleName(names[i]);tile->setToolTip(names[i]);
            tile->setCheckable(true);tile->setCursor(Qt::PointingHandCursor);
            tile->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            tile->setToolButtonStyle(clocks ? Qt::ToolButtonTextUnderIcon : Qt::ToolButtonIconOnly);
            tile->setFixedHeight(clocks?70:40);
            const QSize extent=clocks ? QSize(114,32) : QSize(32,32);
            tile->setIconSize(extent); grid->addWidget(tile,i/columns,i%columns);
            const auto render=[=,this]{
                QPixmap image(extent*2);image.fill(Qt::transparent);image.setDevicePixelRatio(2);
                QPainter pen(&image);pen.setRenderHint(QPainter::Antialiasing);
                const bool on=draft.*member==i;
                const auto color=on ? accent : palette().text().color();
                if(clocks) SessionDial::draw(pen,QRect({},extent),"01:28:46",i,22,color,color);
                else {pen.translate(16,16);StartStopButton::drawSymbol(pen,i,10,color);}
                pen.end();tile->setIcon(image);tile->setChecked(on);
            };
            fields.push_back(render);
            connect(tile,&QToolButton::clicked,&connections,[&,member,i,clocks]{
                draft.*member=i;
                if(!clocks) draft.glyph=true;
                for(const auto &field:fields)field();
                changed();
            });
        }
    };
    picker(power,&Look::symbol,{tx("Power"),tx("Play"),tx("Lightning"),tx("Prompt"),tx("Shield"),tx("Crescent"),tx("Spark"),tx("Heart"),tx("Pulse"),tx("Rocket"),tx("Compass"),tx("Leaf")},6,false);
    toggle(power,tx("Outline instead of solid fill"),&Look::outline);
    toggle(power,tx("Glow"),&Look::glow);
    auto *iconOn = toggle(power,tx("Show icon"),&Look::glyph);
    auto *textOn = toggle(power,tx("Show label"),&Look::label);
    const auto visibleFields = [&] {
        iconOn->setEnabled(draft.label);
        textOn->setEnabled(draft.glyph);
    };
    fields.push_back(visibleFields);
    for (auto *w : {iconOn,textOn}) connect(w,&QCheckBox::toggled,&connections,visibleFields);
    auto *buttonSizeField = number(power,tx("Button size"),&Look::buttonSize,MinButton,MaxButton," px");
    auto *bx = spin(power,tx("Horizontal position"),0,100,"%");
    auto *by = spin(power,tx("Vertical position"),0,100,"%");
    edit(power,tx("Connect label"),&Look::connectText,24,tx("Default label"));
    edit(power,tx("Disconnect label"),&Look::disconnectText,24,tx("Default label"));
    const auto buttonFields = [&] {
        const QSignalBlocker x(bx), y(by);
        bx->setValue(draft.buttonPosition.x()); by->setValue(draft.buttonPosition.y()); syncSlider(bx); syncSlider(by);
    };
    fields.push_back(buttonFields);
    connect(bx, &QSpinBox::valueChanged, &connections, [&](int value) { draft.buttonPosition.setX(value); changed(bx); });
    connect(by, &QSpinBox::valueChanged, &connections, [&](int value) { draft.buttonPosition.setY(value); changed(by); });

    auto *characters = page(tx("Layers"));
    auto *clockPage=page(tx("Clock"));
    picker(clockPage,&Look::dial,{tx("Classic"),tx("Digital"),tx("Orbit"),tx("Flip"),tx("Serif"),tx("Matrix")},2,true);
    number(clockPage,tx("Clock size"),&Look::clockSize,MinClock,MaxClock," px");
    auto *stickers = new QHBoxLayout;
    characters->addRow(stickers);
    auto *layerAdd = new QHBoxLayout;
    auto *add = new QPushButton(tx("+ Image…"));
    auto *addText = new QPushButton(tx("+ Text"));
    layerAdd->addWidget(add);
    layerAdd->addWidget(addText);
    characters->addRow(layerAdd);
    auto *layers = new QListWidget;
    layers->setObjectName("studioLayers");
    layers->setFixedHeight(68);
    characters->addRow(layers);
    auto *layerTools = new QHBoxLayout;
    auto *remove = new QPushButton(tx("Remove"));
    auto *back = new QPushButton(tx("Back"));
    auto *front = new QPushButton(tx("Forward"));
    layerTools->addWidget(remove); layerTools->addWidget(back); layerTools->addWidget(front);
    characters->addRow(layerTools);
    auto *flags=new QHBoxLayout;
    auto *hideLayer=new QCheckBox(tx("Hidden"));
    auto *lockLayer=new QCheckBox(tx("Locked"));
    auto *addShadow=new QCheckBox(tx("Shadow"));
    auto *duplicate=new QPushButton(tx("Duplicate"));
    flags->addWidget(hideLayer); flags->addWidget(lockLayer); flags->addWidget(addShadow); flags->addStretch(1); flags->addWidget(duplicate);
    characters->addRow(flags);
    auto *lettering = new QLineEdit;
    lettering->setMaxLength(80);
    lettering->setPlaceholderText(tx("Your text"));
    characters->addRow(lettering);
    auto *textStyle = new QWidget;
    auto *textLine = new QHBoxLayout(textStyle);
    textLine->setContentsMargins(0,0,0,0);
    auto *typeface = new QComboBox;
    typeface->addItems({tx("Sans serif"),tx("Monospace"),tx("Serif")});
    auto *tint = new QPushButton;
    textLine->addWidget(typeface,1);
    textLine->addWidget(tint,1);
    characters->addRow(textStyle);
    auto *lx = spin(characters,tx("Horizontal position"),0,100,"%");
    auto *ly = spin(characters,tx("Vertical position"),0,100,"%");
    auto *ls = spin(characters,tx("Layer size"),MinLayer,MaxLayer,"%");
    auto *lo = spin(characters,tx("Layer opacity"),0,100,"%");
    auto *angle = spin(characters,tx("Rotation"),-180,180,QStringLiteral("°"));
    auto *mirror = new QCheckBox(tx("Mirror horizontally"));
    characters->addRow(mirror);
    const auto layerFields = [&] {
        const int row = layers->currentRow();
        const bool valid = row >= 0 && row < draft.layers.size();
        const bool unlocked=valid && !draft.layers.at(row).locked;
        for (auto *w : {lx,ly,ls,lo,angle}) { w->setEnabled(unlocked); syncSlider(w); }
        mirror->setEnabled(unlocked);
        addShadow->setEnabled(unlocked); lockLayer->setEnabled(valid); hideLayer->setEnabled(valid);
        duplicate->setEnabled(valid && draft.layers.size()<MaxLayers);
        const QSignalBlocker first(hideLayer), second(lockLayer), third(addShadow);
        hideLayer->setChecked(valid && draft.layers.at(row).hidden);
        lockLayer->setChecked(valid && draft.layers.at(row).locked);
        addShadow->setChecked(valid && draft.layers.at(row).shadow);
        lettering->setEnabled(unlocked); textStyle->setEnabled(unlocked);
        remove->setEnabled(unlocked);
        back->setEnabled(unlocked && row > 0);
        front->setEnabled(unlocked && row+1 < draft.layers.size());
        add->setEnabled(draft.layers.size() < MaxLayers);
        addText->setEnabled(add->isEnabled());
        const bool text = valid && draft.layers.at(row).isText();
        addShadow->setVisible(text);
        lettering->setVisible(text);
        textStyle->setVisible(text);
        if (text) {
            const auto &layer = draft.layers.at(row);
            QSignalBlocker block(typeface);
            if (lettering->text()!=layer.text) lettering->setText(layer.text);
            typeface->setCurrentIndex(layer.font);
            tint->setText(layer.color.name().toUpper());
            QPixmap sample(16,16); sample.fill(layer.color);
            tint->setIcon(sample);
        }
        for (int i=0; i<stickers->count(); ++i) stickers->itemAt(i)->widget()->setEnabled(add->isEnabled());
        if (!valid) return;
        const QSignalBlocker x(lx), y(ly), s(ls), o(lo), a(angle), m(mirror);
        const auto &layer = draft.layers.at(row);
        lx->setValue(layer.position.x()); ly->setValue(layer.position.y()); ls->setValue(layer.size); lo->setValue(layer.opacity);
        angle->setValue(layer.angle); mirror->setChecked(layer.mirror);
        for (auto *w : {lx,ly,ls,lo,angle}) syncSlider(w);
    };
    const auto layerTitle = [&](const Layer &layer,int index) {
        if (layer.isText()) return QStringLiteral("T   ")+(layer.text.isEmpty() ? tx("Your text") : layer.text);
        return layer.name.isEmpty() ? tx("Character %1").arg(index+1) : layer.name;
    };
    const auto fillLayers = [&](int selected) {
        const QSignalBlocker block(layers);
        layers->clear();
        for (int i = 0; i < draft.layers.size(); ++i) {
            const auto &layer = draft.layers.at(i);
            auto *item = new QListWidgetItem(layerTitle(layer,i), layers);
            if (layer.hidden) item->setForeground(palette().placeholderText());
            if (layer.locked) item->setText(QStringLiteral("[ ")+tx("Locked")+" ]  "+item->text());
            if (!layer.isText()) item->setIcon(QPixmap::fromImage(layer.art.image.scaled(26,26,Qt::KeepAspectRatio,Qt::SmoothTransformation)));
        }
        layers->setCurrentRow(selected);
        layerFields();
    };
    const auto tabSelection = [&] {
        canvas->selection = tabs->currentIndex() == 3 ? -1 : tabs->currentIndex() == 4 && layers->currentRow() >= 0 ? layers->currentRow() : -2;
        canvas->showSelection(canvas->underMouse() ? canvas->selection : -2);
    };
    connect(tabs, &QTabWidget::currentChanged, &connections, [&] { tabSelection(); refresh(); });
    connect(layers, &QListWidget::currentRowChanged, &connections, [&] { layerFields(); tabSelection(); });
    const auto bindFlag=[&](QCheckBox *w, bool Layer::*member) {
        connect(w,&QCheckBox::toggled,&connections,[&,member](bool on) {
            int row=layers->currentRow();
            if (row<0 || row>=draft.layers.size()) return;
            draft.layers[row].*member=on;
            fillLayers(row); tabSelection(); changed();
        });
    };
    bindFlag(hideLayer,&Layer::hidden); bindFlag(lockLayer,&Layer::locked); bindFlag(addShadow,&Layer::shadow);
    connect(duplicate,&QPushButton::clicked,&connections,[&] {
        const int row=layers->currentRow();
        if (row<0 || draft.layers.size()>=MaxLayers) return;
        auto layer=draft.layers.at(row); layer.locked=false; layer.hidden=false;
        layer.position+=QPoint(layer.position.x()>85 ? -8 : 8,layer.position.y()>85 ? -8 : 8);
        draft.layers.append(std::move(layer)); fillLayers(draft.layers.size()-1); tabSelection(); changed();
    });
    const auto addLayer = [&](Layer layer) {
        if (draft.layers.size()>=MaxLayers) return;
        if (!layer.isText()) layer.position = {draft.layers.size()%2 ? 10 : 90, 90 - int(draft.layers.size()/2)*28};
        draft.layers.append(std::move(layer));
        fillLayers(int(draft.layers.size())-1); tabSelection(); changed();
    };
    connect(add, &QPushButton::clicked, &connections, [&] {
        Layer layer;
        if (chooseArt(layer.art,&layer.name)) addLayer(std::move(layer));
    });
    connect(addText,&QPushButton::clicked,&connections,[&] {
        Layer layer;
        layer.position={50,9}; layer.size=48;
        layer.text=tx("Your text"); layer.font=draft.font; layer.color=draft.text;
        addLayer(std::move(layer));
        lettering->setFocus(); lettering->selectAll();
    });
    connect(lettering,&QLineEdit::textEdited,&connections,[&](const QString &text) {
        const int row = layers->currentRow();
        if (row<0 || row>=draft.layers.size() || !draft.layers.at(row).isText()) return;
        draft.layers[row].text=text;
        layers->item(row)->setText(layerTitle(draft.layers.at(row),row));
        changed(lettering);
    });
    connect(typeface,&QComboBox::currentIndexChanged,&connections,[&](int font) {
        const int row = layers->currentRow();
        if (row<0 || row>=draft.layers.size() || !draft.layers.at(row).isText()) return;
        draft.layers[row].font=font; changed();
    });
    connect(tint,&QPushButton::clicked,&connections,[&] {
        const int row = layers->currentRow();
        if (row<0 || row>=draft.layers.size() || !draft.layers.at(row).isText()) return;
        auto color=QColorDialog::getColor(draft.layers.at(row).color,this,tx("Text"));
        if (color.isValid()) { draft.layers[row].color=color; layerFields(); changed(); }
    });
    const QStringList stickerNames{tx("Cat"),tx("Fox"),tx("Astronaut")};
    const QStringList resources{"kitten","fox","astro"};
    for (int i=0;i<resources.size();++i) {
        auto *sticker = new QToolButton;
        const auto path = QStringLiteral(":/noctwade/%1.png").arg(resources.at(i));
        sticker->setIcon(QIcon(path));
        sticker->setText(stickerNames.at(i));
        sticker->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        sticker->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        sticker->setIconSize(QSize(50,50));
        sticker->setCursor(Qt::PointingHandCursor);
        stickers->addWidget(sticker);
        connect(sticker,&QToolButton::clicked,&connections,[&,path,sticker] {
            Layer layer;
            layer.name = sticker->text();
            layer.size = 32;
            if (readArtFile(path,layer.art)) addLayer(std::move(layer));
        });
    }
    connect(mirror,&QCheckBox::toggled,&connections,[&](bool flip) {
        const int row = layers->currentRow();
        if (row < 0 || row >= draft.layers.size()) return;
        draft.layers[row].mirror = flip;
        changed();
    });
    connect(remove, &QPushButton::clicked, &connections, [&] {
        const int row = layers->currentRow();
        if (row < 0) return;
        draft.layers.removeAt(row);
        fillLayers(qMin(row, int(draft.layers.size())-1)); tabSelection(); changed();
    });
    const auto reorder = [&](int offset) {
        const int from = layers->currentRow();
        const int to = from + offset;
        if (from < 0 || to < 0 || to >= draft.layers.size()) return;
        draft.layers.move(from,to);
        fillLayers(to); tabSelection(); changed();
    };
    connect(back, &QPushButton::clicked, &connections, [reorder] { reorder(-1); });
    connect(front, &QPushButton::clicked, &connections, [reorder] { reorder(1); });
    for (auto *w : {lx,ly,ls,lo,angle}) connect(w, &QSpinBox::valueChanged, &connections, [&,w](int value) {
        const int row = layers->currentRow();
        if (row < 0 || row >= draft.layers.size()) return;
        auto &layer = draft.layers[row];
        if (w == lx) layer.position.setX(value);
        if (w == ly) layer.position.setY(value);
        if (w == ls) layer.size = value;
        if (w == lo) layer.opacity = value;
        if (w == angle) layer.angle = value;
        changed(w);
    });
    canvas->select = [&](int item) {
        if (item == -1) tabs->setCurrentIndex(3);
        else { tabs->setCurrentIndex(4); layers->setCurrentRow(item); }
        tabSelection();
    };
    canvas->moveItem = [&](int item, QPoint pos) {
        if (item == -1) { draft.buttonPosition = pos; buttonFields(); }
        else if (item < draft.layers.size()) { draft.layers[item].position = pos; layerFields(); }
        changed(canvas);
    };
    canvas->endGesture = [&] { lastField=nullptr; };
    canvas->scaleItem = [&](int item,int delta) {
        auto *field = item==-1 ? buttonSizeField : ls;
        field->setValue(field->value()+delta);
    };
    const auto reload = [&] {
        lastField=nullptr;
        for (const auto &field : fields) field();
        bgClear->setEnabled(!draft.background.image.isNull());
        fillLayers(draft.layers.isEmpty() ? -1 : qBound(0,layers->currentRow(),int(draft.layers.size())-1));
        tabSelection();
        refresh();
    };
    connect(undo,&QPushButton::clicked,&connections,[&] {
        if (cursor<=0) return;
        draft=history.at(--cursor); note->clear(); reload();
    });
    connect(redo,&QPushButton::clicked,&connections,[&] {
        if (cursor+1>=history.size()) return;
        draft=history.at(++cursor); note->clear(); reload();
    });
    for (auto *tile : tiles) connect(tile,&QAbstractButton::clicked,&connections,[&,tile] {
        if (tile->text()==draft.base) { tile->setChecked(true); return; }
        draft=preset(tile->text()); changed(); reload();
    });
    connect(restore,&QPushButton::clicked,&connections,[&] { draft=preset(draft.base); changed(); reload(); });
    connect(bgFile,&QPushButton::clicked,&connections,[&] {
        if (!chooseArt(draft.background)) return;
        draft.scene=Image; draft.focus={50,50}; draft.zoom=100;
        changed(); reload();
    });
    connect(bgClear,&QPushButton::clicked,&connections,[&] {
        draft.background={};
        if (draft.scene==Image) draft.scene=Solid;
        changed(); reload();
    });
    QTimer tick; tick.setInterval(1000);
    QElapsedTimer demoClock;
    const auto showTime=[&] {
        const auto t=88+demoClock.elapsed()/1000;
        dialView->setText(QStringLiteral("%1:%2:%3").arg(t/3600,2,10,QChar('0')).arg(t/60%60,2,10,QChar('0')).arg(t%60,2,10,QChar('0')));
    };
    connect(&tick,&QTimer::timeout,&connections,showTime);
    connect(demoState,&QCheckBox::toggled,&connections,[&](bool on){
        if(on){demoClock.start();showTime();tick.start();} else tick.stop();
        refresh();
    });
    const auto load = [&](const QString &path) {
        Look imported;
        if (!readLook(path,imported)) {
            QMessageBox::warning(this,tx("Theme not loaded"),tx("The file is invalid, too large, or uses an unsupported theme version."));
            return;
        }
        draft=std::move(imported);
        changed(); reload();
        note->setText(tx("Loaded into preview"));
    };
    canvas->dropFile = [&](const QString &path) {
        if (path.endsWith(".nwtheme",Qt::CaseInsensitive)) { load(path); return; }
        Art art;
        if (!readArtFile(path,art)) {
            QMessageBox::warning(this,tx("Image not loaded"),tx("Use a PNG or JPEG up to 2 MB, 4096 px per side and 8 megapixels."));
            return;
        }
        if (tabs->currentIndex()==4) {
            if (draft.layers.size()>=MaxLayers) { note->setText(tx("Six layers already in use")); return; }
            Layer layer;
            layer.art=art; layer.name=QFileInfo(path).completeBaseName().left(48);
            addLayer(std::move(layer));
        } else {
            draft.background=art; draft.scene=Image; draft.zoom=100; draft.focus={50,50};
            tabs->setCurrentIndex(1);
            changed(); reload();
        }
    };
    const auto save = [&](const QString &path, const Look &look) {
        if (writeLook(path,look)) return true;
        QMessageBox::warning(this,tx("Theme not saved"),tx("Could not write the theme file."));
        return false;
    };
    connect(importButton,&QPushButton::clicked,&connections,[&] {
        const auto path=NativeFileDialog::getOpenFileName(this,tx("Import theme"),QDir::homePath(),themeFilter());
        if (!path.isEmpty()) load(path);
    });
    connect(share,&QPushButton::clicked,&connections,[&] {
        auto path=NativeFileDialog::getSaveFileName(this,tx("Export theme"),QDir::home().filePath("Noctwade.nwtheme"),themeFilter());
        if (path.isEmpty()) return;
        if (!path.endsWith(".nwtheme",Qt::CaseInsensitive)) {
            path += ".nwtheme";
            if (QFileInfo::exists(path) && QMessageBox::question(this,tx("Export theme"),tx("Replace existing theme?"))!=QMessageBox::Yes) return;
        }
        auto shared=draft;
        // A previously loaded wallpaper may be private. Only share the visible wallpaper.
        if (shared.scene!=Image) shared.background={};
        shared.layers.removeIf([](const Layer &layer) { return layer.hidden; });
        if (save(path,shared)) note->setText(tx("Exported: %1").arg(QFileInfo(path).fileName()));
    });
    // Names from imported themes are never used as paths. Library filenames are encoded,
    // so sorting and rendering the menu doesn't decode every embedded image.
    const QDir shelf(QFileInfo(activeLookPath()).absoluteDir().filePath("themes"));
    const auto listCopies = [&] { return shelf.entryList({"nw-*.nwtheme"},QDir::Files|QDir::NoSymLinks,QDir::Time); };
    const auto displayName = [](const QString &file) {
        return QString::fromUtf8(QByteArray::fromHex(QFileInfo(file).completeBaseName().mid(3).toLatin1()));
    };
    const auto storeCopy = [&](QWidget *owner,const Look &source) {
        bool ok=false;
        const auto name=QInputDialog::getText(owner,tx("Save to My themes"),tx("Theme name"),QLineEdit::Normal,source.name,&ok).trimmed();
        if (!ok || name.isEmpty()) return false;
        if (name.size()>48 || name.toUtf8().size()>116) {
            QMessageBox::warning(owner,tx("Theme not saved"),tx("Choose a shorter name.")); return false;
        }
        const auto file=QStringLiteral("nw-")+QString::fromLatin1(name.toUtf8().toHex())+".nwtheme";
        if (shelf.exists(file) && QMessageBox::question(owner,tx("My themes"),tx("Replace existing theme?"))!=QMessageBox::Yes) return false;
        auto copy=source; copy.name=name;
        if (!QDir().mkpath(shelf.absolutePath()) || !writeLook(shelf.filePath(file),copy)) {
            QMessageBox::warning(owner,tx("Theme not saved"),tx("Could not write the theme file.")); return false;
        }
        if (owner==this && draft.name!=name) { draft=copy; changed(); reload(); }
        note->setText(tx("Saved to My themes"));
        return true;
    };

    // Decode at most five previews per page and retain only their scaled pixmaps.
    const auto showShelf=[&](bool personalPage) {
        builtIns->setChecked(!personalPage);library->setChecked(personalPage);
        shelves->setCurrentIndex(personalPage?1:0);erase->setVisible(personalPage);
        if(!personalPage)return;
        userTiles.clear();
        while(cards->count()) {
            auto *entry=cards->takeAt(0);
            if(auto *w=entry->widget()){w->hide();w->deleteLater();}
            delete entry;
        }
        const auto files=listCopies();
        shelfPage=qBound(0,shelfPage,qMax(0,(int(files.size())-1)/5));
        prevPage->setVisible(files.size()>5);nextPage->setVisible(files.size()>5);
        prevPage->setEnabled(shelfPage>0);nextPage->setEnabled((shelfPage+1)*5<files.size());
        erase->setEnabled(false);
        if(files.isEmpty()) {
            auto *empty=new QPushButton(tx("+  Save this design as your first theme"));
            empty->setMinimumHeight(74);empty->setCursor(Qt::PointingHandCursor);empty->setAutoDefault(false);
            cards->addWidget(empty);connect(empty,&QPushButton::clicked,saveCopy,&QPushButton::click);
        }
        for(const auto &file:files.mid(shelfPage*5,5)) {
            Look item;
            const bool valid=readLook(shelf.filePath(file),item);
            auto *tile=new PresetTile(displayName(file),valid ? item : preset("Noctwade"),personal);
            tile->setToolTip(valid?item.name:tx("Theme not loaded"));
            tile->setChecked(file==selectedFile);
            if(tile->isChecked())erase->setEnabled(true);
            cards->addWidget(tile,1);userTiles<<tile;
            connect(tile,&QAbstractButton::clicked,&connections,[&,file,tile] {
                selectedFile=file;erase->setEnabled(true);
                for(auto *other:userTiles)other->setChecked(tile==other);
                load(shelf.filePath(file));
            });
        }
        if(!files.isEmpty() && userTiles.size()<5)cards->addStretch(5-userTiles.size());
    };
    connect(prevPage,&QPushButton::clicked,&connections,[&]{--shelfPage;showShelf(true);});
    connect(nextPage,&QPushButton::clicked,&connections,[&]{++shelfPage;showShelf(true);});
    connect(library,&QPushButton::clicked,&connections,[&]{showShelf(true);});
    connect(builtIns,&QPushButton::clicked,&connections,[&]{showShelf(false);});
    connect(saveCopy,&QPushButton::clicked,&connections,[&] {
        if(!storeCopy(this,draft))return;
        selectedFile="nw-"+QString::fromLatin1(draft.name.toUtf8().toHex())+".nwtheme";
        shelfPage=qMax(0,int(listCopies().indexOf(selectedFile))/5);showShelf(true);
    });
    connect(create,&QPushButton::clicked,&connections,[&]{
        auto copy=draft;copy.name=tx("New theme");
        if(!storeCopy(this,copy))return;
        selectedFile="nw-"+QString::fromLatin1(draft.name.toUtf8().toHex())+".nwtheme";
        shelfPage=0;showShelf(true);tabs->setCurrentIndex(0);
    });
    create->setToolTip(tx("Start a new theme from the current design"));
    connect(erase,&QPushButton::clicked,&connections,[&]{
        const auto file=selectedFile;
        if(file.isEmpty() || QMessageBox::question(this,tx("My themes"),tx("Delete this saved theme?")+"  "+displayName(file))!=QMessageBox::Yes)return;
        if(!QFile::remove(shelf.filePath(file))) QMessageBox::warning(this,tx("My themes"),tx("Could not delete the theme."));
        selectedFile.clear();showShelf(true);
    });
    connect(buttons,&QDialogButtonBox::accepted,&connections,[&] {
        if (!save(activeLookPath(),draft)) return;
        setCustomLook(draft);
        accept();
    });
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(arrange,&QPushButton::clicked,&connections,[&] {
        auto next=draft;
        const auto result=arrangeWindow(this,next,demoState->isChecked(),targetSize(),storeCopy);
        if (library->isChecked())showShelf(true);
        if (result==ArrangeResult::Cancel) return;
        draft=std::move(next); changed(); reload();
        if (result==ArrangeResult::Apply) apply->click();
    });
    if (layoutFirst) QTimer::singleShot(0,arrange,&QPushButton::click);
    for (auto *button : findChildren<QPushButton *>()) {button->setAutoDefault(false);button->setCursor(Qt::PointingHandCursor);}
    reload();
    const int result = exec();
    canvas->select = {};
    canvas->moveItem = {};
    canvas->scaleItem = {};
    canvas->endGesture = {};
    canvas->dropFile = {};
    return result;
}
