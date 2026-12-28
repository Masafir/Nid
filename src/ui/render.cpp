// Dessin Direct2D de l'interface. Chaque zone cliquable est enregistrée dans app->hits
// pendant le dessin ; window.cpp n'a plus qu'à les interpréter.
#include <algorithm>
#include <cmath>

#include "core/guard.h"
#include "ui/app.h"
#include "ui/update.h"

namespace nid::ui {
namespace {

constexpr float kPad = 24.f;
constexpr float kMapH = 226.f;
constexpr float kCardW = 220.f, kCardH = 168.f, kGap = 14.f;
constexpr float kFooterH = 64.f;

// Glyphes Segoe Fluent Icons / MDL2.
constexpr wchar_t kMore = 0xE712, kCheck = 0xE73E, kKeep = 0xE73F, kFull = 0xE740, kTiles = 0xECA5, kView = 0xE890,
                  kHide = 0xED1A, kShield = 0xEA18, kWindow = 0xE8A7, kHome = 0xE80F, kMinimized = 0xE921,
                  kDownload = 0xE896;

D2D1_COLOR_F Hex(uint32_t rgb, float a = 1.f) {
    return D2D1::ColorF(rgb, a);
}
D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float a) {
    c.a = a;
    return c;
}
D2D1_RECT_F Rect(float l, float t, float r, float b) {
    return D2D1::RectF(l, t, r, b);
}
D2D1_RECT_F Deflate(D2D1_RECT_F r, float d) {
    return Rect(r.left + d, r.top + d, r.right - d, r.bottom - d);
}
bool Inside(D2D1_RECT_F outer, D2D1_RECT_F inner) {
    return inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right &&
           inner.bottom <= outer.bottom;
}

ID2D1SolidColorBrush* Brush(D2D1_COLOR_F c) {
    app->brush->SetColor(c);
    return app->brush.Get();
}
void Fill(D2D1_RECT_F r, float radius, D2D1_COLOR_F c) {
    app->target->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), Brush(c));
}
void Stroke(D2D1_RECT_F r, float radius, D2D1_COLOR_F c, float width = 1.f, ID2D1StrokeStyle* style = nullptr) {
    float h = width / 2;
    app->target->DrawRoundedRectangle(D2D1::RoundedRect(Deflate(r, h), radius, radius), Brush(c), width, style);
}
void Text(std::wstring_view s, IDWriteTextFormat* f, D2D1_RECT_F r, D2D1_COLOR_F c,
          DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    f->SetTextAlignment(align);
    app->target->DrawText(s.data(), static_cast<UINT32>(s.size()), f, r, Brush(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
}
float TextWidth(IDWriteTextFormat* f, std::wstring_view s) {
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(app->dwrite->CreateTextLayout(s.data(), static_cast<UINT32>(s.size()), f, 4000.f, 100.f, &layout)))
        return 0;
    DWRITE_TEXT_METRICS m{};
    layout->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}
void Icon(wchar_t glyph, D2D1_RECT_F r, D2D1_COLOR_F c, bool large = false) {
    Text(std::wstring_view(&glyph, 1), large ? app->iconLarge.Get() : app->icon.Get(), r, c,
         DWRITE_TEXT_ALIGNMENT_CENTER);
}
void AddHit(D2D1_RECT_F r, Action a, int index = -1) {
    app->hits.push_back({r, a, index});
}
bool Hovered(Action a, int index = -1) {
    return app->hoverAction == a && app->hoverIndex == index;
}

// Bouton : primaire (accent) ou secondaire (surface bordée). Renvoie sa largeur.
float Button(float x, float y, float h, std::wstring_view label, Action a, int index, bool primary,
             wchar_t glyph = 0, bool enabled = true, bool alignRight = false) {
    const auto& t = app->theme;
    float tw = label.empty() ? 0 : TextWidth(app->button.Get(), label);
    float iw = glyph ? (label.empty() ? 16.f : 24.f) : 0.f;
    float w = tw + iw + 28;
    if (alignRight)
        x -= w;
    auto r = Rect(x, y, x + w, y + h);
    bool hot = enabled && Hovered(a, index);
    if (primary) {
        Fill(r, 8, !enabled ? WithAlpha(t.accent, 0.35f) : hot ? t.accentHover : t.accent);
    } else {
        Fill(r, 8, hot ? t.hover : t.surface);
        Stroke(r, 8, t.border);
    }
    D2D1_COLOR_F ink = primary ? t.accentInk : enabled ? t.ink : t.faint;
    float cx = x + 14;
    if (glyph) {
        Icon(glyph, Rect(cx, y, cx + 16, y + h), ink);
        cx += iw;
    }
    if (!label.empty())
        Text(label, app->button.Get(), Rect(cx, y, x + w, y + h), ink);
    if (enabled)
        AddHit(r, a, index);
    return w;
}

ComPtr<IDWriteTextFormat> MakeFormat(const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight) {
    ComPtr<IDWriteTextFormat> f;
    app->dwrite->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
                                  L"fr-fr", &f);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    ComPtr<IDWriteInlineObject> ellipsis;
    app->dwrite->CreateEllipsisTrimmingSign(f.Get(), &ellipsis);
    f->SetTrimming(&trim, ellipsis.Get());
    return f;
}

