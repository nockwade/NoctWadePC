#include "include/ui/setting/NoctwadeLook.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace Noctwade {
namespace {
    constexpr int MaxDocumentBytes = 22 * 1024 * 1024;
    Look customLook;
    bool loaded = false;

    int number(const QJsonObject &o, const QString &key, int value, int lo, int hi) {
        return qBound(lo, o.value(key).toInt(value), hi);
    }

    QColor color(const QJsonObject &o, const QString &key, const QColor &fallback) {
        const QString value = o.value(key).toString();
        const QColor c(value);
        return value.size() == 7 && value.startsWith('#') && c.isValid() ? c : fallback;
    }

    QString line(const QJsonObject &o, const QString &key, const QString &fallback, int maxLength) {
        QString text = o.value(key).toString(fallback).left(maxLength);
        for (auto it = text.begin(); it != text.end(); ++it) {
            if (it->category() == QChar::Other_Control || it->isSpace()) *it = QLatin1Char(' ');
        }
        return text.trimmed();
    }

    bool embedded(const QJsonValue &value, Art &result) {
        if (value.isUndefined() || value == QJsonValue::Null) return true;
        if (!value.isString()) return false;
        const auto text = value.toString();
        if (text.isEmpty()) return true;
        if (text.size() > ((MaxImageBytes + 2) / 3) * 4) return false;
        const auto decoded = QByteArray::fromBase64Encoding(text.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        return bool(decoded) && readArt(decoded.decoded, result);
    }
}

QString canonicalTheme(const QString &id) {
    // "Terminal" was the pre-CRT default. The real terminal has its own persistent ID.
    const auto key = id.toLower();
    if (key == "terminal" || key == "luna" || key == "noctwade" || key == "nockwade") return "Original";
    return id;
}

QStringList presets() {
    return {"Original", "Graphite", "Eclipse", "Signal", "Midnight", "CRT Terminal", "Paper", "Ember", "Arctic", "Violet"};
}

bool isPreset(const QString &id) { return presets().contains(canonicalTheme(id), Qt::CaseInsensitive); }

Look preset(const QString &id) {
    Look s;
    const auto names = presets();
    const auto key = canonicalTheme(id).toLower();
    s.name = s.base = names.first();
    for (const auto &name : names) if (name.toLower() == key) s.name = s.base = name;
    s.title = "NoctWade PC";
    s.simpleSwitches = true;
    s.split = 39; s.radius = 9; s.padding = 20; s.clockSize = 51;
    s.shape = Circle; s.buttonSize = 174;
    s.window = QColor("#191918"); s.surface = QColor("#101314");
    s.text = QColor("#f5f4ec"); s.accent = QColor("#d8ed98"); s.muted = QColor("#aeafa9");
    if (key == "graphite") {
        s.window = QColor("#191a1c"); s.surface = QColor("#101113");
        s.accent = QColor("#e1e4eb"); s.muted = QColor("#abaeb6");
        s.scene = Solid; s.shape = Machined; s.glow = false; s.buttonSize = 204;
    } else if (key == "eclipse") {
        s.window = QColor("#1b1918"); s.surface = QColor("#100f10");
        s.accent = QColor("#f6c68c"); s.muted = QColor("#b9afa4");
        s.scene = Solid; s.shape = Eclipse; s.buttonSize = 198;
        s.effect = Stardust; s.intensity = 18;
    } else if (key == "signal") {
        s.window = QColor("#171b1b"); s.surface = QColor("#0f1415");
        s.accent = QColor("#90e9d8"); s.muted = QColor("#acb8b5");
        s.scene = Solid; s.shape = Capsule; s.buttonSize = 210;
        s.glow = false; s.effect = Waves; s.intensity = 70; s.waveSpeed = 68;
    } else if (key == "midnight") {
        s.window = QColor("#1b1921"); s.surface = QColor("#100e19");
        s.accent = QColor("#d2beff"); s.muted = QColor("#b4accb");
        s.scene = Orbit; s.symbol = Shield; s.shape = Capsule; s.buttonSize = 204;
        s.vignette = true; s.sceneOpacity = 84; s.buttonPosition = {50,73};
        s.effect = Meteors; s.intensity = 30; s.glow = false;
    } else if (key == "crt terminal") {
        s.title = "noctwade.exe";
        s.window = QColor("#071009"); s.surface = QColor("#030805");
        s.accent = QColor("#67f584"); s.text = QColor("#dbebe1"); s.muted = QColor("#91b49d");
        s.font = Mono; s.scene = Map; s.shape = Command; s.buttonSize = 182;
        s.sidebar = true; s.radius = 0; s.simpleSwitches = false; s.buttonPosition = {50, 100};
        s.dial = Matrix; s.symbol = Prompt; s.glow = false; s.clockSize = 36; s.infoWidth = 39;
    } else if (key == "violet") {
        s.window = QColor("#201c2a"); s.surface = QColor("#110e21"); s.accent = QColor("#d4b7ff");
        s.text = QColor("#f5edff"); s.muted = QColor("#b9afce");
        s.scene = Orbit; s.outline = true; s.sceneOpacity = 88;
        s.buttonSize = 166; s.effect = Meteors; s.intensity = 36; s.dial = OrbitDial; s.clockSize = 42; s.vignette = true; s.focus = {77,50};
    } else if (key == "paper") {
        s.window = QColor("#f6f1e7"); s.surface = QColor("#fbf5ea"); s.accent = QColor("#b03e28");
        s.text = QColor("#203731"); s.muted = QColor("#54665e");
        s.scene = Ink; s.shape = Sun; s.buttonSize = 156; s.buttonPosition = {73, 22}; s.dial = SerifDial;
        s.glow = false; s.clockSize = 46; s.focus = {71, 50};
    } else if (key == "ember") {
        s.window = QColor("#21191f"); s.surface = QColor("#180f1e"); s.accent = QColor("#ffaf7a");
        s.text = QColor("#fff0e2"); s.muted = QColor("#d2b8be");
        s.scene = Dusk; s.shape = Capsule; s.buttonSize = 196; s.buttonPosition = {50, 78};
        s.dial = Segments; s.clockSize = 42; s.symbol = Bolt; s.glow = false; s.effect = Raster; s.intensity = 14; s.vignette = true;
    } else if (key == "arctic") {
        s.window = QColor("#141e29"); s.surface = QColor("#091426"); s.accent = QColor("#97e6f4");
        s.text = QColor("#e3f5fd"); s.muted = QColor("#a1becf");
        s.scene = Aurora; s.outline = true; s.glow = false;
        s.effect = Snow; s.intensity = 26; s.buttonPosition = {50, 51}; s.buttonSize = 178;
    } else {
        s.scene = Lake; s.buttonPosition = {50,36};
    }
    return s;
}

QSize buttonSize(int shape, int width) {
    const bool wide = shape == Command || shape == Capsule;
    return {width, wide ? qBound(34, width * 29 / 100, 76) : width};
}

bool readArt(const QByteArray &bytes, Art &art) {
    if (bytes.isEmpty() || bytes.size() > MaxImageBytes) return false;
    auto copy = bytes;
    QBuffer buffer(&copy);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    const auto format = reader.format().toLower();
    if (format != "png" && format != "jpeg") return false;
    const QSize size = reader.size();
    if (!size.isValid() || size.isEmpty() || size.width() > 4096 || size.height() > 4096 ||
        qint64(size.width()) * size.height() > 8'000'000) return false;
    reader.setAutoTransform(true);
    if (size.width() > 1920 || size.height() > 1440) reader.setScaledSize(size.scaled(1920, 1440, Qt::KeepAspectRatio));
    auto image = reader.read();
    if (image.isNull()) return false;
    art = {bytes, std::move(image)};
    return true;
}

bool readArtFile(const QString &path, Art &art) {
    QFile f(path);
    return QFileInfo(path).isFile() && f.open(QIODevice::ReadOnly) && readArt(f.read(MaxImageBytes + 1), art);
}

bool readLook(const QString &path, Look &look) {
    QFile f(path);
    if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly)) return false;
    const auto bytes = f.read(MaxDocumentBytes + 1);
    if (bytes.size() > MaxDocumentBytes) return false;
    const auto doc = QJsonDocument::fromJson(bytes);
    const auto o = doc.object();
    if (o.value("format") != QJsonValue(QStringLiteral("noctwade-theme")) || o.value("version").toInt() != 1) return false;
    Look s = preset(o.value("base").toString());
    s.name = line(o, "name", s.name, 48);
    s.title = line(o, "title", s.title, 38);
    s.caption = line(o, "caption", s.caption, 90);
    s.servers = line(o, "servers", s.servers, 24);
    s.connectText = line(o, "connectText", s.connectText, 24);
    s.disconnectText = line(o, "disconnectText", s.disconnectText, 24);
    s.window = color(o, "window", s.window); s.surface = color(o, "surface", s.surface);
    s.accent = color(o, "accent", s.accent); s.text = color(o, "text", s.text); s.muted = color(o, "muted", s.muted);
    s.radius = number(o, "radius", s.radius, 0, 16);
    s.font = number(o, "font", s.font, Sans, Serif);
    s.scene = number(o, "scene", s.scene, Night, Lake);
    s.fit = number(o, "fit", s.fit, Cover, Stretch);
    s.sceneOpacity = number(o, "sceneOpacity", s.sceneOpacity, 0, 100);
    s.shape = number(o, "shape", s.shape, Square, Eclipse);
    s.zoom = number(o, "zoom", s.zoom, 100, 240);
    s.focus = {number(o, "focusX", s.focus.x(), 0, 100), number(o, "focusY", s.focus.y(), 0, 100)};
    s.effect = number(o, "effect", s.effect, NoEffect, Waves);
    s.waveSpeed = number(o, "waveSpeed", s.waveSpeed, 10, 200);
    s.intensity = number(o, "intensity", s.intensity, 0, 100);
    s.symbol = number(o, "symbol", s.shape == Command ? Prompt : Power, Power, Leaf);
    s.dial = number(o,"dial",Classic,Classic,Matrix);
    s.label = o.value("label").toBool(true);
    s.glow = o.value("glow").toBool(s.glow);
    s.buttonSize = number(o, "buttonSize", s.buttonSize, MinButton, MaxButton);
    s.buttonPosition = {number(o, "buttonX", s.buttonPosition.x(), 0, 100), number(o, "buttonY", s.buttonPosition.y(), 0, 100)};
    s.split = number(o, "split", s.split, MinSplit, MaxSplit);
    s.padding = number(o, "padding", s.padding, 8, 24);
    s.clockSize = number(o,"clockSize",s.clockSize,MinClock,MaxClock);
    s.modeHeight = number(o,"modeHeight",s.modeHeight,MinModes,MaxModes);
    s.logHeight = number(o,"logHeight",s.logHeight,MinLog,MaxLog);
    s.navWidth = number(o,"navWidth",s.navWidth,MinNav,MaxNav);
    s.infoWidth = number(o,"infoWidth",s.infoWidth,MinInfo,MaxInfo);
    s.clockPosition = {number(o,"clockX",50,0,100),number(o,"clockY",4,0,100)};
    // Older exported files always used a docked timer, even on presets with new defaults.
    s.clockOverArt = o.value("clockOverArt").toBool();
    s.modesAbove = o.value("modesAbove").toBool();
    s.simpleSwitches = o.value("simpleSwitches").toBool(s.simpleSwitches);
    s.flipModes = o.value("flipModes").toBool();
    s.frameArt = o.value("frameArt").toBool();
    s.vignette = o.value("vignette").toBool();
    s.outline = o.value("outline").toBool(s.outline); s.glyph = o.value("glyph").toBool(s.glyph);
    if (!s.glyph) s.label = true;
    s.sidebar = o.value("sidebar").toBool(s.sidebar); s.swap = o.value("swap").toBool(s.swap);
    s.statusBelow = o.value("statusBelow").toBool(s.statusBelow);
    if (!embedded(o.value("background"), s.background)) return false;
    const auto list = o.value("layers");
    if (!list.isUndefined() && !list.isArray()) return false;
    const auto layers = list.toArray();
    if (layers.size() > MaxLayers) return false;
    for (const auto &value : layers) {
        const auto obj = value.toObject();
        Layer layer;
        if (obj.contains("text")) {
            if (!obj.value("text").isString() || obj.contains("image")) return false;
            layer.text = line(obj,"text",{},80);
            layer.font = number(obj,"font",s.font,Sans,Serif);
            layer.color = color(obj,"color",s.text);
        } else {
            if (!embedded(obj.value("image"), layer.art) || layer.art.image.isNull()) return false;
            layer.name = line(obj, "name", {}, 48);
        }
        layer.position = {number(obj, "x", 82, 0, 100), number(obj, "y", 65, 0, 100)};
        layer.size = number(obj, "size", 38, MinLayer, MaxLayer);
        layer.opacity = number(obj, "opacity", 100, 0, 100);
        layer.angle = number(obj, "angle", 0, -180, 180);
        layer.mirror = obj.value("mirror").toBool();
        layer.hidden = obj.value("hidden").toBool();
        layer.locked = obj.value("locked").toBool();
        layer.shadow = obj.value("shadow").toBool(true);
        s.layers.append(std::move(layer));
    }
    look = std::move(s);
    return true;
}

