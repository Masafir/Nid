#pragma once
#include <windows.h>

#include <d2d1.h>
#include <dwmapi.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <string>
#include <vector>

#include "core/monitors.h"
#include "core/settings.h"
#include "core/window_ops.h"

namespace nid::ui {

using Microsoft::WRL::ComPtr;

constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_NID_SHOW = WM_APP + 2; // envoyé par une seconde instance
constexpr UINT WM_UPDATE = WM_APP + 3;   // une nouvelle version est peut-être connue

enum class Action {
    None,
    Menu,
    Update,      // installer la nouvelle version
    RescueHere,  // tout rapatrier sur l'écran d'accueil
    Screen,      // clic sur un écran de la carte : y envoyer la sélection
    ScreenTile,  // organiser en mosaïque les fenêtres de cet écran
    ScreenHide,  // masquer / afficher cet écran
    Mode,        // disposition : index 0..2
    Card,
    SelectAll,
    SelectNone,
    SendTo,      // bouton « Envoyer vers » : index de l'écran
};

struct Hit {
    D2D1_RECT_F rect;
    Action action;
    int index;
};

struct Theme {
    D2D1_COLOR_F bg, surface, hover, border, ink, muted, faint, accent, accentHover, accentInk, success, danger, track;
};

struct Card {
    AppWindow win;
    int screen = -1; // index dans App::monitors
    bool selected = false;
    unsigned selectedAt = 0; // ordre de sélection : la première choisie prend la première case
    HTHUMBNAIL thumb = nullptr;
    ComPtr<ID2D1Bitmap> icon;
    bool iconTried = false;
};

struct App {
    HWND hwnd = nullptr;
    HICON appIcon = nullptr;
    float dpi = 96.f;
    bool dark = false;
    bool visible = false;
    Theme theme{};
    Settings settings;
    std::vector<Monitor> monitors;
    std::vector<Card> cards;
    std::wstring notice; // message éphémère sous l'en-tête
    ULONGLONG noticeUntil = 0;
    bool hotkeysOk = true;

    // Mise en page et interactions
    std::vector<Hit> hits;
    std::vector<D2D1_RECT_F> screenRects, rowRects; // sur le plan et dans la liste, par écran
    D2D1_RECT_F cardsArea{};
    float scroll = 0, contentHeight = 0;
    Action hoverAction = Action::None;
    int hoverIndex = -1;
    bool tracking = false;
    int pressCard = -1;
    POINT pressPt{};
    bool dragging = false;
    D2D1_POINT_2F dragPt{};
    int dropScreen = -1;

    // Direct2D / DirectWrite / WIC
    ComPtr<ID2D1Factory> d2d;
    ComPtr<ID2D1HwndRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1StrokeStyle> dashed;
    ComPtr<IDWriteFactory> dwrite;
    ComPtr<IDWriteTextFormat> title, body, bodyBold, caption, badge, button, icon, iconLarge, number;
    ComPtr<IWICImagingFactory> wic;
};

extern App* app;

inline float Px(float dip) {
    return dip * app->dpi / 96.f;
}
inline float Dip(int px) {
    return px * 96.f / app->dpi;
}

// render.cpp
void CreateDeviceIndependent();
void ApplyTheme();
void Paint();
void ReleaseThumbnail(Card& c);
std::wstring ScreenLabel(int index);

// tray.cpp
void AddTrayIcon();
void WatchUpdates();
void SearchUpdate();
void RemoveTrayIcon();
void UpdateTrayTip();
void TrayBalloon(const std::wstring& title, const std::wstring& text);
void ShowMainMenu(POINT at);

// window.cpp
void ShowUi();
void HideUi();
void ToggleScreenHidden(int index);
void ToggleSecondaryHidden();
void RescueEverything();
void Quit();
void RelaunchElevated();
int Run(bool startHidden);

} // namespace nid::ui
