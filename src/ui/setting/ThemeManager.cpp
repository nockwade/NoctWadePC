#include "include/ui/utils/ThemedIcon.hpp"
#include <QStyle>
#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QColor>
#include <QMap>
#include <QPainter>
#include <QProxyStyle>
#include <QMenu>
#include <QStyleOption>

class ClientStyle final : public QProxyStyle {
public:
    using QProxyStyle::QProxyStyle;
    void polish(QWidget *widget) override {
        if (qobject_cast<QMenu *>(widget)) widget->setAttribute(Qt::WA_TranslucentBackground);
        QProxyStyle::polish(widget);
    }
    void drawPrimitive(PrimitiveElement element, const QStyleOption *opt, QPainter *p,
                       const QWidget *widget) const override {
        if (element != PE_IndicatorCheckBox) return QProxyStyle::drawPrimitive(element,opt,p,widget);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const auto &pal=opt->palette;
        if (!(opt->state & State_Enabled)) p->setOpacity(.5);
        p->setPen(QPen((opt->state & (State_MouseOver|State_HasFocus)) ? pal.link() : pal.placeholderText(),1.2));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(QRectF(opt->rect).adjusted(.7,.7,-.7,-.7),3.5,3.5);
        p->translate(QRectF(opt->rect).center());
        p->setPen(QPen(pal.text(),1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if (opt->state & State_NoChange) p->drawLine(-4,0,4,0);
        else if (opt->state & State_On) p->drawPolyline(QPolygonF{{-4,0},{-1,3},{4,-3}});
        p->restore();
    }
};
#include <QScopedValueRollback>
#include <QStyleFactory>
#include <QStyleOptionViewItem>
#include <QStyleHints>
#include <QTableView>

#ifdef Q_OS_MACOS
#include <QEvent>
#include <QFormLayout>
#include <QWidget>
#endif

#include <algorithm>
#include <cmath>

#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/setting/NoctwadeLook.hpp"

#include <QGlobalStatic>

Q_GLOBAL_STATIC(ThemeManager, themeManagerInstance)

ThemeManager *themeManager() {
    return themeManagerInstance();
}

extern QString ReadFileText(const QString &path);

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
namespace {
    // windows11 fills each selected cell of a striped table as an accent button, under black text on a dark palette;
    // a selected row gets one soft band in the view's own text colour instead.
    // Qt 6.12.1 also marks every cell of a selected row and insets all table text to clear the mark;
    // tables keep the 6.12.0 look, without either (#2184).
    class Windows11TableStyle : public QProxyStyle {
    public:
        using QProxyStyle::QProxyStyle;

        void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override {
            const auto *cell = element == CE_ItemViewItem ? qstyleoption_cast<const QStyleOptionViewItem *>(option) : nullptr;
            if (cell && cell->state & State_Selected && qobject_cast<const QTableView *>(widget) && themeManager()->softTableSelection()) {
                QStyleOptionViewItem plain(*cell);
                plain.state &= ~(State_Selected | State_MouseOver);
                // The row's own fill goes under the band, and the style must not repaint it over the band.
                QProxyStyle::drawPrimitive(PE_PanelItemViewItem, &plain, painter, widget);
                painter->fillRect(cell->rect, SoftSelectionFill(*cell));
                plain.backgroundBrush = Qt::NoBrush;
                const QPalette::ColorGroup group = !(cell->state & State_Enabled) ? QPalette::Disabled
                                                   : cell->state & State_Active   ? QPalette::Active
                                                                                  : QPalette::Inactive;
                plain.palette.setColor(QPalette::Text, widget->palette().color(group, QPalette::Text));
                QProxyStyle::drawControl(element, &plain, painter, widget);
                return;
            }
            QProxyStyle::drawControl(element, option, painter, widget);
        }

#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 1)
        QRect subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget) const override {
            const bool cellPart = element == SE_ItemViewItemText || element == SE_ItemViewItemDecoration || element == SE_ItemViewItemCheckIndicator;
            // The inset keys on the widget argument, while the cell layout itself reads the option's widget.
            if (cellPart && qobject_cast<const QTableView *>(widget)) return QProxyStyle::subElementRect(element, option, nullptr);
            return QProxyStyle::subElementRect(element, option, widget);
        }

        void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override {
            if (element == PE_PanelItemViewRow && option->state & State_Selected && qobject_cast<const QTableView *>(widget)) {
                if (const auto *cell = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
                    QStyleOptionViewItem unmarked(*cell);
                    unmarked.state &= ~State_Selected;
                    QProxyStyle::drawPrimitive(element, &unmarked, painter, widget);
                    return;
                }
            }
            QProxyStyle::drawPrimitive(element, option, painter, widget);
        }
#endif
    };
}
#endif

struct ThemeColors {
    QColor window, windowText;
    QColor base, alternateBase;
    QColor text;
    QColor button, buttonText;
    QColor brightText;
    QColor highlight, highlightedText;
    QColor link;            // also the running row's header mark
    QColor tooltipBase, tooltipText;
    QColor placeholder;
    QColor disabledText;
    QColor runningRow;      // between the sheet's row stripes and its selection fill
};

static QPalette buildThemePalette(const ThemeColors &c) {
    QPalette p;

    const auto setAll = [&](QPalette::ColorRole role, const QColor &col) {
        p.setColor(QPalette::Active, role, col);
        p.setColor(QPalette::Inactive, role, col);
        p.setColor(QPalette::Disabled, role, col);
    };

    setAll(QPalette::Window,          c.window);
    setAll(QPalette::WindowText,      c.windowText);
    setAll(QPalette::Base,            c.base);
    setAll(QPalette::AlternateBase,   c.alternateBase);
    setAll(QPalette::Text,            c.text);
    setAll(QPalette::Button,          c.button);
    setAll(QPalette::ButtonText,      c.buttonText);
    setAll(QPalette::BrightText,      c.brightText);
    setAll(QPalette::ToolTipBase,     c.tooltipBase);
    setAll(QPalette::ToolTipText,     c.tooltipText);
    setAll(QPalette::Highlight,       c.highlight);
    setAll(QPalette::HighlightedText, c.highlightedText);
    setAll(QPalette::Link,            c.link);
    setAll(QPalette::LinkVisited,     c.link);
    setAll(QPalette::PlaceholderText, c.placeholder);

    // Frames and bevels the stylesheet doesn't cover fall back to Qt's light defaults otherwise.
    setAll(QPalette::Light,    c.button.lighter(130));
    setAll(QPalette::Midlight, c.button.lighter(115));
    setAll(QPalette::Mid,      c.button.darker(130));
    setAll(QPalette::Dark,     c.button.darker(160));
    setAll(QPalette::Shadow,   c.window.darker(180));

    // Must follow setAll(), which wrote the Disabled group too.
    p.setColor(QPalette::Disabled, QPalette::WindowText,      c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text,            c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText,      c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, c.disabledText);
    p.setColor(QPalette::Disabled, QPalette::Link,            c.disabledText);

    return p;
}

// The keys define "custom theme".
static const QMap<QString, ThemeColors> &customThemes() {
    static const QMap<QString, ThemeColors> themes = [] {
        QMap<QString, ThemeColors> m;

        m["flatgray"] = {
            .window = "#FFFFFF", .windowText = "#57595B",
            .base = "#FFFFFF", .alternateBase = "#F6F6F6",
            .text = "#57595B",
            .button = "#F2F2F2", .buttonText = "#57595B",
            .brightText = "#FFFFFF",
            .highlight = "#D6D6D6", .highlightedText = "#2D2F31",
            .link = "#2A6CB0",
            .tooltipBase = "#FFFFFF", .tooltipText = "#57595B",
            .placeholder = "#9AA0A6", .disabledText = "#B0B0B0",
            .runningRow = "#CADAEB",
        };

        m["lightblue"] = {
            .window = "#EAF7FF", .windowText = "#386487",
            .base = "#FFFFFF", .alternateBase = "#DAEFFF",
            .text = "#386487",
            .button = "#DEF0FE", .buttonText = "#386487",
            .brightText = "#FFFFFF",
            .highlight = "#C0DCF2", .highlightedText = "#1B3B57",
            .link = "#1D6FB8",
            .tooltipBase = "#EAF7FF", .tooltipText = "#386487",
            .placeholder = "#7F9DB5", .disabledText = "#A6BCCE",
            .runningRow = "#B7D5ED",
        };

        m["softpink"] = {
            .window = "#FFF0FB", .windowText = "#883983",
            .base = "#FFFFFF", .alternateBase = "#FBDDF5",
            .text = "#883983",
            .button = "#FCE1F6", .buttonText = "#883983",
            .brightText = "#FFFFFF",
            .highlight = "#F1C1E7", .highlightedText = "#5A2456",
            .link = "#B92BA6",
            .tooltipBase = "#FFF0FB", .tooltipText = "#883983",
            .placeholder = "#C08BBA", .disabledText = "#CBA6C6",
            .runningRow = "#EEBFE6",
        };

        m["blacksoft"] = {
            .window = "#444444", .windowText = "#DCDCDC",
            .base = "#444444", .alternateBase = "#525252",
            .text = "#DCDCDC",
            .button = "#484848", .buttonText = "#DCDCDC",
            .brightText = "#FFFFFF",
            .highlight = "#646464", .highlightedText = "#FFFFFF",
            .link = "#5AB0FF",
            .tooltipBase = "#484848", .tooltipText = "#DCDCDC",
            .placeholder = "#9A9A9A", .disabledText = "#808080",
            .runningRow = "#4B647C",
        };

        // Mirrors the bundled darkstyle.qss.
        m["qdarkstyle"] = {
            .window = "#19232D", .windowText = "#DFE1E2",
            .base = "#19232D", .alternateBase = "#37414F",
            .text = "#DFE1E2",
            .button = "#455364", .buttonText = "#DFE1E2",
            .brightText = "#FFFFFF",
            .highlight = "#346792", .highlightedText = "#DFE1E2",
            .link = "#6FC0FF",
            .tooltipBase = "#346792", .tooltipText = "#DFE1E2",
            .placeholder = "#9DA9B5", .disabledText = "#788D9C",
            .runningRow = "#2E4A62",
        };

        return m;
    }();
    return themes;
}

static double relLuminance(const QColor &c) {
    const auto channel = [](double v) {
        v /= 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.red()) + 0.7152 * channel(c.green()) + 0.0722 * channel(c.blue());
}

static double contrastRatio(const QColor &a, const QColor &b) {
    const double la = relLuminance(a), lb = relLuminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

static QColor blendToward(const QColor &from, const QColor &to, double keep) {
    return QColor::fromRgbF(from.redF()   * keep + to.redF()   * (1 - keep),
                            from.greenF() * keep + to.greenF() * (1 - keep),
                            from.blueF()  * keep + to.blueF()  * (1 - keep));
}

// Walks HSL lightness away from `surface` until the ratio is met; hue and saturation survive.
static QColor separate(QColor c, const QColor &surface, double target) {
    const int dir = relLuminance(surface) > 0.5 ? -1 : 1;
    for (int i = 0; i < 24 && contrastRatio(c, surface) < target; ++i) {
        int h, s, l, a;
        c.getHsl(&h, &s, &l, &a);
        const int next = qBound(0, l + dir * 10, 255);
        if (next == l) break;
        c.setHsl(h < 0 ? 0 : h, s, next, a); // getHsl reports -1 for achromatic; s is 0 there anyway
    }
    return c;
}

QColor ContrastSeparated(const QColor &color, const QColor &surface, double ratio) {
    return separate(color, surface, ratio);
}

QColor MutedTint(int hue, const QColor &surface) {
    const QColor muted = QColor::fromHslF(static_cast<float>(qMax(0, hue) % 360) / 360.0f, 0.38f, surface.lightnessF() < 0.5f ? 0.68f : 0.42f);
    return separate(muted, surface, 3.0);
}

QColor SoftSelectionFill(const QStyleOptionViewItem &option) {
    const QPalette::ColorGroup group = !(option.state & QStyle::State_Enabled) ? QPalette::Disabled
                                       : option.state & QStyle::State_Active   ? QPalette::Active
                                                                               : QPalette::Inactive;
    QColor fill = option.palette.color(group, QPalette::Highlight);
    fill.setAlphaF(option.palette.color(QPalette::Base).lightnessF() < 0.5f ? 0.30f : 0.22f);
    return fill;
}

static QColor paletteAccent(const QPalette &pal) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    return pal.color(QPalette::Active, QPalette::Accent);
#else
    return pal.color(QPalette::Active, QPalette::Highlight);
#endif
}

// Prefers a surface the theme already defines, so the chip looks native to it; falls back to
// stepping the window itself and mixing in a trace of accent.
static QColor selectedFill(const QPalette &pal, const QColor &surface, const QColor &onSurface,
                           const QColor &accent) {
    for (const auto role : {QPalette::AlternateBase, QPalette::Base, QPalette::Button, QPalette::Midlight}) {
        const QColor c = pal.color(QPalette::Active, role);
        if (contrastRatio(c, surface) >= 1.35 && contrastRatio(onSurface, c) >= 4.5) return c;
    }
    return blendToward(accent, separate(surface, surface, 1.5), 0.22);
}

static ThemeTokens resolveTokens(const QPalette &pal) {
    ThemeTokens t;
    t.surface   = pal.color(QPalette::Active, QPalette::Window);
    t.onSurface = pal.color(QPalette::Active, QPalette::WindowText);

    t.accent  = separate(paletteAccent(pal), t.surface, 3.0);
    t.muted   = separate(blendToward(t.onSurface, t.surface, 0.62), t.surface, 4.0);
    t.tag     = separate(QColor(0xFB, 0x72, 0x99), t.surface, 4.0);
    t.danger  = separate(QColor(0xC6, 0x28, 0x28), t.surface, 4.5);
    // 4.5 would darken it to brown on a light surface; 3.0 keeps it reading as yellow.
    t.warning = separate(QColor(0xE0, 0x9B, 0x1A), t.surface, 3.0);
    t.success = separate(QColor(0x2E, 0x7D, 0x32), t.surface, 4.5);
    t.info    = separate(QColor(0x32, 0x99, 0xFF), t.surface, 4.0);
    const std::array<QColor, 5> series{QColor(0x2A, 0x78, 0xD6), QColor(0xEB, 0x68, 0x34), QColor(0x1B, 0xAF, 0x7A),
                                       QColor(0xE0, 0x69, 0x9A), QColor(0x5B, 0x4B, 0xC4)};
    for (size_t i = 0; i < series.size(); ++i) t.chartSeries[i] = separate(series[i], t.surface, 3.0);
    t.chartContext = separate(QColor(0x7D, 0x87, 0x96), t.surface, 3.0);
    t.pinnedRow = t.success;
    t.pinnedRow.setAlphaF(0.14f);
    return t;
}

static QColor over(const QColor &top, const QColor &bottom) {
    return top.alpha() == 255 ? top : blendToward(top, bottom, top.alphaF());
}

static RowTextColors readableOn(const ThemeTokens &t, std::initializer_list<QColor> rows) {
    const auto walk = [rows](QColor c) {
        for (const QColor &row : rows) c = separate(c, row, 4.5);
        return c;
    };
    return {walk(t.success), walk(t.warning), walk(t.danger), walk(t.muted), walk(t.info)};
}

// Each kind of row gets its own set: one set for all of them goes pale wherever one background is light.
// windows11's AlternateBase is a translucent wash over Base, and darkstyle.qss paints item views unstriped.
static void resolveRowText(ThemeTokens &t, const QPalette &pal, bool unstriped) {
    const QColor base = over(pal.color(QPalette::Active, QPalette::Base), t.surface);
    const QColor stripe = unstriped ? base : over(pal.color(QPalette::Active, QPalette::AlternateBase), base);
    t.rowText = readableOn(t, {base, stripe});
    t.pinnedRowText = readableOn(t, {over(t.pinnedRow, base), over(t.pinnedRow, stripe)});
    if (t.runningRow.isValid()) t.runningRowText = readableOn(t, {t.runningRow});
}

// Literal hex only, so no rule here can resolve against the wrong palette or be served stale
// from QStyleSheetStyle's render-rule cache.
static QString overlayStyleSheet(const ThemeTokens &t) {
    const auto hex = [](const QColor &c) { return c.name(QColor::HexRgb); };
    QString sheet = QStringLiteral(
        "*[colorRole=\"muted\"] { color: %1; }\n"
        "*[colorRole=\"tag\"] { color: %2; }\n"
        "*[colorRole=\"danger\"] { color: %3; }\n"
        "*[colorRole=\"success\"] { color: %4; }\n"
        // The tray menu's connected status line, which TrayMenu marks :read-only.
        "QMenu::item:read-only { color: %5; }\n"
        // Colour only: any border rule makes QStyleSheetStyle replace the native frame.
        "QLineEdit[invalid=\"true\"], QLineEdit[invalid=\"true\"]:focus, QLineEdit[invalid=\"true\"]:hover,\n"
        "QPlainTextEdit[invalid=\"true\"], QTextEdit[invalid=\"true\"],\n"
        "QAbstractSpinBox[invalid=\"true\"], QAbstractSpinBox[invalid=\"true\"]:focus, QAbstractSpinBox[invalid=\"true\"]:hover { color: %3; }\n"
        // A menu-style popup paints its items under the combo's rule, as :active and never :editable or :read-only.
        "QComboBox[invalid=\"true\"]:editable, QComboBox[invalid=\"true\"]:editable:focus, QComboBox[invalid=\"true\"]:editable:hover,\n"
        "QComboBox[invalid=\"true\"]:read-only, QComboBox[invalid=\"true\"]:read-only:focus, QComboBox[invalid=\"true\"]:read-only:hover,\n"
        // Qt polishes a non-editable combo's inactive palette without :read-only.
        "QComboBox[invalid=\"true\"]:!editable:!active { color: %3; }\n"
    ).arg(hex(t.muted), hex(t.tag), hex(t.danger), hex(t.success), hex(MutedTint(t.success.hslHue(), t.surface)));
#ifdef Q_OS_MACOS
    // QMacStyle centres non-document tabs and elides them instead of scrolling.
    sheet += QStringLiteral(
        "QTabWidget::tab-bar { alignment: left; }\n"
        "QTabBar { tabbar-prefer-no-arrows: 0; tabbar-elide-mode: %1; }\n"
    ).arg(int(Qt::ElideNone));
#endif
    return sheet;
}

static QColor paneBorder(const ThemeTokens &t) {
    return separate(blendToward(t.onSurface, t.surface, 0.32), t.surface, 1.9);
}

// windows11 insets the first tab, never opens the selected one into the pane (zero base overlap) and marks it with a 45% fill.
static QString windows11TabStyleSheet(const QPalette &pal, const ThemeTokens &t) {
    const auto hex = [](const QColor &c) { return c.name(QColor::HexRgb); };
    const QColor border = paneBorder(t);
    const QColor hover = separate(blendToward(t.accent, t.surface, 0.10), t.surface, 1.10);
    QColor selected = selectedFill(pal, t.surface, t.onSurface, t.accent);
    // Readability of onSurface on the chip outranks how far the chip sits from the window.
    for (int i = 0; i < 8 && contrastRatio(t.onSurface, selected) < 4.5; ++i) {
        selected = blendToward(selected, t.surface, 0.6);
    }
    return QStringLiteral(
        "QTabWidget::pane { margin-top: 1px; border: 1px solid %1; border-radius: 4px; background: %7; }\n"
        "#profilesTableView, #masterLogBrowser, #connections { border: none; }\n"
        "QTabBar { background: transparent; qproperty-drawBase: 0; }\n"
        "QTabBar::tab {\n"
        "    background: transparent;\n"
        "    color: %2;\n"
        "    border: 1px solid %1;\n"
        "    border-radius: 4px;\n"
        "    padding: 2px 6px;\n"
        "    margin-right: 1px;\n"
        "}\n"
        "QTabBar::tab:hover:!selected { background: %3; }\n"
        "QTabBar::tab:selected { background: %4; color: %2; border: 1px solid %5; }\n"
        "QTabBar::tab:disabled { color: %6; }\n"
    ).arg(hex(border), hex(t.onSurface), hex(hover), hex(selected), hex(t.accent), hex(t.muted),
          hex(pal.color(QPalette::Active, QPalette::Base)));
}

// QMacStyle cuts its pane border where its own centred tab bar would be (clipTabBarFrame), so the sheet draws the pane.
static QString macPaneStyleSheet(const ThemeTokens &t) {
    return QStringLiteral(
        "QTabWidget::pane { border: 1px solid %1; border-radius: 6px; }\n"
        "#profilesTableView, #masterLogBrowser, #connections { border: none; }\n"
    ).arg(paneBorder(t).name(QColor::HexRgb));
}

#ifdef Q_OS_MACOS
// Rewrites only values equal to QMacStyle's form defaults: centred form, right-aligned labels, fields at size hint.
class UniformFormLayouts : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type() == QEvent::Polish && watched->isWidgetType()) {
            if (auto *layout = static_cast<QWidget *>(watched)->layout()) {
                normalize(qobject_cast<QFormLayout *>(layout));
                for (auto *form : layout->findChildren<QFormLayout *>()) normalize(form);
            }
        }
        return false;
    }