static QJsonObject lookDocument(const Look &s) {
    QJsonObject o{
        {"format", "noctwade-theme"}, {"version", 1}, {"base", s.base}, {"name", s.name},
        {"title", s.title}, {"caption", s.caption}, {"servers", s.servers},
        {"connectText", s.connectText}, {"disconnectText", s.disconnectText},
        {"window", s.window.name()}, {"surface", s.surface.name()}, {"accent", s.accent.name()},
        {"text", s.text.name()}, {"muted", s.muted.name()}, {"radius", s.radius}, {"font", s.font},
        {"scene", s.scene}, {"fit", s.fit}, {"sceneOpacity", s.sceneOpacity}, {"shape", s.shape},
        {"zoom", s.zoom}, {"focusX", s.focus.x()}, {"focusY", s.focus.y()},
        {"effect", s.effect}, {"waveSpeed", s.waveSpeed}, {"intensity", s.intensity}, {"symbol", s.symbol}, {"label", s.label}, {"glow", s.glow},
        {"buttonSize", s.buttonSize}, {"buttonX", s.buttonPosition.x()}, {"buttonY", s.buttonPosition.y()},
        {"split", s.split}, {"padding", s.padding}, {"outline", s.outline}, {"glyph", s.glyph},
        {"dial",s.dial}, {"clockSize",s.clockSize}, {"modeHeight",s.modeHeight}, {"logHeight",s.logHeight},
        {"navWidth",s.navWidth}, {"infoWidth",s.infoWidth}, {"clockX",s.clockPosition.x()}, {"clockY",s.clockPosition.y()},
        {"clockOverArt",s.clockOverArt}, {"modesAbove",s.modesAbove}, {"flipModes",s.flipModes},
        {"simpleSwitches",s.simpleSwitches},
        {"frameArt",s.frameArt}, {"vignette",s.vignette},
        {"sidebar", s.sidebar}, {"swap", s.swap}, {"statusBelow", s.statusBelow}
    };
    if (!s.background.bytes.isEmpty()) o["background"] = QString::fromLatin1(s.background.bytes.toBase64());
    QJsonArray layers;
    for (const auto &layer : s.layers) {
        QJsonObject item{{"x",layer.position.x()}, {"y",layer.position.y()}, {"size",layer.size},
                         {"opacity",layer.opacity}, {"angle",layer.angle}, {"mirror",layer.mirror},
                         {"locked",layer.locked},{"hidden",layer.hidden},{"shadow",layer.shadow}};
        if (layer.isText()) {
            item["text"] = layer.text;
            item["font"] = layer.font;
            item["color"] = layer.color.name();
        } else {
            item["name"] = layer.name;
            item["image"] = QString::fromLatin1(layer.art.bytes.toBase64());
        }
        layers.append(item);
    }
    o["layers"] = layers;
    return o;
}