bool HasFamily(const wchar_t* name) {
    ComPtr<IDWriteFontCollection> fonts;
    app->dwrite->GetSystemFontCollection(&fonts);
    UINT32 index;
    BOOL exists = FALSE;
    return fonts && SUCCEEDED(fonts->FindFamilyName(name, &index, &exists)) && exists;
}

bool SystemUsesDarkTheme() {
    DWORD value = 1, size = sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size);
    return value == 0;
}

// Menus contextuels sombres : API non documentée d'uxtheme (ordinaux 135/136), ignorée si absente.
void EnableDarkMenus(bool dark) {
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux)
        return;
    using SetPreferredAppMode = int(WINAPI*)(int);
    using FlushMenuThemes = void(WINAPI*)();
    auto setMode = reinterpret_cast<SetPreferredAppMode>(GetProcAddress(ux, MAKEINTRESOURCEA(135)));
    auto flush = reinterpret_cast<FlushMenuThemes>(GetProcAddress(ux, MAKEINTRESOURCEA(136)));
    if (setMode)
        setMode(dark ? 2 : 3);
    if (flush)
        flush();
}

// Icône de l'application propriétaire de la fenêtre, convertie pour Direct2D.
void LoadIcon(Card& c) {
    c.iconTried = true;
    DWORD_PTR result = 0;
    HICON icon = nullptr;
    if (SendMessageTimeoutW(c.win.hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 40, &result) && result)
        icon = reinterpret_cast<HICON>(result);
    if (!icon && SendMessageTimeoutW(c.win.hwnd, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 40, &result) && result)
        icon = reinterpret_cast<HICON>(result);
    if (!icon)
        icon = reinterpret_cast<HICON>(GetClassLongPtrW(c.win.hwnd, GCLP_HICON));
    if (!icon || !app->wic)
        return;
    ComPtr<IWICBitmap> bitmap;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(app->wic->CreateBitmapFromHICON(icon, &bitmap)) || FAILED(app->wic->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(bitmap.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr,
                                     0.f, WICBitmapPaletteTypeMedianCut)))
        return;
    app->target->CreateBitmapFromWicBitmap(converter.Get(), nullptr, &c.icon);
}

