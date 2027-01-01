#include "include/ui/utils/ChoiceMenu.hpp"
#include "include/ui/utils/MotionTrack.hpp"
#include "include/ui/utils/SmoothWheel.hpp"
#include "include/ui/utils/PageTurn.hpp"
#include "include/ui/widget/SessionDial.hpp"
#include "include/ui/utils/MotionPrefs.h"
#include <QVariantAnimation>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QSettings>
#include <QLabel>
#include <QScrollBar>
#include <QWheelEvent>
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
#include <QMouseEvent>
#include <QSpinBox>
#include <QTabWidget>
#include <QTabBar>
#include <QStyle>
#include "include/ui/utils/ThemedIcon.hpp"
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>
#include <vector>

namespace Noctwade {
    QIcon studioSymbol(StudioSymbol type, QColor ink) {
        QPixmap pm(72,72);pm.fill(Qt::transparent);
        QPainter p(&pm);p.scale(3,3);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(ink,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        switch(type) {
        case UndoIcon: case RedoIcon: {
            if(type==RedoIcon){p.translate(24,0);p.scale(-1,1);}
            p.drawPolyline(QPolygonF{{9,4},{3,10},{9,16}});
            QPainterPath path;path.moveTo(3,10);path.lineTo(13,10);path.quadTo(21,10,21,19);p.drawPath(path);break;
        }
        case MoreIcon:
            p.setBrush(ink);for(int x:{5,12,19})p.drawEllipse(QPoint(x,12),1,1);break;
        case GridIcon:
            for(int x:{3,14})for(int y:{3,14})p.drawRoundedRect(QRect(x,y,7,7),1,1);
            break;
        case HistoryIcon:
            p.drawArc(QRect(3,3,18,18),155*16,-310*16);p.drawPolyline(QPolygonF{{2,4},{2,9},{7,9}});
            p.drawPolyline(QPolygonF{{12,7},{12,12},{15,14}});break;
        case StarIcon:p.drawPolygon(QPolygonF{{12,2},{15,8.5},{22,9.5},{17,14.4},{18.2,21.5},{12,18},{5.8,21.5},{7,14.4},{2,9.5},{9,8.5}});break;
        case FolderIcon: case ImportedIcon:
            p.drawPolygon(QPolygonF{{2,4},{9,4},{12,7},{22,7},{22,20},{2,20}});
            if(type==ImportedIcon){p.drawLine(12,10,12,17);p.drawPolyline(QPolygonF{{9,14},{12,17},{15,14}});}break;
        case UploadIcon:case DownloadIcon:
            p.drawLine(4,21,20,21);if(type==DownloadIcon){p.translate(0,20);p.scale(1,-1);}
            p.drawLine(12,3,12,16);p.drawPolyline(QPolygonF{{6,9},{12,3},{18,9}});break;
        case ExpandIcon:
            for(int i=0;i<2;++i){p.drawPolyline(QPolygonF{{15,3},{21,3},{21,9}});p.drawLine(21,3,14,10);p.translate(24,24);p.rotate(180);}break;
        case PauseIcon: for(int x:{6,14})p.drawRoundedRect(QRect(x,4,4,16),1,1);break;
        case PlayIcon: p.drawPolygon(QPolygonF{{6,4},{20,12},{6,20}});break;
        case PanelIcon: p.drawRoundedRect(QRect(2,3,20,18),2,2);p.drawLine(2,9,22,9);p.drawLine(10,9,10,21);break;
        case ArrowIcon: p.drawLine(4,12,20,12);p.drawPolyline(QPolygonF{{11,5},{4,12},{11,19}});break;
        case CheckIcon:p.drawPolyline(QPolygonF{{5,12},{10,17},{19,7}});break;
        case SearchIcon:p.drawEllipse(QRect(3,3,14,14));p.drawLine(15,15,21,21);break;
        }
        p.end();pm.setDevicePixelRatio(3);return QIcon(pm);
    }

}
namespace {
    using namespace Noctwade;
    QString tx(const char *text) { return QCoreApplication::translate("ThemeStudio", text); }

    class StudioSlider final : public QSlider {
    public:
        explicit StudioSlider(QWidget *parent=nullptr) : QSlider(Qt::Horizontal,parent) {
            setFixedHeight(28);setMinimumWidth(64);setCursor(Qt::PointingHandCursor);
            setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        }
        QSize minimumSizeHint() const override {return {64,28};}
        QSize sizeHint() const override {return {160,28};}
    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
            if(!isEnabled())p.setOpacity(.38);
            const auto accent=palette().link().color();
            const qreal x=8+QStyle::sliderPositionFromValue(minimum(),maximum(),value(),qMax(0,width()-16),reversed());
            p.setPen(QPen(palette().midlight(),4,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(8,14),QPointF(width()-8,14));
            p.setPen(QPen(accent,4,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(reversed()?width()-8:8,14),QPointF(x,14));
            p.setPen(Qt::NoPen);p.setBrush(accent);p.drawEllipse(QPointF(x,14),7,7);
            if(underMouse() || hasFocus() || isSliderDown()) {
                auto halo=accent;halo.setAlpha(isSliderDown()?55:30);
                p.setBrush(halo);p.drawEllipse(QPointF(x,14),11,11);
            }
        }
        void mousePressEvent(QMouseEvent *event) override {
            if(event->button()!=Qt::LeftButton)return QSlider::mousePressEvent(event);
            setFocus(Qt::MouseFocusReason);setSliderDown(true);drag(event->position().x());event->accept();
        }
        void mouseMoveEvent(QMouseEvent *event) override {
            if(isSliderDown())drag(event->position().x());else QSlider::mouseMoveEvent(event);
        }
        void mouseReleaseEvent(QMouseEvent *event) override {
            if(event->button()==Qt::LeftButton && isSliderDown()) {
                drag(event->position().x());setSliderDown(false);event->accept();
            }else QSlider::mouseReleaseEvent(event);
        }
        void enterEvent(QEnterEvent *event) override {QSlider::enterEvent(event);update();}
        void leaveEvent(QEvent *event) override {QSlider::leaveEvent(event);update();}
    private:
        bool reversed() const {return invertedAppearance() != isRightToLeft();}
        void drag(qreal x) {
            setValue(QStyle::sliderValueFromPosition(minimum(),maximum(),qBound(0,qRound(x)-8,qMax(0,width()-16)),
                                                    qMax(1,width()-16),reversed()));
        }
    };

    class PreviewSwitch final : public QCheckBox {
    public:
        explicit PreviewSwitch(QString label) : QCheckBox(label) {
            setFixedHeight(32);setCursor(Qt::PointingHandCursor);
        }
        QSize sizeHint()const override{return {fontMetrics().horizontalAdvance(text())+56,32};}
        bool hitButton(const QPoint &p)const override{return rect().contains(p);}
        void paintEvent(QPaintEvent *)override{
            QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
            p.setPen(palette().text().color());p.drawText(rect().adjusted(0,0,-49,0),Qt::AlignVCenter|Qt::AlignLeft,text());
            p.setPen(Qt::NoPen);p.setBrush(isChecked()?palette().link():QBrush(QColor("#686964")));
            p.drawRoundedRect(QRectF(width()-39,6,38,20),10,10);
            p.setBrush(isChecked()?palette().window():palette().text());p.drawEllipse(QPointF(width()-(isChecked()?11:29),16),7.,7.);
            if(hasFocus()){p.setPen(palette().link().color());p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(width()-41,4,41,24),12,12);}
        }
    };