bool sameLook(const Look &a, const Look &b) {
    return lookDocument(a) == lookDocument(b);
}

bool writeLook(const QString &path, const Look &s) {
    const auto contents = QJsonDocument(lookDocument(s)).toJson(QJsonDocument::Compact);
    if (contents.size() > MaxDocumentBytes) return false;
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(contents) == contents.size() && f.commit();
}

QString activeLookPath() {
    // Bootstrap makes the selected, locked profile's config directory current before opening the GUI.
    static const QString path = QDir::current().absoluteFilePath("noctwade-theme.json");
    return path;
}

Look forTheme(const QString &theme) {
    if (theme.compare("Custom", Qt::CaseInsensitive) != 0) return preset(theme);
    if (!loaded) {
        customLook = preset("Original");
        // The studio used to persist even an untouched preset as Custom. Upgrade only
        // exact snapshots in the active profile; never rewrite imported/saved themes.
        if (readLook(activeLookPath(), customLook) && customLook.base == "Original" &&
            (customLook.name == "Luna" || customLook.name == "Noctwade")) {
            Look legacy;
            legacy.name = customLook.name;
            legacy.base = "Original";
            legacy.text = QColor("#eff4ee");
            if (legacy.name == "Luna") {
                legacy.title = "NoctWade PC"; legacy.simpleSwitches = true;
                legacy.split = 42; legacy.radius = 12; legacy.padding = 14; legacy.clockSize = 46;
                legacy.shape = Circle; legacy.buttonSize = 176;
                legacy.window = QColor("#111718"); legacy.surface = QColor("#0b1011");
                legacy.accent = QColor("#cbf799"); legacy.muted = QColor("#98a7a5");
            } else {
                legacy.title = "NoctWadePC";
                legacy.window = QColor("#101519"); legacy.surface = QColor("#090e12");
                legacy.accent = QColor("#c4f979"); legacy.muted = QColor("#9aabb8");
            }
            if (lookDocument(customLook) == lookDocument(legacy)) customLook = preset("Original");
        }
        loaded = true;
    }
    return customLook;
}

void setCustomLook(const Look &look) {
    customLook = look;
    loaded = true;
}
}
