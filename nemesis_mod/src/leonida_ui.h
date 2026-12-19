// Living Leonida v1.1 — Shared GTA VI-Style Subtle Corner Toast UI & Controller Helper (by LucVoid)
// Shared across: nemesis_mod.asi, leonida_turf_wars.asi, leonida_safehouses.asi, leonida_used_cars.asi
#pragma once
#include "main.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace leonida {

// Paleta sutil inspirada no HUD moderno do GTA VI (0xRRGGBBAA)
static constexpr uint32_t kColNemesisHostile = 0xE15B64FF; // Coral/Vermelho suave: Rivais / Alerta
static constexpr uint32_t kColNemesisAlly    = 0x67C6F0FF; // Ciano suave: Aliados
static constexpr uint32_t kColPolice         = 0x5B9BF8FF; // Azul suave: Policia
static constexpr uint32_t kColHonorGood      = 0x58D68DFF; // Verde suave: Honra positiva / Acalmar
static constexpr uint32_t kColHonorBad       = 0xF59E56FF; // Ambar suave: Honra negativa
static constexpr uint32_t kColTurfWars       = 0xC084FCFF; // Lilas suave: Gangues
static constexpr uint32_t kColRealEstate     = 0x4ADE80FF; // Verde menta suave: Imoveis
static constexpr uint32_t kColUsedCars       = 0xFCD34DFF; // Dourado suave: Carros Usados

struct PopupItem {
    std::string title;      // Linha principal curta
    std::string body;       // Subtitulo sutil opcional
    uint32_t    accent;     // Linha vertical fina de acento
    ULONGLONG   createdMs;
    ULONGLONG   durationMs;
};

class NativePopupQueue {
public:
    // Mantem a assinatura compativel (tag e ignorado visualmente para manter o estilo limpo GTA VI)
    void push(const std::string& /*tag*/, const std::string& title, const std::string& body,
              uint32_t accent = kColNemesisHostile, ULONGLONG durationMs = 3200) {
        ULONGLONG now = GetTickCount64();

        // Anti-spam: evita repetir o mesmo titulo em menos de 3.5s
        for (const auto& p : items_) {
            if (p.title == title && (now - p.createdMs < 3500)) {
                return;
            }
        }
        // Rate limit global suave: se chegou outro aviso em menos de 700ms, substitui o mais recente em vez de empilhar
        if (!items_.empty() && (now - items_.back().createdMs < 700)) {
            items_.back() = PopupItem{title, body, accent, now, clampDuration(durationMs)};
            return;
        }

        items_.push_back(PopupItem{title, body, accent, now, clampDuration(durationMs)});
        // No maximo 2 toasts sutis na fila (nunca bombardeia a tela)
        while (items_.size() > 2) {
            items_.erase(items_.begin());
        }
    }

    void draw() {
        if (items_.empty()) return;
        ULONGLONG now = GetTickCount64();

        for (size_t i = 0; i < items_.size(); ) {
            if (now - items_[i].createdMs >= items_[i].durationMs) {
                items_.erase(items_.begin() + i);
            } else {
                ++i;
            }
        }
        if (items_.empty()) return;

        // Estilo GTA VI: toast minimalista, translúcido e discreto bem no cantinho superior esquerdo
        const float baseX = 0.014f;
        const float baseY = 0.018f;
        const float cardW = 0.215f;
        const float gapY  = 0.006f;

        float cursorY = baseY;
        size_t maxShow = items_.size() < 2 ? items_.size() : 2;
        for (size_t i = 0; i < maxShow; ++i) {
            const PopupItem& p = items_[items_.size() - 1 - i];
            ULONGLONG age = now - p.createdMs;
            ULONGLONG rem = (p.durationMs > age) ? (p.durationMs - age) : 0;

            float alpha = 1.0f;
            float slideX = 0.0f;
            if (age < 220) {
                float t = static_cast<float>(age) / 220.0f;
                float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
                alpha = ease;
                slideX = -0.014f * (1.0f - ease);
            } else if (rem < 450) {
                float t = static_cast<float>(rem) / 450.0f;
                alpha = t * t;
            }
            if (alpha < 0.02f) continue;

            const bool hasBody = !p.body.empty();
            const float cardH = hasBody ? 0.044f : 0.028f;
            const float x = baseX + slideX;
            const float y = cursorY;

            auto scaleAlpha = [alpha](uint32_t rgba) -> uint32_t {
                uint32_t a = static_cast<uint32_t>((rgba & 0xFFu) * alpha);
                if (a > 255u) a = 255u;
                return (rgba & 0xFFFFFF00u) | a;
            };

            // Vidro escuro fosco translucido + fio fino de acento na esquerda (sem bordas pesadas nem barra de progresso)
            drawRect(x, y, cardW, cardH, scaleAlpha(0x0B0E14BE));
            drawRect(x, y + 0.004f, 0.0022f, cardH - 0.008f, scaleAlpha(p.accent));

            // Tipografia moderna limpa (Segoe UI SemiBold, font 0)
            drawTextFont(p.title.c_str(), x + 0.0085f, y + (hasBody ? 0.0055f : 0.0065f),
                         0.0130f, scaleAlpha(0xF8FAFCFF), 0, 0);
            if (hasBody) {
                drawTextFont(p.body.c_str(), x + 0.0085f, y + 0.0235f,
                             0.0110f, scaleAlpha(0xB6C0CCEB), 0, 0);
            }

            cursorY += cardH + gapY;
        }
    }

private:
    static ULONGLONG clampDuration(ULONGLONG ms) {
        if (ms < 1800) return 1800;
        if (ms > 3800) return 3800;
        return ms;
    }

    std::vector<PopupItem> items_;
};

// Prompt sutil de interacao estilo GTA VI (canto inferior central discreto)
inline void drawSubtlePrompt(const char* title, const char* hint, uint32_t accent) {
    const float pw = 0.255f;
    const float ph = 0.046f;
    const float px = (1.0f - pw) * 0.5f;
    const float py = 0.875f;
    drawRect(px, py, pw, ph, 0x0B0E14C4);
    drawRect(px, py + 0.005f, 0.0024f, ph - 0.010f, accent);
    drawTextFont(title, px + 0.009f, py + 0.006f, 0.0132f, 0xF8FAFCFF, 0, 0);
    drawTextFont(hint,  px + 0.009f, py + 0.0245f, 0.0112f, 0xCBD5E1EB, 0, 0);
}

// Leitor seguro de controle via ViceHook getPadState (suporta Xbox XInput + PlayStation SDL3 no LARP)
inline bool readMergedPad(VhPad* out) {
    if (!out) return false;
    std::memset(out, 0, sizeof(VhPad));
    using FnGetPadState = BOOL (*)(VhPad*);
    static FnGetPadState fn = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        if (vh) {
            fn = reinterpret_cast<FnGetPadState>(GetProcAddress(vh, "getPadState"));
        }
    }
    return fn ? (fn(out) != FALSE) : false;
}

static constexpr WORD kPadA     = 0x1000;
static constexpr WORD kPadB     = 0x2000;
static constexpr WORD kPadX     = 0x4000;
static constexpr WORD kPadY     = 0x8000;
static constexpr WORD kPadDUp   = 0x0001;
static constexpr WORD kPadDDown = 0x0002;

} // namespace leonida