    class PresetTile final : public QAbstractButton {
    public:
        PresetTile(const QString &id, Noctwade::Look look, QWidget *parent, QString file={}) : QAbstractButton(parent), source(file) {
            setText(id);
            setAccessibleName(id);
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            setFixedHeight(178);
            setToolTip(id);
            selection.setEasingCurve(QEasingCurve::OutCubic);
            connect(&selection,&QVariantAnimation::valueChanged,this,[this](QVariant v){selected=v.toReal();update();});
            connect(this,&QAbstractButton::toggled,this,[this](bool on){
                Noctwade::retarget(selection,selected,on?1.:0.,150,this);
            });
            connect(&lift,&QVariantAnimation::valueChanged,this,[this](QVariant v){zoom=v.toReal();update();});
            lift.setEasingCurve(QEasingCurve::OutCubic);

            if (source.isEmpty()) renderPreview(look);
        }
        void renderPreview(Noctwade::Look look) {
            swatch=look.accent;
            anchor=look.buttonPosition.y()/100.;
            // Render at the same aspect as a session, once. Never stretch a round button.
            const auto render=[&] {
                auto *power=new StartStopButton;
                SessionPanel scene(nullptr,power);
                scene.setPalette(NoctwadePalette(look));
                scene.resize(480,240);
                look.label=false;
                look.buttonSize=qBound(56,look.buttonSize*2/3,119);
                if (look.shape==Noctwade::Sun) look.buttonSize=144;
                if (look.scene!=Noctwade::Map) look.buttonPosition.setY(qBound(23,look.buttonPosition.y(),81));
                scene.setEmbedded(true);
                scene.setLook(look);
                power->setLook(look,NoctwadePalette(look));
                power->setState(StartStopButton::State::Idle);
                power->setDim(1);
                return scene.grab().scaled(480,240,Qt::KeepAspectRatio,Qt::SmoothTransformation);
            };
            if(source.isEmpty()) {
                const QString key=QStringLiteral("noctwade-tile:")+text();
                if(!QPixmapCache::find(key,&image)) { image=render();QPixmapCache::insert(key,image); }
            } else image=render();
        }
        QSize sizeHint() const override { return {245,178}; }
        QSize minimumSizeHint() const override { return {118,178}; }
    protected:
        void enterEvent(QEnterEvent *) override { animate(1.); }
        void leaveEvent(QEvent *) override { animate(0.); }
        void paintEvent(QPaintEvent *) override {
            // Personal themes can contain several MB of art. Load only tiles in view.
            if (image.isNull() && !source.isEmpty()) {
                Noctwade::Look look;
                if (!Noctwade::readLook(source,look)) {
                    setToolTip(tx("Theme not loaded"));look=Noctwade::preset("Original");
                }
                renderPreview(look);
            }
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const QRectF frame(2,5-zoom*3+(isDown()?2:0),width()-4,height()-40);
            QPainterPath edge; edge.addRoundedRect(frame,11,11);
            p.save(); p.setClipPath(edge);
            const auto extent=image.size().scaled(frame.size().toSize(),Qt::KeepAspectRatioByExpanding)*(1.+zoom*.09);
            QRectF destination(QPointF(),extent);
            destination.moveCenter(frame.center());
            destination.moveTop(frame.top()-(destination.height()-frame.height())*anchor);
            p.drawPixmap(destination,image,QRectF(image.rect()));
            p.restore();
            auto border=palette().text().color(); border.setAlphaF(.09+.26*zoom);
            p.setBrush(Qt::NoBrush); p.setPen(QPen(border,1)); p.drawPath(edge);
            auto highlight=palette().link().color();
            if(hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
                p.setPen(QPen(highlight,1.5,Qt::DashLine)); p.drawPath(edge);
            }
            auto f=font(); f.setPixelSize(15); f.setWeight(QFont::Medium); p.setFont(f);
            auto ink=palette().text().color(); ink.setAlphaF(.72+.28*qMax(zoom,selected)); p.setPen(ink);
            p.drawText(QRect(23,height()-33,width()-51,28),Qt::AlignLeft|Qt::AlignVCenter,p.fontMetrics().elidedText(text(),Qt::ElideRight,width()-51));
            p.setPen(Qt::NoPen); p.setBrush(swatch);p.drawEllipse(QPointF(10,height()-19),4.,4.);
            if(selected>0) {
                highlight.setAlphaF(selected); p.setPen(Qt::NoPen); p.setBrush(highlight);
                p.setBrush(Qt::NoBrush);p.setPen(QPen(highlight,1.5));p.drawPath(edge);
                p.setPen(QPen(highlight,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{0.,0.},{4.,4.},{12.,-5.}}.translated(width()-19,height()-19));
            }
        }
    private:
        void animate(double target) {
            Noctwade::retarget(lift,zoom,target,180,this);
        }
        QVariantAnimation lift,selection;
        qreal zoom=0,anchor=.5,selected=0;
        QPixmap image;
        QString source;
        QColor swatch;
    };

    QString themeFile(const QString &name) {
        return QStringLiteral("nw-")+QString::fromLatin1(name.toUtf8().toHex())+".nwtheme";
    }

    QString themeName(const QString &file) {
        return QString::fromUtf8(QByteArray::fromHex(QFileInfo(file).completeBaseName().mid(3).toLatin1()));
    }

