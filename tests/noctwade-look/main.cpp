#include "include/ui/setting/NoctwadeLook.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include <cstdlib>

#define CHECK(condition) do { if (!(condition)) qFatal("Line %d: %s", __LINE__, #condition); } while (false)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    using namespace Noctwade;
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const auto path = tmp.filePath("shared.nwtheme");
    const auto bad = tmp.filePath("bad.nwtheme");
    const auto put = [](const QString &file, const QByteArray &data) {
        QFile out(file);
        CHECK(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        CHECK(out.write(data) == data.size());
    };
    // A previous studio could save an untouched preset as the active Custom file.
    // Run each fixture in a separate process: forTheme caches the active document.
    if (argc==2) {
        const auto before=QDir::currentPath();
        CHECK(QDir::setCurrent(tmp.path()));
        const auto example=QString::fromUtf8(argv[1]);
        Look old;
        old.name=old.base=example=="legacy" ? "Noctwade" : "Luna";
        old.text=QColor("#eff4ee");
        if (example=="legacy") {
            old.title="NoctWadePC";
            old.window=QColor("#101519"); old.surface=QColor("#090e12");
            old.accent=QColor("#c4f979"); old.muted=QColor("#9aabb8");
        } else {
            old.title="NoctWade PC"; old.simpleSwitches=true;
            old.split=42; old.radius=12; old.padding=14; old.clockSize=46;
            old.shape=Circle; old.buttonSize=176;
            old.window=QColor("#111718"); old.surface=QColor("#0b1011");
            old.accent=QColor("#cbf799"); old.muted=QColor("#98a7a5");
            if (example=="edited") old.padding=15;
        }
        CHECK(writeLook(activeLookPath(),old));
        const auto active=forTheme("Custom");
        if (example=="edited") CHECK(active.scene==Night && active.padding==15);
        else CHECK(active.scene==Lake && active.name=="Original");
        Look saved;
        CHECK(readLook(activeLookPath(),saved) && saved.name==old.name && saved.scene==Night);
        CHECK(QDir::setCurrent(before));
        return 0;
    }
    CHECK(presets().size() == 9 && presets().first() == "Original");
    CHECK(preset("CRT Terminal").sidebar && preset("CRT Terminal").scene == Map);
    CHECK(!presets().contains("Midnight") && canonicalTheme("midnight")=="Violet");
    CHECK(preset("Paper").dial==SerifDial && preset("Midnight").dial==OrbitDial);
    CHECK(preset("Terminal").name == "Original");

    for (const auto &alias : {"Luna", "Noctwade", "Nockwade"}) {
        CHECK(!presets().contains(alias) && isPreset(alias));
        CHECK(preset(alias).scene == Lake && preset(alias).name == "Original");
    }
    CHECK(preset("CRT Terminal").dial == Matrix && preset("CRT Terminal").symbol == Prompt);
    CHECK(preset("CRT Terminal").title == "noctwade.exe");
    CHECK(buttonSize(Command,182).height()<60 && buttonSize(Moon,120)==QSize(120,120));
    CHECK(preset("Paper").shape==Sun && preset("Violet").effect==Meteors);
    for(int icon=Power;icon<=Leaf;++icon) {
        auto s=preset("Noctwade"); s.symbol=icon;
        Look result; CHECK(writeLook(path,s) && readLook(path,result) && result.symbol==icon);
    }
    QSet<int> scenes,shapes;
    for (const auto &id : presets()) {
        auto builtIn=preset(id);
        scenes.insert(builtIn.scene); shapes.insert(builtIn.shape);
        CHECK(writeLook(path,builtIn));
        Look copy;
        CHECK(readLook(path,copy));
        CHECK(copy.clockOverArt==builtIn.clockOverArt && copy.vignette==builtIn.vignette && copy.frameArt==builtIn.frameArt);
        CHECK(copy.dial==builtIn.dial && copy.simpleSwitches==builtIn.simpleSwitches);
        CHECK(copy.scene==builtIn.scene && copy.base==id && copy.shape==builtIn.shape && copy.symbol==builtIn.symbol);
        CHECK(copy.focus==builtIn.focus && copy.effect==builtIn.effect && copy.buttonPosition==builtIn.buttonPosition);
    }
    CHECK(scenes.size()==7 && shapes.size()==6);
    CHECK(preset("Signal").effect==Waves && preset("Violet").scene==Orbit);
    CHECK(preset("Graphite").shape==Machined && preset("Eclipse").shape==Eclipse);
    auto waves=preset("Signal"); waves.waveSpeed=175; waves.simpleSwitches=false;
    Look restored;
    CHECK(writeLook(path,waves) && readLook(path,restored) && restored.waveSpeed==175 && !restored.simpleSwitches);
    put(path,R"({"format":"noctwade-theme","version":1,"base":"Noctwade","shape":0,"scene":5})");
    Look legacy;
    CHECK(readLook(path,legacy) && legacy.shape==Square && legacy.scene==Image);

    QImage icon(36, 24, QImage::Format_ARGB32);
    icon.fill(QColor(40, 100, 240, 128));
    QBuffer png;
    CHECK(png.open(QIODevice::WriteOnly));
    CHECK(icon.save(&png, "PNG"));
    Look original = preset("Ember");
    original.title = "<plain>";
    original.caption = "";
    original.buttonPosition = {18, 83};
    original.buttonSize = 119;
    original.connectText = "Power on";
    original.outline = true;
    original.label = false;
    original.glow = false;
    original.effect = Rain;
    original.intensity = 35;
    original.focus = {28,65};
    original.zoom = 136;
    original.clockOverArt = true; original.clockPosition = {2,88}; original.clockSize = 50;
    original.modeHeight = 78; original.flipModes = true; original.modesAbove = true;
    original.logHeight = 234; original.infoWidth = 37; original.navWidth = 222;
    original.vignette = true; original.frameArt = true; original.split = 62;
    original.symbol = Play;
    original.scene = Image;
    original.fit = Contain;
    original.swap = true;
    original.statusBelow = true;
    CHECK(readArt(png.data(), original.background));
    Art oversized;
    CHECK(!readArt(QByteArray(MaxImageBytes+1, 0), oversized));
    CHECK(!readArt("<svg width='10' height='10'/>", oversized));
    QBuffer giant;
    QImage wide(4097, 1, QImage::Format_RGB32);
    wide.fill(Qt::blue);
    CHECK(giant.open(QIODevice::WriteOnly) && wide.save(&giant,"PNG") && !readArt(giant.data(), oversized));
    original.layers = {{original.background, "hero", {5,22}, 60, 67}, {original.background, "other", {91,34}, 14, 88}};
    original.layers[0].angle = -46;
    original.layers[0].mirror = true;
    Layer title;
    title.text = QStringLiteral("Ночная смена  ★");
    title.locked = true; title.hidden = true; title.shadow = false;
    title.font = Mono;
    title.color = QColor("#acddff");
    title.position = {35,11};
    original.layers.insert(1,title);
    CHECK(writeLook(path, original));
    Look read;
    CHECK(readLook(path, read));
    CHECK(read.title == original.title && read.caption.isEmpty());
    CHECK(read.scene == Image && read.fit == Contain && read.buttonPosition == original.buttonPosition);
    CHECK(read.buttonSize == 119 && read.connectText == original.connectText && read.outline && read.swap && read.statusBelow);
    CHECK(read.zoom==136 && read.focus==original.focus && read.effect==Rain && read.intensity==35);
    CHECK(!read.glow && !read.label && read.symbol==Play);
    CHECK(read.layers[1].isText() && read.layers[1].text==title.text && read.layers[1].color==title.color);
    CHECK(read.layers[1].position==title.position && read.layers[1].font==title.font);
    CHECK(read.layers[1].locked && read.layers[1].hidden && !read.layers[1].shadow);
    CHECK(read.clockPosition==original.clockPosition && read.clockOverArt && read.clockSize==50);
    CHECK(read.modeHeight==78 && read.modesAbove && read.flipModes && read.frameArt && read.vignette);
    CHECK(read.navWidth==222 && read.logHeight==234 && read.infoWidth==37 && read.split==62);
    CHECK(read.layers[0].angle==-46 && read.layers[0].mirror);
    CHECK(read.background.image == original.background.image && read.background.bytes == png.data());
    CHECK(read.layers.size() == 3 && read.layers.first().opacity == 67 && read.layers.last().position == QPoint(91,34));
    CHECK(read.layers.first().art.image.pixelColor(0,0).alpha() == 128);
    put(bad, R"({"format":"noctwade-theme","version":2})");
    CHECK(!readLook(bad, read) && read.title == original.title);
    put(bad, R"({"format":"noctwade-theme","version":1,"background":"!!!"})");
    CHECK(!readLook(bad, read) && read.layers.size() == 3);
    put(bad, R"({"format":"noctwade-theme","version":1,"layers":[{"image":"YmxhaA=="}]})");
    CHECK(!readLook(bad, read) && read.layers.size() == 3);
    put(bad, R"json({"format":"noctwade-theme","version":1,"buttonX":-60,"buttonSize":999,"navWidth":10,"logHeight":9999,"clockSize":-1,"split":-5,"accent":"url(other)"})json");
    CHECK(readLook(bad, read));
    CHECK(read.buttonPosition.x() == 0 && read.buttonSize == MaxButton && read.accent == preset("Noctwade").accent);
    CHECK(read.navWidth==MinNav && read.logHeight==MaxLog && read.clockSize==MinClock && read.split==MinSplit);
    CHECK(QDir::setCurrent(tmp.path()));
    CHECK(activeLookPath() == tmp.filePath("noctwade-theme.json"));
    CHECK(writeLook(activeLookPath(), original));
    CHECK(forTheme("Custom").layers.size() == 3);
    setCustomLook(preset("Violet"));
    CHECK(forTheme("Custom").name == "Violet");
    return EXIT_SUCCESS;
}