private:
    static void normalize(QFormLayout *form) {
        if (!form) return;
        if (form->fieldGrowthPolicy() == QFormLayout::FieldsStayAtSizeHint)
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        if (form->formAlignment() == (Qt::AlignHCenter | Qt::AlignTop))
            form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
        if (form->labelAlignment() == Qt::AlignRight)
            form->setLabelAlignment(Qt::AlignLeft);
    }
};
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
// The native title bars follow the requested scheme; each request re-reads the whole platform theme, so repeats are skipped.
static void requestColorScheme(Qt::ColorScheme scheme) {
    static auto requested = Qt::ColorScheme::Unknown;
    if (scheme == requested) return;
    requested = scheme;
    qApp->styleHints()->setColorScheme(scheme);
}
#endif

static ThemeColors lookColors(const Noctwade::Look &look) {
    const auto text = separate(look.text, look.surface, 4.5);
    const auto accent = separate(look.accent, look.surface, 4.5);
    const auto button = blendToward(look.text, look.window, .055);
    const auto muted = separate(look.muted, look.surface, 4.5);
    return {
        look.window, separate(look.text, look.window, 4.5),
        look.surface, blendToward(look.text, look.surface, .035), text,
        button, separate(text, button, 4.5), Qt::white,
        blendToward(accent, look.surface, .24), text, accent,
        button, separate(text, button, 4.5), muted,
        separate(blendToward(text, look.surface, .35), look.surface, 2.8),
        blendToward(accent, look.surface, .16),
    };
}

