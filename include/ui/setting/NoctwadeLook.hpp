#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QStringList>
#include <QList>

namespace Noctwade {
    enum Scene { Night, Solid, Grid, Map, Scanlines, Image, Orbit, Ink, Dusk, Aurora, Lake };
    enum Shape { Square, Soft, Circle, Command, Moon, Capsule, Hexagon, Sun, Machined, Eclipse };
    enum Fit { Cover, Contain, Stretch };
    enum Effect { NoEffect, Stardust, Snow, Rain, Raster, Meteors, Waves };
    enum Symbol { Power, Play, Bolt, Prompt, Shield, Crescent, Spark, Heart, Signal, Rocket, Compass, Leaf };
    enum Dial { Classic, Segments, OrbitDial, SplitFlap, SerifDial, Matrix };
    enum Font { Sans, Mono, Serif };

    struct Art {
        QByteArray bytes;
        QImage image;
    };

    struct Layer {
        Art art;
        QString name;
        QPoint position{82, 65}; // 0–100, over available travel rather than outside the panel
        int size = 38;
        int opacity = 100;
        int angle = 0;
        bool mirror = false, locked = false, hidden = false, shadow = true;
        // Text is drawn at the target resolution; it stays editable after export.
        QString text;
        QColor color;
        int font = Sans;
        bool isText() const { return art.image.isNull(); }
    };

    struct Look {
        QString name, base, title, caption, servers, connectText, disconnectText;
        QColor window, surface, accent, text, muted;
        int radius = 0;
        int font = Sans;
        int scene = Night, fit = Cover, sceneOpacity = 100;
        int zoom = 100, effect = NoEffect, intensity = 60, waveSpeed = 100;
        QPoint focus{50, 50};
        int shape = Moon, buttonSize = 150, symbol = Power;
        bool label = true, glow = true;
        QPoint buttonPosition{50, 50};
        int split = 45, padding = 16;
        int dial = Classic;
        int clockSize = 42, modeHeight = 66, logHeight = 174, navWidth = 196, infoWidth = 40;
        QPoint clockPosition{50, 4};
        bool clockOverArt = false, modesAbove = false, flipModes = false;
        bool simpleSwitches = false;
        bool frameArt = false, vignette = false;
        bool outline = false, glyph = true, sidebar = false, swap = false, statusBelow = false;
        Art background;
        QList<Layer> layers;
    };

    inline constexpr int MaxLayers = 6;
    inline constexpr int MinButton = 56, MaxButton = 284;
    inline constexpr int MinLayer = 6, MaxLayer = 100;
    inline constexpr int MinSplit = 28, MaxSplit = 68;
    inline constexpr int MinClock = 24, MaxClock = 68;
    inline constexpr int MinModes = 52, MaxModes = 100;
    inline constexpr int MinNav = 184, MaxNav = 300;
    inline constexpr int MinLog = 112, MaxLog = 400;
    inline constexpr int MinInfo = 30, MaxInfo = 60;
    inline constexpr int MaxImageBytes = 2 * 1024 * 1024;
    QString canonicalTheme(const QString &id);
    QStringList presets();
    bool isPreset(const QString &id);
    Look preset(const QString &id);
    QSize buttonSize(int shape, int width);
    bool readArt(const QByteArray &bytes, Art &art);
    bool readArtFile(const QString &path, Art &art);
    bool readLook(const QString &path, Look &look);
    bool sameLook(const Look &a, const Look &b);
    bool writeLook(const QString &path, const Look &look);
    QString activeLookPath();
    Look forTheme(const QString &theme);
    void setCustomLook(const Look &look);
}