    // Keep imported files separate from originals and user-authored copies.
    QString addImport(const QDir &folder, Noctwade::Look &look) {
        if (!QDir().mkpath(folder.absolutePath())) return {};
        const auto base=look.name.isEmpty() ? tx("Imported theme") : look.name;
        for (int n=1;;++n) {
            const QString suffix=n==1 ? QString() : QStringLiteral(" (%1)").arg(n);
            auto name=base.left(48-suffix.size());
            while (!name.isEmpty() && ((name+suffix).toUtf8().size()>116 || name.back().isHighSurrogate())) name.chop(1);
            look.name=name+suffix;
            const auto path=folder.filePath(themeFile(look.name));
            if (QFileInfo::exists(path)) continue;
            return Noctwade::writeLook(path,look) ? path : QString();
        }
    }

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

ThemeStudio::ThemeStudio(const Noctwade::Look &look, QWidget *parent) : QDialog(parent), original(look), draft(look) {}

bool ThemeStudio::leaveForNavigation() {
    if (!Noctwade::sameLook(original,draft)) {
        const auto choice=QMessageBox::question(this,tx("Theme Studio"),
            QStringLiteral("Применить изменения темы перед переходом?"),
            QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
        if (choice==QMessageBox::Cancel) return false;
        if (choice==QMessageBox::Save) {
            findChild<QPushButton*>("studioApply")->click();
            return result()==QDialog::Accepted;
        }
    }
    reject();
    return true;
}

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
        #catalogNav {border:none;border-right:1px solid %3;}
        #catalogNav QPushButton {text-align:left;padding:11px 10px;border:none;background:transparent;color:%2;}
        #catalogNav QPushButton:hover, #catalogNav QPushButton:focus {color:%1;background:%4;}
        #catalogNav QPushButton:checked {color:%1;background:%5;font-weight:600;}
        #catalogNav QPushButton {font-size:15px;}
        #catalogSearch {min-width:112px;}
        #themeStudio QPushButton[flatTool="true"]{border:none;background:transparent;padding:7px 10px;font-size:14px;}
        #themeStudio QPushButton[flatTool="true"]:hover {background:%5;}
        #themeStudio #studioCreate,#themeStudio #studioArrange, #themeStudio #studioCustomize,#themeStudio #studioCopy {border:1px solid %3;background:%4;font-size:14px;padding:8px 14px;}
        #themeStudio #studioCreate:hover,#themeStudio #studioArrange:hover,#themeStudio #studioCustomize:hover,#themeStudio #studioCopy:hover {background:%5;}
        #themeStudio #catalogFoot,#themeStudio #sampleFoot {border:none;border-top:1px solid %3;}
        #themeStudio #toolPane {border:none;border-right:1px solid %3;}
        #themeStudio #studioSegments {border:none;border-radius:8px;background:%4;}
        #studioSegments QPushButton {border:none;background:transparent;color:%2;padding:6px;}
        #studioSegments QPushButton:hover {color:palette(text);}
        #studioSegments QPushButton:checked {background:palette(window);color:palette(text);font-weight:600;}
        #catalogHeading {font-size:23px;font-weight:600;}
        #catalogSearch {padding:7px 12px;border:1px solid %3;border-radius:8px;background:%4;}
        #catalogSearch:focus {border-color:%1;}
        #catalogScroll, #catalogScroll > QWidget > QWidget {background:transparent;border:none;}
        #studioTabs::pane {border:none;}
        #studioTabs QScrollArea, #studioTabs QScrollArea > QWidget > QWidget {background:transparent;border:none;}
        #studioTabs QScrollBar:vertical, #catalogScroll QScrollBar:vertical {width:8px;background:transparent;margin:0;}
        #studioTabs QScrollBar::handle:vertical, #catalogScroll QScrollBar::handle:vertical {background:%3;min-height:32px;border-radius:4px;}
        #studioTabs QScrollBar::handle:vertical:hover, #catalogScroll QScrollBar::handle:vertical:hover {background:%2;}
        #studioTabs QScrollBar::add-line:vertical, #studioTabs QScrollBar::sub-line:vertical,
        #catalogScroll QScrollBar::add-line:vertical, #catalogScroll QScrollBar::sub-line:vertical {height:0;}
        #studioTabs QScrollBar::add-page, #studioTabs QScrollBar::sub-page,
        #catalogScroll QScrollBar::add-page, #catalogScroll QScrollBar::sub-page {background:transparent;}
        #studioTabs QScrollBar:horizontal {height:0;}
        #studioTabs QScrollArea::corner {background:transparent;}
        #studioTabs QComboBox, #studioTabs QSpinBox, #studioTabs QLineEdit {
            min-height:24px;border:1px solid palette(midlight);border-radius:8px;padding:5px 9px;
            font-size:14px;background:%4;color:palette(text);
        }
        #studioTabs QComboBox {padding-right:28px;}
        #studioTabs QComboBox:hover, #studioTabs QLineEdit:hover, #studioTabs QSpinBox:hover {border-color:%2;}
        #studioTabs QComboBox:focus, #studioTabs QLineEdit:focus, #studioTabs QSpinBox:focus {border-color:%1;}
        #studioTabs QComboBox QLineEdit, #studioTabs QSpinBox QLineEdit {
            border:none;border-radius:0;padding:0;min-height:0;background:transparent;
        }
        #studioTabs QSpinBox::up-button, #studioTabs QSpinBox::down-button {width:0;height:0;border:none;}
        #studioTabs QSpinBox::up-arrow, #studioTabs QSpinBox::down-arrow {image:none;width:0;height:0;}
        #studioTabs QLabel, #studioTabs QCheckBox {font-size:14px;}
        #studioTabs QCheckBox {spacing:8px;min-height:28px;}
        #studioTabs QToolButton {padding:0;border:1px solid transparent;border-radius:8px;background:transparent;}
        #studioTabs QToolButton:hover {border-color:%3;background:%4;}
        #studioTabs QToolButton:checked {border-color:%1;background:%5;}
        #studioTabs QToolButton:focus {border-color:%1;}
        #studioNote, #studioHint {color:%2;}
        #studioHint {font-size:12px;}
        #themeStudio #studioPreview #studioHint, #themeStudio #studioPreview #studioPause {font-size:14px;}
        #studioPreview { background: transparent; }
    )").arg(accent.name(),palette().placeholderText().color().name(),palette().mid().color().name(),palette().base().color().name(),palette().highlight().color().name()));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0,0,0,0);
    root->setSpacing(0);
    const auto ink=palette().text().color();
    const auto flat=[](QPushButton *b){b->setProperty("flatTool",true);b->setMinimumHeight(36);};
    auto *header = new QLabel(tx("Theme Studio"),this);
    header->setObjectName("studioHeader");
    auto *undo = new QPushButton(studioSymbol(UndoIcon,ink),{},this);
    auto *redo = new QPushButton(studioSymbol(RedoIcon,ink),{},this);
    auto *restore = new QPushButton(tx("Reset"),this);

    auto *importButton = new QPushButton(tx("Import…"),this);
    auto *share = new QPushButton(tx("Export…"),this);
    for (auto *b : {undo,redo}) {
        b->setFixedSize(34,34);
        b->setStyleSheet(QStringLiteral("font-size: 19px; padding: 1px;"));
    }
    undo->setToolTip(tx("Undo")+"  Ctrl+Z"); redo->setToolTip(tx("Redo")+"  Ctrl+Y");
    undo->setAccessibleName(tx("Undo")); redo->setAccessibleName(tx("Redo"));
    undo->setShortcut(QKeySequence::Undo); redo->setShortcut(QKeySequence::Redo);
    for (auto *b : {undo,redo,restore,importButton,share}) flat(b);
    importButton->setText("Импорт");share->setText("Экспорт");
    importButton->setIcon(studioSymbol(DownloadIcon,ink));share->setIcon(studioSymbol(UploadIcon,ink));
    auto *pages=new QStackedWidget(this);
    root->addWidget(pages,1);
    auto *catalog=new QWidget;
    auto *editor=new QWidget;
    pages->addWidget(catalog); pages->addWidget(editor);
    auto *catalogRow=new QHBoxLayout(catalog);
    catalogRow->setContentsMargins(0,0,0,0); catalogRow->setSpacing(0);
    auto *nav=new QFrame; nav->setObjectName("catalogNav");nav->setFixedWidth(258);
    auto *rail=new QVBoxLayout(nav); rail->setContentsMargins(18,18,18,22);rail->setSpacing(6);
    header->setContentsMargins(10,8,0,16);rail->addWidget(header);
    auto *folders=new QButtonGroup(nav);
    enum Folder { AllThemes, RecentThemes, FavoriteThemes, MyThemes, ImportedThemes };
    const QStringList titles{tx("All themes"),tx("Recent"),tx("Favorites"),tx("My themes"),tx("Imported")};
    for (int i=0;i<titles.size();++i) {
        if(i==MyThemes){auto *rule=new QFrame;rule->setFixedHeight(1);rule->setStyleSheet("background:palette(midlight)");rail->addSpacing(10);rail->addWidget(rule);rail->addSpacing(10);}
        auto *b=new QPushButton("  "+titles[i]);b->setCheckable(true);folders->addButton(b,i);rail->addWidget(b);
        auto *count=new QLabel(b);count->setObjectName("folderCount");count->setAttribute(Qt::WA_TransparentForMouseEvents);
        count->setAlignment(Qt::AlignRight|Qt::AlignVCenter);count->setStyleSheet("background:transparent;color:palette(placeholder-text);font-size:13px;border:none;");
        auto *inside=new QHBoxLayout(b);inside->setContentsMargins(0,0,10,0);inside->addWidget(count);
        auto icon=[b,i,ink,accent](bool on){b->setIcon(studioSymbol(StudioSymbol(i),on?accent:ink));};
        connect(b,&QPushButton::toggled,b,icon);icon(false);b->setIconSize(QSize(18,18));
    }
    folders->button(AllThemes)->setChecked(true);
    auto *create=new QPushButton(tx("+ New theme"));create->setObjectName("studioCreate");create->setMinimumHeight(41);rail->addStretch();rail->addWidget(create);
    catalogRow->addWidget(nav);
    auto *column=new QVBoxLayout;column->setContentsMargins(32,23,26,0);column->setSpacing(12); catalogRow->addLayout(column,1);
    auto *catalogHead=new QHBoxLayout;
    auto *headingLabel=new QLabel;headingLabel->setObjectName("catalogHeading");
    auto *search=new QLineEdit;search->setObjectName("catalogSearch"); search->setPlaceholderText(tx("Find theme"));
    search->setClearButtonEnabled(true);search->setMaximumWidth(244);
    search->addAction(studioSymbol(SearchIcon,palette().placeholderText().color()),QLineEdit::LeadingPosition);
    headingLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    catalogHead->addWidget(headingLabel,1);catalogHead->addWidget(importButton);catalogHead->addWidget(share);catalogHead->addSpacing(12);
    search->setMinimumHeight(36);catalogHead->addWidget(search);column->addLayout(catalogHead);
    // Fit complete rows above the fixed selection bar, even at fractional DPI.
    class CatalogScroll final : public QScrollArea {
    public:
        int tileHeight() const {
            const int h=viewport()->height();
            // The source is 2:1. Reserve space for its caption before choosing
            // how many complete rows fit. Use the outer width so the presence
            // of a vertical scroll bar cannot change this decision on resize.
            const int w=qMax(0,(width()-50)/3);
            const int rowStep=qBound(158, 56+qRound(w*.44), 300);
            const int rows=qMax(1,(h+6)/rowStep);
            return qBound(142,(h-10-(rows-1)*16)/rows,284);
        }
        void resizeEvent(QResizeEvent *event) override {
            QScrollArea::resizeEvent(event);
            if (!widget() || !widget()->layout()) return;
            auto *layout=widget()->layout();
            for (int i=0;i<layout->count();++i)
                if (auto *tile=layout->itemAt(i)->widget()) tile->setFixedHeight(tileHeight());
        }
    };
    auto *scroll=new CatalogScroll;scroll->setObjectName("catalogScroll");scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->verticalScrollBar()->setSingleStep(48);
    new Noctwade::SmoothWheel(scroll);
    auto *gridHost=new QWidget;gridHost->setObjectName("builtinThemes");
    auto *grid=new QGridLayout(gridHost);grid->setContentsMargins(2,2,12,8);
    grid->setHorizontalSpacing(18);grid->setVerticalSpacing(16);grid->setAlignment(Qt::AlignTop);
    for(int col=0;col<3;++col)grid->setColumnStretch(col,1);
    scroll->setWidget(gridHost);column->addWidget(scroll,1);
    auto *catalogFoot=new QFrame;catalogFoot->setObjectName("catalogFoot");
    auto *selectionBar=new QHBoxLayout(catalogFoot);selectionBar->setContentsMargins(0,14,10,14);selectionBar->setSpacing(12);
    auto *selectedName=lineLabel({},catalog);selectedName->setTextFormat(Qt::PlainText);
    auto *favorite=new QPushButton;favorite->setFixedSize(34,34);favorite->setStyleSheet("padding:0;font-size:18px;");favorite->setCheckable(true);favorite->setAccessibleName(tx("Favorites"));
    auto *erase=new QPushButton(tx("Delete"));auto *customize=new QPushButton(tx("Customize"));
    for(auto *b:{erase,customize,restore,importButton,share}) b->setMinimumHeight(34);
    auto *names=new QVBoxLayout;names->setSpacing(2);
    auto *detail=lineLabel({},catalog);detail->setObjectName("studioHint");
    selectedName->setStyleSheet("font-weight:600;font-size:15px");names->addWidget(selectedName);names->addWidget(detail);
    selectionBar->addWidget(favorite);selectionBar->addLayout(names,1);selectionBar->addWidget(erase);selectionBar->addWidget(customize);
    customize->setObjectName("studioCustomize");customize->setIcon(ThemedIcon("sliders-horizontal"));customize->setMinimumHeight(40);
    favorite->setStyleSheet("border:none;background:transparent;font-size:23px;color:palette(link);");
    column->addWidget(catalogFoot);
    auto *editorColumn=new QVBoxLayout(editor);editorColumn->setContentsMargins(0,0,0,0);editorColumn->setSpacing(0);
    auto *editorBar=new QHBoxLayout;editorBar->setContentsMargins(24,15,30,15);editorBar->setSpacing(10);
    auto *catalogBack=new QPushButton(tx("All themes"));flat(catalogBack);catalogBack->setObjectName("catalogBack");catalogBack->setIcon(studioSymbol(ArrowIcon,ink));
    auto *saveCopy=new QPushButton("Сохранить копию");saveCopy->setObjectName("studioCopy");saveCopy->setMinimumHeight(40);
    auto *previewLabel = lineLabel({},this);previewLabel->setStyleSheet("font-size:20px;font-weight:600;");
    previewLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    editorBar->addWidget(catalogBack);editorBar->addSpacing(14);editorBar->addWidget(previewLabel,1);
    for(auto *b:{undo,redo,restore,saveCopy})editorBar->addWidget(b);
    editorColumn->addLayout(editorBar);
    auto *divider=new QFrame;divider->setFixedHeight(1);divider->setStyleSheet("background:palette(midlight)");editorColumn->addWidget(divider);
    auto *content = new QHBoxLayout;content->setSpacing(0);editorColumn->addLayout(content,1);
    class ToolPane final : public QFrame {
    public:
        QFormLayout *styleForm=nullptr;
        void resizeEvent(QResizeEvent *) override {
            const bool low=height()<630;
            if(styleForm)styleForm->setVerticalSpacing(low?8:15);
            layout()->setContentsMargins(16,low?12:20,12,low?12:18);
            layout()->setSpacing(low?10:15);
        }
    };
    auto *tools=new ToolPane;tools->setObjectName("toolPane");tools->setMinimumWidth(330);tools->setMaximumWidth(440);content->addWidget(tools,34);
    auto *controls=new QVBoxLayout(tools);controls->setContentsMargins(24,24,20,22);controls->setSpacing(15);
    auto *segments=new QFrame;segments->setObjectName("studioSegments");controls->addWidget(segments);
    auto *segmentsRow=new QHBoxLayout(segments);segmentsRow->setContentsMargins(4,4,4,4);segmentsRow->setSpacing(3);
    auto *tabs = new QTabWidget(this);tabs->setObjectName("studioTabs");tabs->setMinimumWidth(279);tabs->tabBar()->hide();tabs->setDocumentMode(true);
    controls->addWidget(tabs,1);
    auto *arrange=new QPushButton("Макет окна");arrange->setObjectName("studioArrange");arrange->setIcon(studioSymbol(PanelIcon,ink));
    arrange->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E));arrange->setMinimumHeight(40);controls->addWidget(arrange);
    arrange->setToolTip(tx("Move and resize the main screen without connecting")+"  Ctrl+Shift+E");
    auto *previewColumn = new QVBoxLayout;previewColumn->setSpacing(0);content->addLayout(previewColumn,66);
    auto *demoHead = new QHBoxLayout;demoHead->setContentsMargins(28,16,24,8);
    auto *sampleLabel=new QLabel("Предпросмотр");sampleLabel->setObjectName("studioHint");demoHead->addWidget(sampleLabel,1);
    auto *expand=new QPushButton;expand->setObjectName("studioExpand");expand->setCheckable(true);flat(expand);expand->setIcon(studioSymbol(ExpandIcon,ink));
    expand->setToolTip("Развернуть предпросмотр");demoHead->addWidget(expand);
    connect(expand,&QPushButton::toggled,&connections,[=](bool on){
        PageTurn::from(editor,{});tools->setVisible(!on);expand->setToolTip(on?"Вернуть инструменты":"Развернуть предпросмотр");
    });
    auto *demoState=new PreviewSwitch(tx("Connected"));demoState->setObjectName("studioConnected");
    auto *preview = new QFrame(this);
    preview->setObjectName("studioPreview");
    preview->setMinimumWidth(280);
    previewColumn->addWidget(preview,1);
    auto *demo = new QVBoxLayout(preview);
    demo->addLayout(demoHead);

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
    canvas->setToolTip(dragTip);
    auto *foot=new QHBoxLayout;foot->setContentsMargins(28,4,30,20);
    auto *pause=new QPushButton("  Анимация");pause->setObjectName("studioPause");pause->setCheckable(true);flat(pause);pause->setIcon(studioSymbol(PauseIcon,ink));
    foot->addWidget(pause);foot->addStretch();foot->addWidget(demoState);demo->addLayout(foot);
    connect(pause,&QPushButton::toggled,&connections,[=](bool paused){
        canvas->setPreviewPaused(paused);pause->setText(paused?"  На паузе":"  Анимация");
        pause->setIcon(studioSymbol(paused?PlayIcon:PauseIcon,preview->palette().text().color()));
    });

    auto *note = lineLabel({},this);
    note->setObjectName("studioNote");

    root->addWidget(note);
    note->setContentsMargins(26,3,26,7);note->hide();
    auto *apply=new QPushButton("Применить");apply->setMinimumSize(117,40);apply->setObjectName("studioApply");
    selectionBar->addWidget(apply);
    auto *escape=new QShortcut(QKeySequence(Qt::Key_Escape),this);
    connect(escape,&QShortcut::activated,&connections,[=,this]{
        if(expand->isChecked())expand->click();else if(pages->currentWidget()==editor)catalogBack->click();else reject();
    });

    QList<Look> history{draft};
    int cursor = 0;
    QElapsedTimer lastChange;
    const QObject *lastField = nullptr;
    const auto refresh = [&] {
        const auto pal = NoctwadePalette(draft);
        undo->setEnabled(cursor>0);
        redo->setEnabled(cursor+1<history.size());
        selectedName->setText(draft.name);
        previewLabel->setText(draft.name);
        preview->setPalette(pal);
        const auto font = QFont(NoctwadeFontFamily(draft.font));
        demoButton->setFont(font);
        demoButton->setPalette(pal);
        const QColor active=pages->currentWidget()==editor ? draft.accent : accent;
        apply->setStyleSheet(QString("QPushButton{background:%1;color:%2;padding:7px 18px;font-size:15px;font-weight:600;border-radius:8px;border:none;} QPushButton:hover{background:%3;}").arg(active.name(),active.lightness()>144?"#101411":"#ffffff",active.darker(108).name()));
        demoState->setPalette(pal);
        pause->setIcon(studioSymbol(pause->isChecked()?PlayIcon:PauseIcon,pal.text().color()));
        expand->setIcon(studioSymbol(ExpandIcon,pal.text().color()));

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
            snapshot->setToolTip(tx("Choose a window size to check the layout. Click the preview to edit it."));
        }
        const auto css=QStringLiteral("#studioPreview {background:%1;border:none;} #studioPreview QLabel, #studioPreview QPushButton {color:%2;} #studioPreview QPushButton:hover {background:%3;}")
                .arg(bg,pal.text().color().name(),pal.mid().color().name());
        if (preview->styleSheet()!=css) preview->setStyleSheet(css);
        demo->setContentsMargins(0,0,0,0);
        if (connection->indexOf(canvas)!=(draft.statusBelow ? 0 : 2)) {
            connection->removeWidget(canvas);connection->insertWidget(draft.statusBelow ? 0 : 2,canvas,1);
        }
        demoStatus->setText(demoState->isChecked() ? QStringLiteral("●  Подключено") : QStringLiteral("○  Отключено"));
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
    const auto rememberEdit = [&](const QObject *field) {
        note->clear();note->hide();
        while (history.size()>cursor+1) history.removeLast();
        if (field && field==lastField && lastChange.isValid() && lastChange.elapsed()<700 && cursor>0) history[cursor]=draft;
        else {
            history.append(draft);
            if (history.size()>32) history.removeFirst();
            cursor = int(history.size()-1);
        }
        lastField = field;
        lastChange.start();
    };
    const auto changed = [&](const QObject *field=nullptr) {
        rememberEdit(field);
        refresh();
    };
    std::vector<std::function<void()>> fields;
    const auto page = [&](const QString &title) {
        auto *area = new QScrollArea(tabs);
        area->setFrameShape(QFrame::NoFrame);
        area->verticalScrollBar()->setSingleStep(30);new SmoothWheel(area);
        area->setWidgetResizable(true);
        auto *inner = new QWidget(area);
        auto *form = new QFormLayout(inner);
        form->setContentsMargins(2,16,10,18);
        form->setSizeConstraint(QLayout::SetNoConstraint);
        inner->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        form->setVerticalSpacing(12);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setRowWrapPolicy(QFormLayout::WrapAllRows);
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
        w->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        w->setMinimumContentsLength(1);
        w->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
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
        auto *slider = new StudioSlider;
        slider->setAccessibleName(label);
        slider->setRange(min,max);
        w->setAccessibleName(label);
        w->setButtonSymbols(QAbstractSpinBox::NoButtons);
        w->setAlignment(Qt::AlignCenter);
        w->setFixedWidth(84);
        w->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        w->setProperty("studioValue",true);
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
    const auto sectionTitle=[style](const QString &text,bool divider=true){
        if(divider){auto *line=new QFrame;line->setFixedHeight(1);line->setStyleSheet("background:palette(midlight);margin:0");style->addRow(line);}
        auto *l=new QLabel(text);l->setStyleSheet("font-size:17px;font-weight:600;padding:7px 0px;");style->addRow(l);
    };
    sectionTitle("Оформление",false);
    auto *basis=new QComboBox;basis->setObjectName("studioStyle");basis->addItems(presets());basis->setMinimumHeight(40);style->addRow(basis);
    fields.push_back([this,basis]{const QSignalBlocker block(basis);basis->setCurrentText(draft.base);});
    sectionTitle("Цвет акцента");
    auto *swatches = new QHBoxLayout;
    for (const auto *hex : {"#90e9d8","#d8ed98","#a1c9ff","#d2beff","#f0b4a4","#f6c68c","#e1e4eb"}) {
        auto *button = new QPushButton;
        button->setFixedSize(29,29);button->setToolTip(hex);button->setAccessibleName(hex);
        button->setStyleSheet(QStringLiteral("QPushButton{background:%1;border:2px solid transparent;border-radius:14px;padding:0;}QPushButton:hover{border-color:palette(text);}").arg(QLatin1String(hex)));
        fields.push_back([this,button,hex]{button->setIcon(draft.accent==QColor(hex)?studioSymbol(CheckIcon,QColor("#151919")):QIcon());});
        connect(button,&QPushButton::clicked,&connections,[&,hex] {
            draft.accent=QColor(hex);
            for (const auto &field : fields) field();
            changed();
        });
        swatches->addWidget(button);
    }
    swatches->setSpacing(9);swatches->addStretch(1);
    style->addRow(swatches);
    sectionTitle("Эффекты");
    auto *motion=new PreviewSwitch("Волны Signal");motion->setObjectName("studioEffect");style->addRow(motion);
    auto range=[&](QString text,int low,int high,QString id){
        auto *line=new QHBoxLayout;
        auto *caption=new QLabel(text);auto *value=new QLabel;
        line->addWidget(caption);line->addStretch();line->addWidget(value);style->addRow(line);
        auto *slider=new StudioSlider;slider->setAccessibleName(text);slider->setObjectName(id);
        slider->setProperty("valueLabel",QVariant::fromValue(value));
        slider->setRange(low,high);slider->setMinimumHeight(28);style->addRow(slider);
        connect(slider,&QSlider::valueChanged,value,[value](int next){value->setText(QString::number(next)+" %");});
        value->setText(QString::number(slider->value())+" %");return slider;
    };
    const int speedLabelRow=style->rowCount();
    auto *speed=range("Скорость",10,200,"studioSpeed");auto *strength=range("Интенсивность",0,100,"studioIntensity");
    tools->styleForm=style;style->setVerticalSpacing(15);
    auto *bg = page(tx("Background"));
    auto *sceneChoice = choice(bg,tx("Scene"),&Look::scene,{tx("Moonlit mountains"),tx("Solid color"),tx("Grid"),tx("Dot-matrix world map"),tx("CRT scanlines"),tx("Custom image"),tx("Violet orbit"),tx("Ink mountains"),tx("Sunset city"),tx("Northern lights"),tx("Moonlit lake")});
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
    auto *effect = choice(bg,tx("Effect"),&Look::effect,{tx("No effect"),tx("Stardust"),tx("Snow"),tx("Rain"),tx("Scanlines"),tx("Shooting stars"),tx("Signal waves")});
    auto *waveSpeed = number(bg,tx("Wave speed"),&Look::waveSpeed,10,200,"%");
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
    auto *simpleSwitches=toggle(layout,tx("Minimal switches"),&Look::simpleSwitches);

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
        bg->setRowVisible(waveSpeed->property("formRow").toInt(),draft.effect==Waves);
        intensity->setEnabled(draft.effect!=NoEffect); syncSlider(intensity);
        layout->setRowVisible(simpleSwitches,!draft.sidebar);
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
    choice(power,tx("Shape"),&Look::shape,{tx("Square"),tx("Soft square"),tx("Circle"),tx("Terminal command"),tx("Moon"),tx("Capsule"),tx("Hexagon"),tx("Sun"),tx("Machined dial"),tx("Eclipse")});
    const auto picker=[&](QFormLayout *form,int Look::*member,const QStringList &names,int columns,bool clocks) {
        auto *grid=new QGridLayout;grid->setSpacing(6);form->addRow(grid);
        for(int i=0;i<names.size();++i) {
            auto *tile=new QToolButton;tile->setText(names[i]);tile->setAccessibleName(names[i]);tile->setToolTip(names[i]);
            tile->setCheckable(true);tile->setCursor(Qt::PointingHandCursor);
            tile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            tile->setToolButtonStyle(clocks ? Qt::ToolButtonTextUnderIcon : Qt::ToolButtonIconOnly);
            tile->setStyleSheet("QToolButton{padding:0;}");
            tile->setFixedHeight(clocks?70:42);
            const QSize extent=clocks ? QSize(108,32) : QSize(28,28);
            tile->setIconSize(extent); grid->addWidget(tile,i/columns,i%columns);
            const auto render=[=,this]{
                QPixmap image(extent*2);image.fill(Qt::transparent);image.setDevicePixelRatio(2);
                QPainter pen(&image);pen.setRenderHint(QPainter::Antialiasing);
                const bool on=draft.*member==i;
                const auto color=on ? accent : palette().text().color();
                if(clocks) SessionDial::draw(pen,QRect({},extent),"01:28:46",i,22,color,color);
                else {pen.translate(14,14);StartStopButton::drawSymbol(pen,i,9,color);}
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
    auto *colors=page("Цвета и шрифт");
    edit(colors,tx("Theme name"),&Look::name,48);
    color(colors,tx("Window"),&Look::window);
    color(colors,tx("Panels"),&Look::surface);
    color(colors,tx("Accent"),&Look::accent);
    color(colors,tx("Text"),&Look::text);
    color(colors,tx("Secondary text"),&Look::muted);
    choice(colors,tx("Typeface"),&Look::font,{tx("Sans serif"),tx("Monospace"),tx("Serif")});
    number(colors,tx("Corner radius"),&Look::radius,0,16," px");

    // Keep the advanced panels addressable for drag-and-drop and keyboard use.
    auto *toolGroup=new QButtonGroup(segments);
    for(int id:{0,3,5}){
        auto *b=new QPushButton(tabs->tabText(id));b->setCheckable(true);b->setObjectName("tool"+QString::number(id));
        toolGroup->addButton(b,id);segmentsRow->addWidget(b,1);
    }
    auto *more=new QPushButton(studioSymbol(MoreIcon,ink),{});more->setToolTip("Ещё");more->setAccessibleName("Другие параметры");more->setFixedWidth(40);
    more->setObjectName("studioMore");more->setCheckable(true);toolGroup->addButton(more,7);segmentsRow->addWidget(more);
    auto *options=new QMenu(more);more->setMenu(options);more->setStyleSheet("QPushButton::menu-indicator{width:0px;}");
    auto goTool=[tabs](int i){
        if(tabs->currentIndex()==i)return;
        tabs->setCurrentIndex(i);
    };
    for(int i:{1,2,4,6})options->addAction(tabs->tabText(i),tabs,[goTool,i]{goTool(i);});
    connect(toolGroup,&QButtonGroup::idClicked,tabs,[goTool](int id){if(id!=7)goTool(id);});
    auto markTool=[=](int id){
        auto *b=toolGroup->button(id);(b?b:more)->setChecked(true);
        more->setToolTip(b?QString("Ещё"):tabs->tabText(id));
    };
    connect(tabs,&QTabWidget::currentChanged,tabs,markTool);markTool(0);
    int lastEffect=Stardust;
    const auto syncEffects=[&]{
        if(draft.effect!=NoEffect)lastEffect=draft.effect;
        const QSignalBlocker guard(motion);
        motion->setPalette(NoctwadePalette(draft));motion->setChecked(draft.effect!=NoEffect);
        motion->setText(draft.base=="Signal"?"Волны Signal":draft.effect==NoEffect?"Добавить эффект":effect->currentText());
        const QSignalBlocker syncStrength(strength),syncSpeed(speed);
        style->setRowVisible(speedLabelRow,draft.effect==Waves);
        style->setRowVisible(speedLabelRow+1,draft.effect==Waves);
        const auto sliderPalette=NoctwadePalette(draft);
        for(auto *bar:tabs->findChildren<QSlider*>())bar->setPalette(sliderPalette);
        speed->setValue(draft.waveSpeed);strength->setValue(draft.effect==NoEffect?0:draft.intensity);
        for(auto *bar:{speed,strength})
            bar->property("valueLabel").value<QLabel*>()->setText(QString::number(bar->value())+" %");
    };
    fields.push_back(syncEffects);
    connect(motion,&QCheckBox::toggled,&connections,[&](bool on){
        effect->setCurrentIndex(!on?int(NoEffect):draft.base=="Signal"?int(Waves):lastEffect);syncEffects();
    });
    connect(effect,&QComboBox::currentIndexChanged,&connections,syncEffects);
    connect(speed,&QSlider::valueChanged,waveSpeed,&QSpinBox::setValue);
    connect(strength,&QSlider::valueChanged,&connections,[&](int value){
        if(draft.effect==NoEffect && value>0) motion->setChecked(true);
        intensity->setValue(value);
        strength->setValue(value);
    });
    connect(waveSpeed,&QSpinBox::valueChanged,speed,&QSlider::setValue);
    connect(intensity,&QSpinBox::valueChanged,strength,&QSlider::setValue);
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
    flags->addWidget(hideLayer); flags->addWidget(lockLayer); flags->addWidget(addShadow);flags->addStretch(1);
    characters->addRow(duplicate);
    characters->addRow(flags);
    auto *lettering = new QLineEdit;
    lettering->setMaxLength(80);
    addText->setObjectName("studioAddText");
    lettering->setPlaceholderText(tx("Your text"));
    characters->addRow(lettering);
    auto *textStyle = new QWidget;
    auto *textLine = new QVBoxLayout(textStyle);
    textLine->setContentsMargins(0,0,0,0);
    auto *typeface = new QComboBox;
    typeface->addItems({tx("Sans serif"),tx("Monospace"),tx("Serif")});
    auto *tint = new QPushButton;
    typeface->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    typeface->setMinimumContentsLength(1);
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
    const auto replaceDraft = [&] {
        rememberEdit(nullptr);
        reload();
    };
    connect(undo,&QPushButton::clicked,&connections,[&] {
        if (cursor<=0) return;
        draft=history.at(--cursor); note->clear(); reload();
    });
    connect(redo,&QPushButton::clicked,&connections,[&] {
        if (cursor+1>=history.size()) return;
        draft=history.at(++cursor); note->clear(); reload();
    });
    connect(restore,&QPushButton::clicked,&connections,[&] { draft=preset(draft.base); replaceDraft(); });
    connect(bgFile,&QPushButton::clicked,&connections,[&] {
        if (!chooseArt(draft.background)) return;
        draft.scene=Image; draft.focus={50,50}; draft.zoom=100;
        replaceDraft();
    });
    connect(bgClear,&QPushButton::clicked,&connections,[&] {
        draft.background={};
        if (draft.scene==Image) draft.scene=Solid;
        replaceDraft();
    });
    QTimer tick; tick.setInterval(1000);
    QElapsedTimer demoClock;
    const auto showTime=[&] {
        const auto t=1249+demoClock.elapsed()/1000;
        dialView->setText(QStringLiteral("%1:%2:%3").arg(t/3600,2,10,QChar('0')).arg(t/60%60,2,10,QChar('0')).arg(t%60,2,10,QChar('0')));
    };
    connect(&tick,&QTimer::timeout,&connections,showTime);
    connect(demoState,&QCheckBox::toggled,&connections,[&](bool on){
        if(on){demoClock.start();showTime();tick.start();demoButton->setProperty("sessionOrigin",demoClock.msecsSinceReference()-1249000);}
        else {tick.stop();demoButton->setProperty("sessionOrigin",QVariant());}
        refresh();
    });
    const QDir shelf(QFileInfo(activeLookPath()).absoluteDir().filePath("themes"));
    const QDir imports(shelf.filePath("imported"));
    QSettings catalogIndex(shelf.filePath("catalog.ini"),QSettings::IniFormat);
    auto favorites=catalogIndex.value("favorites").toStringList();
    auto recent=catalogIndex.value("recent").toStringList();
    for (auto *ids : {&favorites, &recent}) {
        for (auto &id : *ids) id=canonicalTheme(id);
        ids->removeDuplicates();
    }
    QString selected=draft.name==draft.base ? draft.base : QString();
    connect(basis,&QComboBox::activated,&connections,[&](int){
        const auto id=basis->currentText();if(id==draft.base)return;
        auto next=preset(id);
        if(QDir::isAbsolutePath(selected))next.name=draft.name;else selected=id;
        PageTurn::from(preview,{});draft=std::move(next);replaceDraft();
    });
    const auto remember=[&] {
        recent.removeAll(selected);recent.prepend(selected);recent=recent.mid(0,12);
        catalogIndex.setValue("recent",recent);
    };
    const auto switchPage=[&](QWidget *page) {
        if (pages->currentWidget()==page) return;
        PageTurn::from(pages,{page==catalog?7:-7,0}); pages->setCurrentWidget(page);
        if(page==catalog) {
            expand->setChecked(false);
            if (draft.name==draft.base && isPreset(draft.base)) selected=draft.base;
            selectionBar->addWidget(apply);
        }
        else editorBar->addWidget(apply);
        apply->show();refresh();
    };
    const auto files=[](const QDir &dir) {return dir.entryList({"nw-*.nwtheme"},QDir::Files|QDir::NoSymLinks,QDir::Time);};
    const auto syncSelection=[&] {
        selectedName->setText(draft.name);
        detail->setText(sameLook(draft,original)?"Текущая тема":!QDir::isAbsolutePath(selected)?"Встроенная тема":
            QFileInfo(selected).absolutePath()==imports.absolutePath()?"Импортированная тема":"Моя тема");
        erase->setVisible(QDir::isAbsolutePath(selected));
        favorite->setEnabled(!selected.isEmpty());
        favorite->setChecked(favorites.contains(selected));
        favorite->setIcon(studioSymbol(StarIcon,favorite->isChecked()?accent:ink));
    };
    const auto rebuild=[&](bool reveal) {
        while(auto *entry=grid->takeAt(0)) {
            if (auto *w=entry->widget()) {w->hide();w->deleteLater();}
            delete entry;
        }
        auto all=presets(); QStringList mine,external;
        for (const auto &file:files(shelf)) mine<<shelf.filePath(file);
        for (const auto &file:files(imports)) external<<imports.filePath(file);
        all+=mine;all+=external;
        folders->button(ImportedThemes)->setVisible(!external.isEmpty());
        if (external.isEmpty() && folders->checkedId()==ImportedThemes) folders->button(AllThemes)->setChecked(true);
        const auto active=folders->checkedId();
        headingLabel->setText(titles.at(active));
        for (auto *list:{&recent,&favorites}) list->removeIf([&](const QString &id){return !all.contains(id);});
        const QList<QStringList> groups{all,recent,favorites,mine,external};
        for(int i=0;i<groups.size();++i)
            folders->button(i)->findChild<QLabel*>("folderCount")->setText(QString::number(groups.at(i).size()));
        int count=0;
        const auto query=search->text().trimmed();
        auto *choices=new QButtonGroup(gridHost);
        for (const auto &id:groups.at(active)) {
            const bool local=QDir::isAbsolutePath(id);
            const auto name=local ? themeName(id) : id;
            if (!name.contains(query,Qt::CaseInsensitive)) continue;
            auto *tile=new PresetTile(name,local ? Look{} : preset(id),gridHost,local ? id : QString());
            if (!count) choices->setParent(tile);
            choices->addButton(tile);tile->setChecked(id==selected);
            tile->setFixedHeight(scroll->tileHeight());
            grid->addWidget(tile,count/3,count%3);++count;
            if (reveal && id==selected) QTimer::singleShot(0,tile,[scroll,tile]{scroll->ensureWidgetVisible(tile,0,12);});
            connect(tile,&QAbstractButton::clicked,&connections,[&,id,local,tile,choices]{
                Look next;
                if (local && !readLook(id,next)) {
                    choices->setExclusive(false);tile->setChecked(false);choices->setExclusive(true);
                    QMessageBox::warning(this,tx("Theme not loaded"),tx("The file is invalid, too large, or uses an unsupported theme version."));return;
                }
                if (!local) next=preset(id);
                selected=id;remember();draft=std::move(next);replaceDraft();syncSelection();
                folders->button(RecentThemes)->findChild<QLabel*>("folderCount")->setText(QString::number(recent.size()));
            });
        }
        if (!count) {
            delete choices;
            auto *empty=new QLabel(tx("No themes here")); empty->setAlignment(Qt::AlignCenter);empty->setMinimumHeight(140);
            grid->addWidget(empty,0,0,1,3);
        }
        syncSelection();scroll->verticalScrollBar()->setValue(0);
    };
    const auto openFolder=[&](int folder) {
        const QSignalBlocker block(search);search->clear();folders->button(folder)->setChecked(true);
        switchPage(catalog);rebuild(true);
    };
    connect(folders,&QButtonGroup::idClicked,&connections,[&](int folder){openFolder(folder);});
    connect(search,&QLineEdit::textChanged,&connections,[&]{rebuild(false);});
    connect(customize,&QPushButton::clicked,&connections,[&]{tabs->setCurrentIndex(0);demoState->setChecked(true);switchPage(editor);});
    connect(catalogBack,&QPushButton::clicked,&connections,[&]{switchPage(catalog);rebuild(true);});
    connect(favorite,&QPushButton::clicked,&connections,[&](bool on){
        favorites.removeAll(selected); if(on)favorites.prepend(selected);
        catalogIndex.setValue("favorites",favorites);
        if(folders->checkedId()==FavoriteThemes) rebuild(false);
        else {syncSelection(); folders->button(FavoriteThemes)->findChild<QLabel*>("folderCount")->setText(QString::number(favorites.size()));}
    });
    const auto load = [&](const QString &path) {
        Look imported;
        if (!readLook(path,imported)) {
            QMessageBox::warning(this,tx("Theme not loaded"),tx("The file is invalid, too large, or uses an unsupported theme version."));
            return;
        }
        const auto saved=addImport(imports,imported);
        if (saved.isEmpty()) {QMessageBox::warning(this,tx("Theme not saved"),tx("Could not write the theme file."));return;}
        selected=saved;remember();draft=std::move(imported);replaceDraft();openFolder(ImportedThemes);
        note->show();note->setText(tx("Added to Imported"));
    };
    canvas->dropFile = [&](const QString &path) {
        if (path.endsWith(".nwtheme",Qt::CaseInsensitive)) { load(path); return; }
        Art art;
        if (!readArtFile(path,art)) {
            QMessageBox::warning(this,tx("Image not loaded"),tx("Use a PNG or JPEG up to 2 MB, 4096 px per side and 8 megapixels."));
            return;
        }
        if (tabs->currentIndex()==4) {
            if (draft.layers.size()>=MaxLayers) { note->show();note->setText(tx("Six layers already in use")); return; }
            Layer layer;
            layer.art=art; layer.name=QFileInfo(path).completeBaseName().left(48);
            addLayer(std::move(layer));
        } else {
            draft.background=art; draft.scene=Image; draft.zoom=100; draft.focus={50,50};
            tabs->setCurrentIndex(1);
            replaceDraft();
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
        if (save(path,shared)) {note->show();note->setText(tx("Exported: %1").arg(QFileInfo(path).fileName()));}
    });
    const auto storeCopy = [&](QWidget *owner,const Look &source) {
        bool ok=false;
        const auto name=QInputDialog::getText(owner,tx("Save to My themes"),tx("Theme name"),QLineEdit::Normal,source.name,&ok).trimmed();
        if (!ok || name.isEmpty()) return false;
        if (name.size()>48 || name.toUtf8().size()>116) {
            QMessageBox::warning(owner,tx("Theme not saved"),tx("Choose a shorter name.")); return false;
        }
        const auto file=themeFile(name);
        if (shelf.exists(file) && QMessageBox::question(owner,tx("My themes"),tx("Replace existing theme?"))!=QMessageBox::Yes) return false;
        auto copy=source; copy.name=name;
        if (!QDir().mkpath(shelf.absolutePath()) || !writeLook(shelf.filePath(file),copy)) {
            QMessageBox::warning(owner,tx("Theme not saved"),tx("Could not write the theme file.")); return false;
        }
        if (owner==this && draft.name!=name) { draft=copy; replaceDraft(); }
        note->show();note->setText(tx("Saved to My themes"));
        return true;
    };

    connect(saveCopy,&QPushButton::clicked,&connections,[&] {
        if(!storeCopy(this,draft))return;
        selected=shelf.filePath(themeFile(draft.name));remember();openFolder(MyThemes);
    });
    connect(create,&QPushButton::clicked,&connections,[&]{
        auto copy=draft;copy.name=tx("New theme");
        if(!storeCopy(this,copy))return;
        selected=shelf.filePath(themeFile(draft.name));remember();folders->button(MyThemes)->setChecked(true);
        switchPage(editor);tabs->setCurrentIndex(0);
    });
    create->setToolTip(tx("Start a new theme from the current design"));
    connect(erase,&QPushButton::clicked,&connections,[&]{
        if(!QDir::isAbsolutePath(selected) || QMessageBox::question(this,tx("Delete"),tx("Delete this saved theme?")+"  "+themeName(selected))!=QMessageBox::Yes)return;
        if(!QFile::remove(selected)) {QMessageBox::warning(this,tx("Delete"),tx("Could not delete the theme."));return;}
        favorites.removeAll(selected);recent.removeAll(selected);catalogIndex.setValue("favorites",favorites);catalogIndex.setValue("recent",recent);
        selected.clear();rebuild(false);
    });
    connect(apply,&QPushButton::clicked,&connections,[&] {
        if (!save(activeLookPath(),draft)) return;
        setCustomLook(draft);
        accept();
    });

    connect(arrange,&QPushButton::clicked,&connections,[&] {
        auto next=draft;
        const auto result=arrangeWindow(this,next,demoState->isChecked(),targetSize(),storeCopy);

        if (result==ArrangeResult::Cancel) return;
        draft=std::move(next); replaceDraft();
        if (result==ArrangeResult::Apply) apply->click();
    });
    rebuild(false);
    if(layoutFirst) switchPage(editor);
    if (layoutFirst) QTimer::singleShot(0,arrange,&QPushButton::click);
    for (auto *button : findChildren<QPushButton *>()) {button->setAutoDefault(false);button->setCursor(Qt::PointingHandCursor);}
    reload();
    int result;
    auto *backHome=new QPushButton("  Главное окно");backHome->setObjectName("studioBack");backHome->setIcon(studioSymbol(ArrowIcon,ink));
    rail->insertWidget(0,backHome);connect(backHome,&QPushButton::clicked,this,&QDialog::reject);
    styleChoices(this);
    if (isWindow()) result=exec();
    else {
        // edit() owns the draft and its bindings until the embedded page closes.
        QEventLoop loop;
        connect(this,&QDialog::finished,&loop,&QEventLoop::quit);
        connect(qApp,&QCoreApplication::aboutToQuit,&loop,&QEventLoop::quit);
        show();
        Noctwade::PageTurn::raiseOver(parentWidget());
        loop.exec();result=this->result();
    }
    canvas->select = {};
    canvas->moveItem = {};
    canvas->scaleItem = {};
    canvas->endGesture = {};
    canvas->dropFile = {};
    return result;
}
