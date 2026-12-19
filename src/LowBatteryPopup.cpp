#include "LowBatteryPopup.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QScreen>
#include <QVBoxLayout>

#include <windows.h>
#include <sapi.h>

namespace
{
constexpr int kMargin = 16;
constexpr auto kAlertText = L"Battery is low!";

void selectEnglishVoice(ISpVoice *voice)
{
    ISpObjectTokenCategory *category = nullptr;
    if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&category)))) {
        return;
    }
    IEnumSpObjectTokens *tokens = nullptr;
    if (SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE)) &&
        SUCCEEDED(category->EnumTokens(L"Language=409", L"Gender=Female", &tokens))) {
        ISpObjectToken *token = nullptr;
        if (tokens->Next(1, &token, nullptr) == S_OK) {
            voice->SetVoice(token);
            token->Release();
        }
        tokens->Release();
    }
    category->Release();
}
}

LowBatteryPopup::LowBatteryPopup()
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                         Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput),
      m_slide(this, "pos")
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_portrait = new QLabel(this);
    setCharacter(AppSettings::alertCharacter());
    layout->addWidget(m_portrait, 0, Qt::AlignBottom);

    auto *bubble = new QFrame(this);
    bubble->setObjectName(QStringLiteral("lowBatteryBubble"));
    bubble->setStyleSheet(QStringLiteral(
        "QFrame#lowBatteryBubble { background: #242138; border: 1px solid #70678d; "
        "border-radius: 14px; } QLabel { color: #f8f6ff; background: transparent; }"));
    bubble->setFixedWidth(226);
    auto *text = new QVBoxLayout(bubble);
    text->setContentsMargins(14, 10, 14, 10);
    auto *title = new QLabel(QString::fromWCharArray(kAlertText), bubble);
    auto font = title->font();
    font.setBold(true);
    title->setFont(font);
    text->addWidget(title);
    m_details = new QLabel(bubble);
    m_details->setTextFormat(Qt::PlainText);
    m_details->setWordWrap(true);
    text->addWidget(m_details);
    layout->addWidget(bubble, 0, Qt::AlignVCenter);

    m_slide.setDuration(220);
    m_slide.setEasingCurve(QEasingCurve::OutCubic);
}

LowBatteryPopup::~LowBatteryPopup()
{
    if (m_voice) {
        m_voice->Release();
    }
    if (m_uninitializeCom) {
        CoUninitialize();
    }
}

QString LowBatteryPopup::portraitPath(AppSettings::AlertCharacter character)
{
    return character == AppSettings::AlertCharacter::Yuki
        ? QStringLiteral(":/mascot/yuki.png") : QStringLiteral(":/mascot/asuna.png");
}

void LowBatteryPopup::setCharacter(AppSettings::AlertCharacter character)
{
    m_portrait->setPixmap(QPixmap(portraitPath(character))
                              .scaled(136, 136, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void LowBatteryPopup::announce()
{
    if (!m_voice) {
        const HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(status) && status != RPC_E_CHANGED_MODE) {
            return;
        }
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&m_voice)))) {
            if (SUCCEEDED(status)) {
                CoUninitialize();
            }
            return;
        }
        m_uninitializeCom = SUCCEEDED(status);
        selectEnglishVoice(m_voice);
    }
    m_voice->Speak(kAlertText, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
}

void LowBatteryPopup::stopVoice()
{
    if (m_voice) {
        m_voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
    }
}

bool LowBatteryPopup::showAlerts(const QStringList &alerts)
{
    if (alerts.isEmpty()) {
        m_slide.stop();
        stopVoice();
        hide();
        return true;
    }

    auto *screen = QApplication::primaryScreen();
    if (!screen) {
        return false;
    }

    const bool opening = !isVisible();
    QStringList visibleAlerts = alerts.mid(0, 3);
    if (alerts.size() > visibleAlerts.size()) {
        visibleAlerts.append(QStringLiteral("+%1").arg(alerts.size() - visibleAlerts.size()));
    }
    m_details->setText(visibleAlerts.join(QLatin1Char('\n')));
    adjustSize();
    const QRect area = screen->availableGeometry();
    const QPoint destination(area.right() - width() - kMargin, area.bottom() - height() - kMargin);
    if (opening) {
        const QPoint start = destination + QPoint(0, 40);
        BOOL animate = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
        move(animate ? start : destination);
        show();
        if (animate) {
            m_slide.setStartValue(start);
            m_slide.setEndValue(destination);
            m_slide.start();
        }
    } else {
        m_slide.stop();
        move(destination);
    }
    return true;
}
