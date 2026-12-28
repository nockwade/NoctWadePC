#pragma once
#include <QSignalBlocker>
#include <QWidget>
#include <QVariantAnimation>
#include "include/ui/utils/MotionPrefs.h"

namespace Noctwade {
// Reversing a running animation must not briefly emit its old endpoint while
// the duration and range change. Always start at the last displayed value.
inline void retarget(QVariantAnimation &track, qreal &shown, qreal target, int ms, QWidget *owner) {
    track.stop();
    if (!owner->isVisible() || !MotionPrefs::enabled() || qFuzzyCompare(1+shown,1+target)) {
        shown=target;
        owner->update();
        return;
    }
    {
        const QSignalBlocker block(track);
        track.setCurrentTime(0);
        track.setDuration(ms);
        track.setEasingCurve(QEasingCurve::OutCubic);
        track.setStartValue(shown);
        track.setEndValue(target);
    }
    track.start();
}
}
