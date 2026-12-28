#pragma once

#include <QDialog>
#include "include/ui/setting/NoctwadeLook.hpp"

class ThemeStudio : public QDialog {
public:
    ThemeStudio(const Noctwade::Look &look, QWidget *parent = nullptr);
    bool leaveForNavigation();
    int edit(bool layoutFirst = false);

private:
    Noctwade::Look original, draft;
};
