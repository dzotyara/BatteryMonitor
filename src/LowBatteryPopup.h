#pragma once

#include "util/AppSettings.h"

#include <QPropertyAnimation>
#include <QStringList>
#include <QWidget>

class QLabel;
struct ISpVoice;

class LowBatteryPopup : public QWidget
{
public:
    LowBatteryPopup();
    ~LowBatteryPopup() override;

    static QString portraitPath(AppSettings::AlertCharacter character);
    void setCharacter(AppSettings::AlertCharacter character);
    void announce();
    void stopVoice();
    bool showAlerts(const QStringList &alerts);

private:
    QLabel *m_portrait = nullptr;
    QLabel *m_details = nullptr;
    QPropertyAnimation m_slide;
    ISpVoice *m_voice = nullptr;
    bool m_uninitializeCom = false;
};