QPalette NoctwadePalette(const Noctwade::Look &look) {
    const auto colors = lookColors(look);
    auto palette = buildThemePalette(colors);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    palette.setColor(QPalette::Accent, colors.link);
#endif
    return palette;
}

QString NoctwadeFontFamily(int style) {
    if (style == Noctwade::Mono) {
#ifdef Q_OS_WIN
        return QStringLiteral("Consolas");
#else
        return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
#endif
    }
    if (style == Noctwade::Serif) return QStringLiteral("Georgia");
    static const QString onest = [] {
        const int id=QFontDatabase::addApplicationFont(":/noctwade/Onest.ttf");
        return QFontDatabase::applicationFontFamilies(id).value(0);
    }();
    return onest.isEmpty() ? qApp->font().family() : onest;
}

// Match the widget-painted session controls to the same geometry and palette as the shell.
static QString noctwadeSheet(const ThemeColors &c, const Noctwade::Look &look) {
    const QColor edge = look.sidebar ? blendToward(c.link,c.window,.32) : blendToward(c.text,c.base,.13);
    const QColor hover = blendToward(c.link, c.base, .13);
    const QColor ink = contrastRatio(c.link, Qt::white) >= 4.5 ? QColor(Qt::white) : QColor("#07110c");
    auto sheet = QStringLiteral(R"qss(
        #centralwidget { background: %9; }
        #centralwidget, #centralwidget QWidget, QMenu { font-family: "%10"; }
        #nwRail, #nwSideNav, #nwControls, #nwBrowser, #nwFooterHost {
            background: %1; border: 1px solid %2; border-radius: %8px;
        }
        #nwSideTitle, #nwPrompt, #nwShellIcon, #nwState { color: %3; font-weight: bold; }
        #nwSideTitle { font-size: 16px; padding: 8px 3px 14px; border-bottom: 1px solid %2; }

        #nwState { font-size: 12px; letter-spacing: 1.6px; }
        #nwPrompt { font-size: 14px; }
        #nwCaption, #nwSectionLabel { color: %4; font-size: 11px; }
        #nwTitle, #nwWordmark { font-size: 19px; font-weight: bold; }
        #nwTime { font-family: "%11"; font-size: 44px; font-weight: normal; letter-spacing: 1px; }
        #nwWordmark { font-size: 20px; }
        #nwReadout { border-top: 1px solid %2; }
        #nwControls[nwTerminal="true"] #nwReadout { border:none; }
        #nwTarget { color: %3; font-size: 13px; font-weight: 600; }
        #nwReadout QPushButton#nwTargetLink { background:transparent; padding:0; border:1px solid transparent; border-radius:%13px; }
        #nwReadout QPushButton#nwTargetLink:hover {background:%5;}
        #nwReadout QPushButton#nwTargetLink:focus, #nwReadout QPushButton#nwTargetLink:pressed {background:%6;}
        #nwDivider {background:%2; border:none;}
        #nwBrowser QToolButton#nwTableMode {padding:4px;}
        #nwBrowser QToolButton#nwTableMode:checked {background:%5; color:%3;}
        #nwBrowser QTabBar::tab:top { padding:6px 12px; margin:3px 4px 3px 0; font-weight:600; border:1px solid transparent; border-radius:%13px; }
        #nwBrowser QTabBar::tab:top:selected {background:%5; color:%3; border-color:%6;}
        #nwBrowser QTabBar::tab:top:hover {color:%3; background:%5;}
        #nwBrowser QScrollBar:vertical, QDialog QScrollBar:vertical, #nwFooterHost QScrollBar:vertical { width:10px; background:transparent; margin:0; }
        #nwBrowser QScrollBar::handle:vertical, QDialog QScrollBar::handle:vertical, #nwFooterHost QScrollBar::handle:vertical {background:%2; min-height:24px; margin:0 2px; border-radius:3px;}
        #nwBrowser QScrollBar::handle:vertical:hover, QDialog QScrollBar::handle:vertical:hover, #nwFooterHost QScrollBar::handle:vertical:hover {background:%4;}
        #nwBrowser QScrollBar::add-line:vertical, #nwBrowser QScrollBar::sub-line:vertical, QDialog QScrollBar::add-line:vertical, QDialog QScrollBar::sub-line:vertical,
        #nwFooterHost QScrollBar::add-line:vertical, #nwFooterHost QScrollBar::sub-line:vertical {height:0;}
        #nwBrowser QScrollBar::add-page:vertical, #nwBrowser QScrollBar::sub-page:vertical, QDialog QScrollBar::add-page:vertical, QDialog QScrollBar::sub-page:vertical,
        #nwFooterHost QScrollBar::add-page:vertical, #nwFooterHost QScrollBar::sub-page:vertical {background:transparent;}
        #nwBrowser QScrollBar:horizontal {height:10px; background:transparent; margin:0;}
        #nwBrowser QScrollBar::handle:horizontal { background:%2; min-width:22px; margin:2px 0; border-radius:3px; }
        #nwBrowser QScrollBar::handle:horizontal:hover {background:%4;}
        #nwBrowser QScrollBar::add-line:horizontal,#nwBrowser QScrollBar::sub-line:horizontal {width:0;}
        #nwBrowser QScrollBar::add-page:horizontal,#nwBrowser QScrollBar::sub-page:horizontal {background:transparent;}
        #label_speed, #label_inbound, #label_running { color: %4; font-size: 11px; }
        #nwStatusCard { background: transparent; border: none; }
        #nwControls[nwTerminal="true"] #nwTime { font-size: 34px; letter-spacing: 0; }
        #nwControls[nwTerminal="true"] #nwState { font-size: 15px; letter-spacing: 1px; }
        #nwSearch { background: %9; border: 1px solid %2; padding: 4px 6px; border-radius: %13px; }
        #nwBrowser QLineEdit#nwFilterField { border:1px solid %2; background:%1; border-radius:%13px; padding:2px 8px; font-size:13px; }
        #nwBrowser QLineEdit#nwFilterField:hover { border-color:%4; }
        #nwBrowser QLineEdit#nwFilterField:focus { border-color:%3; background:%1; }
        #nwSearch:focus { border-color: %3; }
        #nwRail QToolButton, #nwBrowser QToolButton, #nwSideNav QPushButton, #nwFooterHost QToolButton {
            border: 1px solid transparent; border-radius: %13px; background: transparent; padding: 4px;
        }
        #nwRail QToolButton:hover, #nwBrowser QToolButton:hover, #nwFooterHost QToolButton:hover, QPushButton:hover { background: %5; color: %3; }
        #nwRail QToolButton:focus, #nwBrowser QToolButton:focus, #nwSideNav QPushButton:focus, #nwFooterHost QToolButton:focus, QPushButton:focus { border-color: %3; }
        #nwRail QToolButton:pressed, #nwRail QToolButton:checked, #nwBrowser QToolButton:checked, QPushButton:pressed, QPushButton:checked { background: %6; color: %3; }
        #nwSideNav QPushButton { text-align: left; padding: 6px 9px; font-size: 15px; }
        #nwSideNav QPushButton:hover { background: %5; }
        #nwSideNav QPushButton:checked, #nwSideNav QPushButton:pressed { background: %3; color: %7; }
        #nwGroups, #nwAdd, #nwStudio { color: %3; }
        #nwBrowser QToolButton#nwFirstServer { color:%3; font-weight:600; background:%5; padding: 5px 13px; }
        #nwBrowser QToolButton#nwFirstServer:hover, #nwBrowser QToolButton#nwFirstServer:focus { border-color:%3; background:%6; }
        #nwRail QToolButton#nwStudio { background: %5; color: %3; padding: 5px 8px; }
        #nwRail QToolButton#nwStudio:hover { background: %6; }
        QPushButton { border: 1px solid %2; border-radius: %8px; background: %9; padding: 5px 10px; }
        QPushButton:default { border-color: %3; }
        #nwBrowser QTabWidget#tabWidget::pane { border:none; background:transparent; }
        #nwBrowser #profilesTableView {border:1px solid %2; border-radius:%8px; padding:3px;}
        #nwBrowser #profilesTableView QScrollBar:vertical {margin:7px 0;}
        #nwBrowser #profilesTableView QScrollBar:horizontal {margin:0 7px;}
        #nwBrowser #profilesTableView QTableCornerButton::section {border:none;background:%9;}
        #nwBrowser #profilesTableView QHeaderView {background:%9; border:none;}
        QDialog QLabel[colorRole="tag"] { color: %3; }
        QTabWidget::pane { border: 1px solid %2; border-radius: %8px; background: %1; }
        QTabBar::tab:top { background: transparent; color: %4; padding: 6px 10px; border-bottom: 2px solid transparent; }
        QTabBar::tab:top:hover { background: %5; }
        QTabBar::tab:top:selected { color: %3; border-color: %3; background: %1; }
        #profilesTableView, #masterLogBrowser, #connections { border: none; }
        QHeaderView::section:horizontal { color: %4; background: %9; padding: 5px 4px; border: none; border-bottom: 1px solid %2; }
        QHeaderView::section:horizontal:hover { background: %5; }
        QSplitter::handle { background: %9; }
        QMenu { padding: 4px; border-radius: %8px; border: 1px solid %2; background: %9; }
        QMenu::item { padding: 5px 28px; border-radius: %8px; }
        QMenu::item:selected { background: %5; color: %3; }
        QMenu::separator { height: 1px; margin: 4px; background: %2; }
        QMenu#nwNavigation::item { padding: 9px 58px 9px 18px; }
        QMenu#nwNavigation::icon { padding-left: 14px; }
        QMenu#nwNavigation::right-arrow { margin-right: 6px; }
        QMenu[nwSection="true"]::item { padding: 6px 28px; }
        QDialog QGroupBox { border: 1px solid %2; border-radius: %8px; margin-top: 11px; padding-top: 8px; }
        QDialog QGroupBox::title { subcontrol-origin: margin; left: 9px; color: %3; padding: 0 4px; }
        QDialog QLineEdit { background: %1; padding: 4px 6px; border: 1px solid %2; border-radius: %8px; }
        QDialog QComboBox, QDialog QAbstractSpinBox { background:%1; border:1px solid %2; padding:4px 6px; border-radius:%8px; }
        QDialog QLineEdit:focus,QDialog QComboBox:focus,QDialog QAbstractSpinBox:focus {border-color:%3;}
        QDialog QComboBox:hover,QDialog QLineEdit:hover,QDialog QAbstractSpinBox:hover {background:%5;}
        QDialog QComboBox QAbstractItemView {background:%1; border:1px solid %2; selection-background-color:%6;}
        QDialog QProgressBar#quota {background:%2; border:none; border-radius:2px;}
        QDialog QProgressBar#quota::chunk {background:%3; border-radius:2px;}
        QDialog QPushButton:disabled {color:%4; background:transparent; border-color:%2;}
        QDialog QPushButton:focus {border-color:%3;}
        QCheckBox::indicator {width:17px;height:17px;}
        QDialog QTabBar::tab:top:selected {border:none; background:%5;}
        QDialog QTabBar::tab:top { padding:6px 9px; }
        QDialog QListWidget { outline:none; }
        QDialog QListWidget::item:hover {background:%5;}
        QDialog QPushButton#remove:hover {color:%12; border:1px solid %12;}
        QDialog QComboBox QLineEdit, QDialog QAbstractSpinBox QLineEdit { padding: 0; border: none; }
        QToolTip { padding: 4px; border: 1px solid %2; }
    )qss").arg(c.base.name(), edge.name(), c.link.name(), c.placeholder.name(), hover.name(), c.highlight.name(),
                 ink.name(), QString::number(look.radius), c.window.name(), NoctwadeFontFamily(look.font), NoctwadeFontFamily(Noctwade::Mono), c.base.lightness()<128 ? QStringLiteral("#ff9181"):QStringLiteral("#aa3427"), QString::number(qMin(look.radius,10)));
    if (!look.sidebar) {
        auto field=blendToward(c.text,c.window,.045);
        sheet += QStringLiteral(R"qss(
            #nwRail, #nwBrowser, #nwControls {border:none; border-radius:0;}
            #nwRail {background:%1; border-bottom:1px solid %2;}
            #nwBrowser {background:%1; border-right:1px solid %2;}
            #nwControls {background:%3;}
            #nwBrowser #profilesTableView {background:%1;}
            #nwBrowser #nwTitle {font-size:23px;font-weight:600;letter-spacing:-0.6px;}
            #nwRail #nwWordmark {font-size:20px;font-weight:600;letter-spacing:-0.5px;}
            #nwRail QToolButton#nwStudio, #nwBrowser QToolButton#nwGroups {color:%4;background:transparent; font-weight:500;}
            #nwBrowser #nwSearch {background:%5;padding:4px 9px;}
            #nwBrowser QTabBar::tab:top:selected {color:%4;background:%5;border-color:transparent;}
            #nwBrowser QToolButton#nwFirstServer {background:%6;color:%7; font-size:15px; padding:6px 18px;}
            #nwBrowser QToolButton#nwFirstServer:hover, #nwBrowser QToolButton#nwFirstServer:focus {background:%8;border-color:%4;}
            #nwControls #nwTarget {color:%4; font-size:15px;}
            #nwReadout QLabel {font-size:13px;}
            QDialog#themeStudio, #themeStudio QWidget {font-family:"%9";}
        )qss").arg(c.window.name(),edge.name(),c.base.name(),c.text.name(),field.name(),c.link.name(),ink.name(),
                   blendToward(c.link,c.text,.88).name(),NoctwadeFontFamily(look.font));
    }
    return sheet;
}