void DrawAppIcon(Card& c, D2D1_RECT_F r) {
    if (!c.iconTried)
        LoadIcon(c);
    if (c.icon)
        app->target->DrawBitmap(c.icon.Get(), r, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    else
        Icon(kWindow, r, app->theme.muted);
}

// Miniature DWM en direct, ajustée à la zone d'aperçu. Masquée si la carte dépasse de la zone
// défilante (DWM la dessinerait par-dessus l'en-tête).
void PlaceThumbnail(Card& c, D2D1_RECT_F preview, bool show) {
    if (!show || c.win.minimized) {
        if (c.thumb) {
            DWM_THUMBNAIL_PROPERTIES p{};
            p.dwFlags = DWM_TNP_VISIBLE;
            p.fVisible = FALSE;
            DwmUpdateThumbnailProperties(c.thumb, &p);
        }
        return;
    }
    if (!c.thumb && FAILED(DwmRegisterThumbnail(app->hwnd, c.win.hwnd, &c.thumb)))
        c.thumb = nullptr;
    if (!c.thumb)
        return;
    SIZE src{};
    DwmQueryThumbnailSourceSize(c.thumb, &src);
    float pw = preview.right - preview.left, ph = preview.bottom - preview.top;
    float sw = src.cx > 0 ? Dip(src.cx) : pw, sh = src.cy > 0 ? Dip(src.cy) : ph;
    float k = std::min(pw / sw, ph / sh);
    float w = sw * k, h = sh * k;
    float x = preview.left + (pw - w) / 2, y = preview.top + (ph - h) / 2;
    DWM_THUMBNAIL_PROPERTIES p{};
    p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY | DWM_TNP_OPACITY;
    p.rcDestination = {static_cast<LONG>(std::lround(Px(x))), static_cast<LONG>(std::lround(Px(y))),
                       static_cast<LONG>(std::lround(Px(x + w))), static_cast<LONG>(std::lround(Px(y + h)))};
    p.fVisible = TRUE;
    p.fSourceClientAreaOnly = FALSE;
    p.opacity = 255;
    DwmUpdateThumbnailProperties(c.thumb, &p);
}

int CountOn(int screen) {
    return static_cast<int>(std::count_if(app->cards.begin(), app->cards.end(), [&](const Card& c) { return c.screen == screen; }));
}
int Selected() {
    return static_cast<int>(std::count_if(app->cards.begin(), app->cards.end(), [](const Card& c) { return c.selected; }));
}

std::wstring Plural(int n, const wchar_t* one, const wchar_t* many) {
    if (n == 0)
        return std::wstring(L"Aucune ") + one;
    return std::to_wstring(n) + L" " + (n > 1 ? many : one);
}

// ---------------------------------------------------------------------------------------------
// Carte des écrans

// Une couleur par écran, la même sur le plan, dans la liste et sur les fenêtres.
D2D1_COLOR_F ScreenColor(const Monitor& m) {
    constexpr uint32_t kColors[] = {0xF2A93B, 0x1FAE93, 0xEF6A5B, 0x3F8CF0};
    return m.hidden ? app->theme.faint : Hex(kColors[(m.number + 3) % 4]);
}

void ScreenNumber(const Monitor& m, float x, float y, float size) {
    auto r = Rect(x, y, x + size, y + size);
    Fill(r, size / 2, ScreenColor(m));
    Text(std::to_wstring(m.number), app->number.Get(), r, Hex(0x1B1230), DWRITE_TEXT_ALIGNMENT_CENTER);
}

// Vrai si un clic ou un dépôt enverrait des fenêtres sur cet écran.
bool Targeted(int screen) {
    if (app->dragging)
        return app->dropScreen == screen;
    return Selected() && !app->monitors[screen].hidden && Hovered(Action::Screen, screen);
}

// Plan : les écrans à l'échelle, avec leurs fenêtres.
void DrawMap(D2D1_RECT_F area) {
    const auto& t = app->theme;
    RECT v = app->monitors.front().bounds;
    for (const auto& m : app->monitors)
        UnionRect(&v, &v, &m.bounds);
    float aw = area.right - area.left, ah = area.bottom - area.top;
    float k = std::min(aw / Width(v), ah / Height(v));
    float ox = area.left + (aw - Width(v) * k) / 2, oy = area.top + (ah - Height(v) * k) / 2;
    auto map = [&](const RECT& r) {
        return Rect(ox + (r.left - v.left) * k, oy + (r.top - v.top) * k, ox + (r.right - v.left) * k,
                    oy + (r.bottom - v.top) * k);
    };
    for (size_t i = 0; i < app->monitors.size(); ++i) {
        const auto& m = app->monitors[i];
        const int idx = static_cast<int>(i);
        auto r = Deflate(map(m.bounds), 4);
        app->screenRects[i] = r;
        const bool hot = Targeted(idx);
        const auto color = ScreenColor(m);
        AddHit(r, Action::Screen, idx);
        if (m.hidden) {
            Fill(r, 10, WithAlpha(t.track, 0.5f));
            Stroke(r, 10, t.faint, 1.5f, app->dashed.Get());
            Icon(kHide, r, t.faint, true);
        } else {
            Fill(r, 10, WithAlpha(color, hot ? 0.34f : app->dark ? 0.12f : 0.16f));
            // Fenêtres, de la plus profonde à la plus haute.
            app->target->PushAxisAlignedClip(Deflate(r, 2), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            for (auto it = app->cards.rbegin(); it != app->cards.rend(); ++it) {
                if (it->screen != idx || it->win.minimized)
                    continue;
                auto w = Deflate(map(it->win.frame), 2);
                Fill(w, 5, t.surface);
                if (it->selected)
                    Fill(w, 5, WithAlpha(t.accent, 0.25f));
                Stroke(w, 5, it->selected ? t.accent : WithAlpha(t.ink, 0.28f), it->selected ? 2.f : 1.f);
                const float cx = (w.left + w.right) / 2, cy = (w.top + w.bottom) / 2;
                if (w.right - w.left > 34 && w.bottom - w.top > 34)
                    DrawAppIcon(*it, Rect(cx - 11, cy - 11, cx + 11, cy + 11));
            }
            app->target->PopAxisAlignedClip();
            Stroke(r, 10, color, hot ? 3.f : 2.f);
        }
        ScreenNumber(m, r.left + 8, r.top + 8, 24);
        if (hot && r.bottom - r.top > 80) {
            std::wstring_view label = app->dragging ? L"Relâchez pour placer ici" : L"Envoyer ici";
            const float w = std::min(r.right - r.left - 12, TextWidth(app->button.Get(), label) + 28);
            const float cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
            auto pill = Rect(cx - w / 2, cy - 16, cx + w / 2, cy + 16);
            Fill(pill, 16, t.accent);
            Text(label, app->button.Get(), pill, t.accentInk, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }
}

// Liste : le nom de chaque écran et ce qu'on peut y faire.
void DrawScreenList(D2D1_RECT_F area) {
    const auto& t = app->theme;
    Text(L"Écrans", app->title.Get(), Rect(area.left, area.top, area.right, area.top + 34), t.ink);
    float bx = area.right - Button(area.right, area.top, 34, L"", Action::Menu, -1, false, kMore, true, true) - 8;
    bx -= Button(bx, area.top, 34, L"Tout rapatrier ici", Action::RescueHere, -1, false, kHome, true, true) + 8;
    if (const std::wstring version = update::Available(); !version.empty()) {
        std::wstring label = L"Mise à jour " + version; // raccourci si la place manque
        const float room = bx - area.left - TextWidth(app->title.Get(), L"Écrans") - 12 - 52;
        if (TextWidth(app->button.Get(), label) > room)
            label = TextWidth(app->button.Get(), L"Mise à jour") > room ? L"" : L"Mise à jour";
        Button(bx, area.top, 34, label, Action::Update, -1, true, kDownload, true, true);
    }

    const float top = area.top + 46, gap = 6;
    const float n = static_cast<float>(app->monitors.size());
    const float h = std::min(58.f, (area.bottom - top + gap) / n - gap);
    for (size_t i = 0; i < app->monitors.size(); ++i) {
        const auto& m = app->monitors[i];
        const int idx = static_cast<int>(i), count = CountOn(idx);
        const float y = top + static_cast<float>(i) * (h + gap), middle = y + h / 2;
        auto r = Rect(area.left, y, area.right, y + h);
        app->rowRects[i] = r;
        const bool hot = Targeted(idx);
        Fill(r, 10, t.surface);
        if (hot)
            Fill(r, 10, WithAlpha(t.accent, 0.14f));
        Stroke(r, 10, hot ? t.accent : t.border, hot ? 2.f : 1.f);
        AddHit(r, Action::Screen, idx);
        ScreenNumber(m, r.left + 12, middle - 13, 26);

        const float bh = std::min(32.f, h - 6);
        float right = r.right - 8;
        right -= Button(right, middle - bh / 2, bh, m.hidden ? L"Afficher" : L"Masquer", Action::ScreenHide, idx, false,
                        m.hidden ? kView : kHide, true, true) + 6;
        if (!m.hidden && count > 0)
            right -= Button(right, middle - bh / 2, bh, L"Ranger", Action::ScreenTile, idx, false, kTiles, true, true) + 6;
        const float x = r.left + 50;
        std::wstring state = m.hidden ? L"Masqué : ses fenêtres reviennent ici"
                                      : std::wstring(m.primary ? L"Principal · " : L"") + Plural(count, L"fenêtre", L"fenêtres");
        if (h >= 42) {
            Text(m.name, app->bodyBold.Get(), Rect(x, middle - 19, right, middle + 1), m.hidden ? t.muted : t.ink);
            Text(state, app->caption.Get(), Rect(x, middle, right, middle + 18), t.muted);
        } else {
            Text(m.name, app->bodyBold.Get(), Rect(x, y, right, y + h), m.hidden ? t.muted : t.ink);
        }
    }
}

void DrawScreens(D2D1_RECT_F area) {
    app->screenRects.assign(app->monitors.size(), {});
    app->rowRects.assign(app->monitors.size(), {});
    if (app->monitors.empty())
        return;
    const float list = std::clamp((area.right - area.left) * 0.42f, 370.f, 440.f);
    DrawMap(Rect(area.left, area.top, area.right - list - 24, area.bottom));
    DrawScreenList(Rect(area.right - list, area.top, area.right, area.bottom));
}

// ---------------------------------------------------------------------------------------------
// Cartes des fenêtres

void DrawCard(Card& c, int i, D2D1_RECT_F r, bool fullyVisible) {
    const auto& t = app->theme;
    bool hot = Hovered(Action::Card, i);
    Fill(r, 12, hot ? t.hover : t.surface);
    Stroke(r, 12, c.selected ? t.accent : t.border, c.selected ? 2.f : 1.f);

    auto preview = Rect(r.left + 10, r.top + 10, r.right - 10, r.bottom - 56);
    Fill(preview, 8, WithAlpha(t.ink, app->dark ? 0.05f : 0.035f));
    if (c.win.minimized || !fullyVisible) {
        // Pas de miniature en direct : l'icône de l'application la remplace.
        float cx = (preview.left + preview.right) / 2, cy = (preview.top + preview.bottom) / 2;
        DrawAppIcon(c, Rect(cx - 16, cy - 24, cx + 16, cy + 8));
        if (c.win.minimized)
            Text(L"Réduite", app->caption.Get(), Rect(preview.left, cy + 10, preview.right, cy + 28), t.muted,
                 DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    PlaceThumbnail(c, Deflate(preview, 2), fullyVisible);

    // Ligne du bas : icône, application, titre, écran.
    float y = r.bottom - 50;
    DrawAppIcon(c, Rect(r.left + 12, y + 9, r.left + 32, y + 29));
    float right = r.right - 12;
    auto check = Rect(right - 22, y + 8, right, y + 30);
    if (c.selected) {
        app->target->FillEllipse(D2D1::Ellipse(D2D1::Point2F((check.left + check.right) / 2, (check.top + check.bottom) / 2), 11, 11),
                                 Brush(t.accent));
        Icon(kCheck, check, t.accentInk);
    } else {
        app->target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F((check.left + check.right) / 2, (check.top + check.bottom) / 2), 10, 10),
                                 Brush(hot ? t.muted : t.border), 1.5f);
    }
    right -= 30;
    if (c.win.locked) {
        Icon(kShield, Rect(right - 18, y + 8, right, y + 30), t.danger);
        right -= 22;
    }
    if (c.screen >= 0 && c.screen < static_cast<int>(app->monitors.size())) {
        ScreenNumber(app->monitors[c.screen], right - 21, y + 8, 21);
        right -= 28;
    }
    Text(c.win.app, app->bodyBold.Get(), Rect(r.left + 40, y + 2, right, y + 22), t.ink);
    Text(c.win.title, app->caption.Get(), Rect(r.left + 40, y + 21, right, y + 39), t.muted);
    AddHit(r, Action::Card, i);
}

void DrawCards(D2D1_RECT_F area) {
    const auto& t = app->theme;
    app->cardsArea = area;
    float aw = area.right - area.left;
    int cols = std::max(1, static_cast<int>((aw + kGap) / (kCardW + kGap)));
    float cw = (aw - kGap * (cols - 1)) / cols;
    int rows = (static_cast<int>(app->cards.size()) + cols - 1) / cols;
    app->contentHeight = rows * (kCardH + kGap);
    float maxScroll = std::max(0.f, app->contentHeight - (area.bottom - area.top));
    app->scroll = std::clamp(app->scroll, 0.f, maxScroll);

    if (app->cards.empty()) {
        Text(L"Aucune fenêtre ouverte.", app->body.Get(), Rect(area.left, area.top + 20, area.right, area.top + 44),
             t.muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    app->target->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_ALIASED);
    for (size_t i = 0; i < app->cards.size(); ++i) {
        int row = static_cast<int>(i) / cols, col = static_cast<int>(i) % cols;
        float x = area.left + col * (cw + kGap), y = area.top + row * (kCardH + kGap) - app->scroll;
        auto r = Rect(x, y, x + cw, y + kCardH);
        bool visible = r.bottom > area.top && r.top < area.bottom;
        if (!visible) {
            PlaceThumbnail(app->cards[i], {}, false);
            continue;
        }
        DrawCard(app->cards[i], static_cast<int>(i), r, Inside(area, r) && !app->dragging);
    }
    app->target->PopAxisAlignedClip();
    // Les zones cliquables doivent rester dans la zone visible.
    for (auto& h : app->hits)
        if (h.action == Action::Card) {
            h.rect.top = std::max(h.rect.top, area.top);
            h.rect.bottom = std::min(h.rect.bottom, area.bottom);
        }

    if (maxScroll > 0) {
        float vh = area.bottom - area.top;
        float th = std::max(30.f, vh * vh / app->contentHeight);
        float ty = area.top + (vh - th) * (app->scroll / maxScroll);
        Fill(Rect(area.right + 8, ty, area.right + 12, ty + th), 2, WithAlpha(t.ink, 0.25f));
    }
}

void DrawModes(float right, float y) {
    const auto& t = app->theme;
    struct Opt {
        const wchar_t* label;
        wchar_t glyph;
    } opts[] = {{L"Garder la taille", kKeep}, {L"Mosaïque", kTiles}, {L"Plein écran", kFull}};
    float widths[3], total = 8;
    for (int i = 0; i < 3; ++i)
        total += widths[i] = TextWidth(app->button.Get(), opts[i].label) + 48;
    float x = right - total;
    auto frame = Rect(x, y, right, y + 38);
    Fill(frame, 10, t.track);
    x += 4;
    int current = static_cast<int>(app->settings.placement);
    for (int i = 0; i < 3; ++i) {
        auto r = Rect(x, y + 4, x + widths[i], y + 34);
        bool on = i == current;
        if (on) {
            Fill(r, 7, t.surface);
            Stroke(r, 7, t.border);
        } else if (Hovered(Action::Mode, i)) {
            Fill(r, 7, WithAlpha(t.surface, 0.5f));
        }
        Icon(opts[i].glyph, Rect(r.left + 12, r.top, r.left + 28, r.bottom), on ? t.accent : t.muted);
        Text(opts[i].label, app->button.Get(), Rect(r.left + 34, r.top, r.right, r.bottom), on ? t.ink : t.muted);
        AddHit(r, Action::Mode, i);
        x += widths[i];
    }
    Text(L"À l'arrivée", app->caption.Get(), Rect(frame.left - 90, y, frame.left - 10, y + 38), t.muted,
         DWRITE_TEXT_ALIGNMENT_TRAILING);
}

void DrawFooter(float w, float h) {
    const auto& t = app->theme;
    float top = h - kFooterH;
    app->target->DrawLine(D2D1::Point2F(0, top), D2D1::Point2F(w, top), Brush(t.border), 1.f);
    int n = Selected();
    float cy = top + (kFooterH - 40) / 2;
    if (n == 0) {
        if (!app->notice.empty() && GetTickCount64() < app->noticeUntil) {
            Icon(kCheck, Rect(kPad, cy, kPad + 18, cy + 40), t.accent);
            Text(app->notice, app->bodyBold.Get(), Rect(kPad + 28, cy, w - kPad, cy + 40), t.ink);
        } else {
            Text(L"Cliquez sur des fenêtres pour les choisir, ou glissez-les directement sur un écran.", app->body.Get(),
                 Rect(kPad, cy, w - kPad, cy + 40), t.muted);
        }
        return;
    }
    std::wstring label = n > 1 ? std::to_wstring(n) + L" fenêtres choisies" : L"1 fenêtre choisie";
    Text(label, app->bodyBold.Get(), Rect(kPad, cy, kPad + 220, cy + 40), t.ink);
    float lw = TextWidth(app->bodyBold.Get(), label);
    auto clear = Rect(kPad + lw + 12, cy + 8, kPad + lw + 100, cy + 32);
    Text(L"Effacer", app->button.Get(), clear, Hovered(Action::SelectNone) ? t.accentHover : t.accent);
    AddHit(clear, Action::SelectNone);

    // Un bouton par écran visible, l'écran d'accueil en premier plan.
    float x = w - kPad;
    const Monitor* home = guard::Home(app->monitors);
    for (int i = static_cast<int>(app->monitors.size()) - 1; i >= 0; --i) {
        const auto& m = app->monitors[i];
        if (m.hidden)
            continue;
        x -= Button(x, cy, 40, ScreenLabel(i), Action::SendTo, i, &m == home, 0, true, true) + 8;
    }
    Text(L"Envoyer vers", app->caption.Get(), Rect(x - 110, cy, x - 4, cy + 40), t.muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
}

} // namespace

std::wstring ScreenLabel(int index) {
    const auto& m = app->monitors[index];
    return L"Écran " + std::to_wstring(m.number) + (m.primary ? L" · principal" : L"");
}

void ReleaseThumbnail(Card& c) {
    if (c.thumb)
        DwmUnregisterThumbnail(c.thumb);
    c.thumb = nullptr;
}

void CreateDeviceIndependent() {
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, app->d2d.GetAddressOf());
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                        reinterpret_cast<IUnknown**>(app->dwrite.GetAddressOf()));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&app->wic));
    const wchar_t* display = HasFamily(L"Segoe UI Variable Display") ? L"Segoe UI Variable Display" : L"Segoe UI";
    const wchar_t* text = HasFamily(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    const wchar_t* icons = HasFamily(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    app->title = MakeFormat(display, 20.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    app->body = MakeFormat(text, 13.5f, DWRITE_FONT_WEIGHT_NORMAL);
    app->bodyBold = MakeFormat(text, 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    app->caption = MakeFormat(text, 12.f, DWRITE_FONT_WEIGHT_NORMAL);
    app->badge = MakeFormat(text, 11.f, DWRITE_FONT_WEIGHT_BOLD);
    app->number = MakeFormat(text, 12.5f, DWRITE_FONT_WEIGHT_BOLD);
    app->button = MakeFormat(text, 13.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    app->icon = MakeFormat(icons, 13.f, DWRITE_FONT_WEIGHT_NORMAL);
    app->iconLarge = MakeFormat(icons, 24.f, DWRITE_FONT_WEIGHT_NORMAL);
    float dashes[] = {4.f, 3.f};
    app->d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                            D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND, 10.f,
                                                            D2D1_DASH_STYLE_CUSTOM, 0.f),
                                dashes, 2, &app->dashed);
}

void ApplyTheme() {
    app->dark = SystemUsesDarkTheme();
    auto& t = app->theme;
    if (app->dark)
        t = {Hex(0x14171D), Hex(0x1C2028), Hex(0x252A34), Hex(0x2E3440), Hex(0xE9EDF3), Hex(0xA0A9B8),
             Hex(0x6B7586), Hex(0x7C5CF5), Hex(0x9279FF), Hex(0xFFFFFF), Hex(0x3CC486), Hex(0xFF6B63),
             Hex(0x2A303B)};
    else
        t = {Hex(0xF4F6FA), Hex(0xFFFFFF), Hex(0xF1F4FA), Hex(0xDCE3EE), Hex(0x1D2737), Hex(0x5F6B7E),
             Hex(0x98A3B5), Hex(0x6A3DE8), Hex(0x5930C9), Hex(0xFFFFFF), Hex(0x1A8F5A), Hex(0xD2423C),
             Hex(0xE3E9F2)};
    EnableDarkMenus(app->dark);
}

void Paint() {
    PAINTSTRUCT ps;
    BeginPaint(app->hwnd, &ps);
    RECT rc;
    GetClientRect(app->hwnd, &rc);
    if (!app->target) {
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                  D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
                                                  app->dpi, app->dpi);
        app->d2d->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(app->hwnd, D2D1::SizeU(rc.right, rc.bottom)),
                                         &app->target);
        app->target->CreateSolidColorBrush(app->theme.ink, &app->brush);
        app->target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    const auto& t = app->theme;
    app->target->BeginDraw();
    app->target->SetTransform(D2D1::Matrix3x2F::Identity());
    app->target->Clear(t.bg);
    app->hits.clear();
    auto size = app->target->GetSize();
    float w = size.width, h = size.height;

    float y = 18;
    DrawScreens(Rect(kPad, y, w - kPad, y + kMapH));
    y += kMapH + 18;

    Text(L"Fenêtres ouvertes", app->bodyBold.Get(), Rect(kPad, y, kPad + 200, y + 38), t.ink);
    Text(std::to_wstring(app->cards.size()), app->caption.Get(), Rect(kPad + 136, y, kPad + 180, y + 38), t.muted);
    auto all = Rect(kPad + 170, y + 8, kPad + 290, y + 30);
    Text(L"Tout choisir", app->button.Get(), all, Hovered(Action::SelectAll) ? t.accentHover : t.accent);
    AddHit(all, Action::SelectAll);
    DrawModes(w - kPad, y);
    y += 50;

    DrawCards(Rect(kPad, y, w - kPad, h - kFooterH - 8));
    DrawFooter(w, h);

    // Fantôme de glisser-déposer.
    if (app->dragging && app->pressCard >= 0 && app->pressCard < static_cast<int>(app->cards.size())) {
        int n = app->cards[app->pressCard].selected ? std::max(1, Selected()) : 1;
        std::wstring label = n > 1 ? std::to_wstring(n) + L" fenêtres" : app->cards[app->pressCard].win.app;
        float lw = std::min(260.f, TextWidth(app->bodyBold.Get(), label)) + 52;
        auto r = Rect(app->dragPt.x + 12, app->dragPt.y + 10, app->dragPt.x + 12 + lw, app->dragPt.y + 46);
        Fill(r, 18, t.accent);
        DrawAppIcon(app->cards[app->pressCard], Rect(r.left + 12, r.top + 8, r.left + 32, r.top + 28));
        Text(label, app->bodyBold.Get(), Rect(r.left + 40, r.top, r.right - 10, r.bottom), t.accentInk);
    }

    if (app->target->EndDraw() == D2DERR_RECREATE_TARGET) {
        app->target.Reset();
        app->brush.Reset();
        for (auto& c : app->cards) {
            c.icon.Reset();
            c.iconTried = false;
        }
    }
    EndPaint(app->hwnd, &ps);
}

} // namespace nid::ui