QString NoctwadeStyleSheet(const Noctwade::Look &look) {
    return noctwadeSheet(lookColors(look), look);
}

void ThemeManager::ApplyTheme(const QString &theme, bool force) {
    // A scheme request re-enters through MainWindow's colorSchemeChanged handler; the outer call finishes the job.
    if (applying) return;
    const QScopedValueRollback guard(applying, true);

    if (this->system_style_name.isEmpty()) {
        this->system_style_name = qApp->style()->name();
        this->system_palette = qApp->palette();
#ifdef Q_OS_MACOS
        qApp->installEventFilter(new UniformFormLayouts(qApp));
#endif
    }

    if (this->current_theme == theme && !force) {
        return;
    }

    const auto lowerTheme = theme.toLower();
    const auto &themes = customThemes();
    const bool wasNoctwade = Noctwade::isPreset(current_theme) || current_theme.compare("Custom", Qt::CaseInsensitive) == 0;
    const bool leavingCustom = themes.contains(current_theme.toLower()) || wasNoctwade;
    const bool noctwade = Noctwade::isPreset(theme) || lowerTheme == "custom";
    const bool enteringCustom = noctwade || themes.contains(lowerTheme);
    // All studio looks use the same Fusion base. Replacing it tears down
    // every polished widget, even when only the artwork changed.
    const bool reuseStyle = wasNoctwade && noctwade && !qApp->styleSheet().isEmpty();
    const auto previousPalette = qApp->palette();
    const auto look = noctwade ? Noctwade::forTheme(theme) : Noctwade::Look{};
    const ThemeColors colors = noctwade ? lookColors(look) : themes.value(lowerTheme);

    QString themeSheet;
    bool windows11Tabs = false;
    bool macosPane = false;
    bool softSelection = false;

    if (enteringCustom) {
        // The whole palette goes on first, or a colour role leaks from Qt or the previous theme.
        auto palette = buildThemePalette(colors);
        if (noctwade) {
            if (!reuseStyle) {
                if (QStyle *fusion = QStyleFactory::create("Fusion")) qApp->setStyle(new ClientStyle(fusion));
            }
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
            palette.setColor(QPalette::Accent, colors.link);
#endif
        }
        if (!reuseStyle || previousPalette != palette) qApp->setPalette(palette);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        // After the palette: Qt darkens a title bar only while the app palette is dark.
        requestColorScheme(colors.windowText.lightness() > colors.window.lightness() ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
        themeSheet = noctwade ? noctwadeSheet(colors, look)
                   : lowerTheme == "qdarkstyle" ? ReadFileText(":/qdarkstyle/dark/darkstyle.qss")
                                                : ReadFileText(":/qss/" + lowerTheme + ".css");
    } else {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        // Before restyling: a style takes its palette from the platform theme, which honours the requested scheme.
        requestColorScheme(Qt::ColorScheme::Unknown);
#endif
        if (leavingCustom) {
            // Drop the outgoing sheet before restyling, or its rules paint a frame against the
            // incoming palette. A QStyleFactory style owns its own palette.
            qApp->setStyleSheet("");
            qApp->setPalette(system_palette);
        }
        const QString styleName = lowerTheme == "system" ? system_style_name : theme;
        windows11Tabs = styleName.compare(QStringLiteral("windows11"), Qt::CaseInsensitive) == 0;
        if (QStyle *style = QStyleFactory::create(styleName)) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
            if (windows11Tabs) {
                style = new Windows11TableStyle(style);
                // A high-contrast theme reports no scheme; windows11 keeps its own selection there.
                softSelection = qApp->styleHints()->colorScheme() != Qt::ColorScheme::Unknown;
            }
#endif
            qApp->setStyle(style);
        }
        macosPane = styleName.compare(QStringLiteral("macos"), Qt::CaseInsensitive) == 0;
    }

    m_softTableSelection = softSelection;

    // Inner radius of the pane's one-pixel border; square themes must also clear old masks.
    m_paneCornerRadius = noctwade ? qMax(0, look.radius - 1) : macosPane ? 5 : (windows11Tabs || lowerTheme == "qdarkstyle" ? 3 : 0);

    // After setStyle(), which reinstalls the style's palette. Setting the sheet last is also
    // what clears the render-rule cache; a bare setPalette() does not.
    tokens = resolveTokens(qApp->palette());
    if (enteringCustom) {
        tokens.runningRow = colors.runningRow;
        tokens.onRunningRow = separate(colors.link, colors.runningRow, 4.5);
        tokens.runningMark = colors.link;
        const QColor light = Qt::white, dark(0x1E, 0x1E, 0x1E);
        tokens.onRunningMark = contrastRatio(light, colors.link) >= contrastRatio(dark, colors.link) ? light : dark;
    }
    resolveRowText(tokens, qApp->palette(), lowerTheme == "qdarkstyle");
    QString sheet = themeSheet + overlayStyleSheet(tokens);
    if (windows11Tabs) sheet += windows11TabStyleSheet(qApp->palette(), tokens);
    if (macosPane) sheet += macPaneStyleSheet(tokens);
    if (reuseStyle) {
        if (previousPalette != qApp->palette() || qApp->styleSheet() != sheet)
            qApp->setStyleSheet(sheet);
    } else {
        qApp->setStyleSheet(sheet);
        // Installing a style or the QSS proxy refills Qt's per-class platform
        // font table (#1829). Ordinary palette changes do not; one pass suffices.
        qApp->setFont(qApp->font());
        qApp->setStyleSheet(sheet);
    }

    current_theme = theme;
    standardIcons.clear(); // Resolve lazily: Windows may load standard icons from disk.
    emit themeChanged(theme);
}

QIcon ThemeManager::standardIcon(QStyle::StandardPixmap pixmap) {
    auto it = standardIcons.constFind(pixmap);
    if (it == standardIcons.constEnd()) {
        const auto icon = pixmap == QStyle::SP_MessageBoxCritical ? ThemedIcon("nwError", 5) :
                          pixmap == QStyle::SP_MessageBoxWarning ? ThemedIcon("nwWarning", 39) :
                          QApplication::style()->standardIcon(pixmap);
        it = standardIcons.insert(pixmap, icon);
    }
    return *it;
}
