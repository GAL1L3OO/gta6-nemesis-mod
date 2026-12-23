// Living Leonida v1.1 — Shared GTA VI-Style Frosted-Glass UI, 3D World Tags & ViceHook Dynamic Compat (by LucVoid)
// Compativel com ViceHook 0.6..0.11+ via GetProcAddress (sem imports duros que quebram builds anteriores)
#pragma once
#include "natives.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace leonida {

// Paleta inspirada no HUD moderno do GTA VI (0xRRGGBBAA)
static constexpr uint32_t kColNemesisHostile = 0xE15B64FF; // Coral/Vermelho: Rivais / Alerta
static constexpr uint32_t kColNemesisAlly    = 0x67C6F0FF; // Ciano: Aliados
static constexpr uint32_t kColPolice         = 0x5B9BF8FF; // Azul VCPD: Policia
static constexpr uint32_t kColHonorGood      = 0x58D68DFF; // Verde esmeralda: Honra positiva / Acalmar / Poupar
static constexpr uint32_t kColHonorBad       = 0xF59E56FF; // Ambar/Laranja: Tensao / Humilhar / Honra negativa
static constexpr uint32_t kColTurfWars       = 0xC084FCFF; // Lilas: Gangues / Missao
static constexpr uint32_t kColRealEstate     = 0x4ADE80FF; // Verde menta: Imoveis
static constexpr uint32_t kColUsedCars       = 0xFCD34DFF; // Dourado: Bounty / Destaque
static constexpr uint32_t kColGlassBg        = 0x0B0E14D8; // Vidro escuro fosco principal
static constexpr uint32_t kColGlassHeader    = 0x131924EE; // Cabecalho vidro escuro
static constexpr uint32_t kColGlassRowSel    = 0x1E293BE8; // Linha selecionada sutil
static constexpr uint32_t kColTextPrimary    = 0xF8FAFCFF;
static constexpr uint32_t kColTextSecondary  = 0xCBD5E1EB;
static constexpr uint32_t kColTextMuted      = 0x94A3B8E0;

// Dynamic bindings para funcoes adicionadas no ViceHook 0.6..0.11+
struct VhDynamicApi {
    using FnDrawTextFont = void (*)(const char*, float, float, float, uint32_t, int, int);
    using FnGetTextWidth = float (*)(const char*, float);
    using FnDrawLine     = void (*)(float, float, float, float, float, uint32_t);
    using FnGetPadState  = BOOL (*)(VhPad*);
    using FnGetFlowState = BOOL (*)(VhFlow*);

    bool initialized = false;
    FnDrawTextFont pDrawTextFont = nullptr;
    FnGetTextWidth pGetTextWidth = nullptr;
    FnDrawLine     pDrawLine     = nullptr;
    FnGetPadState  pGetPadState  = nullptr;
    FnGetFlowState pGetFlowState = nullptr;

    void ensureInit() {
        if (initialized) return;
        initialized = true;
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        if (!vh) {
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&scriptRegister), &vh);
        }
        if (!vh) return;
        pDrawTextFont = reinterpret_cast<FnDrawTextFont>(GetProcAddress(vh, "drawTextFont"));
        pGetTextWidth = reinterpret_cast<FnGetTextWidth>(GetProcAddress(vh, "getTextWidth"));
        pDrawLine     = reinterpret_cast<FnDrawLine>(GetProcAddress(vh, "drawLine"));
        pGetPadState  = reinterpret_cast<FnGetPadState>(GetProcAddress(vh, "getPadState"));
        pGetFlowState = reinterpret_cast<FnGetFlowState>(GetProcAddress(vh, "getFlowState"));
    }
};

inline VhDynamicApi& vhApi() {
    static VhDynamicApi api;
    api.ensureInit();
    return api;
}

inline uint32_t scaleAlpha(uint32_t rgba, float alpha) {
    if (alpha <= 0.0f) return rgba & 0xFFFFFF00u;
    if (alpha >= 1.0f) return rgba;
    uint32_t a = static_cast<uint32_t>((rgba & 0xFFu) * alpha);
    if (a > 255u) a = 255u;
    return (rgba & 0xFFFFFF00u) | a;
}

inline void drawStyledText(const char* utf8, float x, float y, float size, uint32_t rgba, int align = 0, int font = 0) {
    if (!utf8 || !utf8[0]) return;
    auto& api = vhApi();
    if (api.pDrawTextFont) {
        api.pDrawTextFont(utf8, x, y, size, rgba, align, font);
    } else {
        drawText(utf8, x, y, size, rgba, align);
    }
}

inline float measureTextWidth(const char* utf8, float size) {
    if (!utf8 || !utf8[0]) return 0.0f;
    auto& api = vhApi();
    if (api.pGetTextWidth) {
        float w = api.pGetTextWidth(utf8, size);
        if (w > 0.0f) return w;
    }
    // Fallback aproximado seguro (16:9 medio)
    size_t chars = std::strlen(utf8);
    return static_cast<float>(chars) * size * 0.36f;
}

inline std::string clipTextToWidth(const std::string& text, float size, float maxWidth) {
    if (text.empty() || maxWidth <= 0.01f) return text;
    if (measureTextWidth(text.c_str(), size) <= maxWidth) return text;
    std::string out = text;
    while (out.size() > 4) {
        // Remove UTF-8 codepoint do fim com seguranca
        do {
            out.pop_back();
        } while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0u) == 0x80u);
        std::string cand = out + "...";
        if (measureTextWidth(cand.c_str(), size) <= maxWidth) {
            return cand;
        }
    }
    return out;
}

inline void drawClippedText(const std::string& text, float x, float y, float size, float maxWidth,
                            uint32_t rgba, int align = 0, int font = 0) {
    std::string clipped = clipTextToWidth(text, size, maxWidth);
    drawStyledText(clipped.c_str(), x, y, size, rgba, align, font);
}

// Leitor seguro de controle via ViceHook getPadState (suporta Xbox XInput + PlayStation DualSense/SDL3 no LARP)
inline bool readMergedPad(VhPad* out) {
    if (!out) return false;
    std::memset(out, 0, sizeof(VhPad));
    auto& api = vhApi();
    return api.pGetPadState ? (api.pGetPadState(out) != FALSE) : false;
}

// Detecta se ha uma missao da historia em andamento via ViceHook getFlowState (cacheado a cada 400ms)
inline bool isStoryMissionActive() {
    static ULONGLONG lastCheckMs = 0;
    static bool cachedActive = false;
    ULONGLONG now = GetTickCount64();
    if (now - lastCheckMs < 400) return cachedActive;
    lastCheckMs = now;

    auto& api = vhApi();
    if (!api.pGetFlowState) {
        cachedActive = false;
        return false;
    }
    VhFlow flow{};
    if (!api.pGetFlowState(&flow)) {
        cachedActive = false;
        return false;
    }
    // Quando o runner da historia esta rodando mas ticking==FALSE (ou busy==TRUE), uma missao/cena segura o flow
    cachedActive = (flow.running != FALSE && flow.ticking == FALSE) || (flow.busy != FALSE);
    return cachedActive;
}

// Projecao 3D -> 2D segura com slots alinhados em 8 bytes para a VM 64-bit do GTA VI
inline bool worldToScreen(const Vector3& worldPos, float& outX, float& outY) {
    if (!nativeExists(0x3374F13934AF2850ull)) return false;
    alignas(8) uint64_t rawX = 0;
    alignas(8) uint64_t rawY = 0;
    BOOL ok = GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(
        worldPos,
        reinterpret_cast<Any>(&rawX),
        reinterpret_cast<Any>(&rawY)
    );
    if (!ok) return false;
    float sx = 0.0f, sy = 0.0f;
    std::memcpy(&sx, &rawX, sizeof(float));
    std::memcpy(&sy, &rawY, sizeof(float));
    if (!std::isfinite(sx) || !std::isfinite(sy)) return false;
    if (sx < 0.03f || sx > 0.97f || sy < 0.03f || sy > 0.93f) return false;
    outX = sx;
    outY = sy;
    return true;
}

struct PopupItem {
    std::string key;        // Chave semantica para atualizacao in-place (ex: "PROVOKE", "DEFUSE")
    std::string title;      // Linha principal curta
    std::string body;       // Subtitulo sutil opcional
    uint32_t    accent;     // Linha vertical fina de acento
    ULONGLONG   createdMs;
    ULONGLONG   durationMs;
};

class NativePopupQueue {
public:
    void push(const std::string& tag, const std::string& title, const std::string& body,
              uint32_t accent = kColNemesisHostile, ULONGLONG durationMs = 3200) {
        ULONGLONG now = GetTickCount64();
        ULONGLONG dur = clampDuration(durationMs);

        // Atualizacao in-place imediata para tags interativas (feedback instantaneo sem empilhar toasts)
        if (!tag.empty() && (tag == "TENSAO" || tag == "AMENIZANDO" || tag == "AMIZADE" || tag == "CONFIG")) {
            for (auto& p : items_) {
                if (p.key == tag) {
                    p.title = title;
                    p.body = body;
                    p.accent = accent;
                    p.createdMs = (now > 220) ? (now - 220) : now; // Mantem opaco sem piscar fade-in
                    p.durationMs = dur;
                    return;
                }
            }
        }

        // Anti-spam: evita repetir exatamente o mesmo titulo+corpo em menos de 2.8s
        for (const auto& p : items_) {
            if (p.title == title && p.body == body && (now - p.createdMs < 2800)) {
                return;
            }
        }

        if (!items_.empty() && (now - items_.back().createdMs < 550) && items_.back().key == tag) {
            items_.back() = PopupItem{tag, title, body, accent, now, dur};
            return;
        }

        items_.push_back(PopupItem{tag, title, body, accent, now, dur});
        while (items_.size() > 3) {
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

        const float baseX = 0.014f;
        const float baseY = 0.018f;
        const float cardW = 0.235f;
        const float gapY  = 0.006f;

        float cursorY = baseY;
        size_t maxShow = items_.size() < 2 ? items_.size() : 2;
        for (size_t i = 0; i < maxShow; ++i) {
            const PopupItem& p = items_[items_.size() - 1 - i];
            ULONGLONG age = now - p.createdMs;
            ULONGLONG rem = (p.durationMs > age) ? (p.durationMs - age) : 0;

            float alpha = 1.0f;
            float slideX = 0.0f;
            if (age < 200) {
                float t = static_cast<float>(age) / 200.0f;
                float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
                alpha = ease;
                slideX = -0.012f * (1.0f - ease);
            } else if (rem < 420) {
                float t = static_cast<float>(rem) / 420.0f;
                alpha = t * t;
            }
            if (alpha < 0.02f) continue;

            const bool hasBody = !p.body.empty();
            const float cardH = hasBody ? 0.046f : 0.029f;
            const float x = baseX + slideX;
            const float y = cursorY;

            drawRect(x, y, cardW, cardH, scaleAlpha(0x0B0E14C8, alpha));
            drawRect(x, y + 0.004f, 0.0024f, cardH - 0.008f, scaleAlpha(p.accent, alpha));

            drawClippedText(p.title, x + 0.0085f, y + (hasBody ? 0.0055f : 0.0065f),
                            0.0132f, cardW - 0.014f, scaleAlpha(kColTextPrimary, alpha), 0, 0);
            if (hasBody) {
                drawClippedText(p.body, x + 0.0085f, y + 0.0240f,
                                0.0112f, cardW - 0.014f, scaleAlpha(kColTextSecondary, alpha), 0, 0);
            }

            cursorY += cardH + gapY;
        }
    }

private:
    static ULONGLONG clampDuration(ULONGLONG ms) {
        if (ms < 1600) return 1600;
        if (ms > 4800) return 4800;
        return ms;
    }

    std::vector<PopupItem> items_;
};

// Banner cinematografico sutil de Reencontro / Vendetta (estilo GTA VI)
class VendettaIntroBanner {
public:
    void trigger(const std::string& header, const std::string& nameAndTitle,
                 const std::string& memoryLine, uint32_t accent, ULONGLONG durationMs = 3600) {
        header_ = header;
        nameTitle_ = nameAndTitle;
        memory_ = memoryLine;
        accent_ = accent;
        startMs_ = GetTickCount64();
        durationMs_ = durationMs;
        active_ = true;
    }

    void draw() {
        if (!active_) return;
        ULONGLONG now = GetTickCount64();
        ULONGLONG age = now - startMs_;
        if (age >= durationMs_) {
            active_ = false;
            return;
        }
        ULONGLONG rem = durationMs_ - age;
        float alpha = 1.0f;
        if (age < 260) {
            float t = static_cast<float>(age) / 260.0f;
            alpha = 1.0f - (1.0f - t) * (1.0f - t);
        } else if (rem < 500) {
            float t = static_cast<float>(rem) / 500.0f;
            alpha = t * t;
        }
        const float bw = 0.34f;
        const float bh = 0.078f;
        const float bx = (1.0f - bw) * 0.5f;
        const float by = 0.105f;

        drawRect(bx, by, bw, bh, scaleAlpha(0x090C12DC, alpha));
        drawRect(bx, by, bw, 0.0028f, scaleAlpha(accent_, alpha));
        drawClippedText(header_, bx + 0.5f * bw, by + 0.007f, 0.0118f, bw - 0.02f,
                        scaleAlpha(accent_, alpha), 1, 2);
        drawClippedText(nameTitle_, bx + 0.5f * bw, by + 0.025f, 0.0195f, bw - 0.02f,
                        scaleAlpha(kColTextPrimary, alpha), 1, 2);
        drawClippedText(memory_, bx + 0.5f * bw, by + 0.053f, 0.0120f, bw - 0.02f,
                        scaleAlpha(kColTextSecondary, alpha), 1, 0);
    }

private:
    bool active_ = false;
    std::string header_;
    std::string nameTitle_;
    std::string memory_;
    uint32_t accent_ = kColNemesisHostile;
    ULONGLONG startMs_ = 0;
    ULONGLONG durationMs_ = 3600;
};

// Prompt sutil de interacao estilo GTA VI (canto inferior central discreto)
inline void drawSubtlePrompt(const char* title, const char* hint, uint32_t accent) {
    const float pw = 0.310f;
    const float ph = 0.050f;
    const float px = (1.0f - pw) * 0.5f;
    const float py = 0.865f;
    drawRect(px, py, pw, ph, 0x0B0E14D4);
    drawRect(px, py + 0.005f, 0.0026f, ph - 0.010f, accent);
    drawClippedText(title ? title : "", px + 0.010f, py + 0.006f, 0.0136f, pw - 0.018f, kColTextPrimary, 0, 0);
    drawClippedText(hint ? hint : "",  px + 0.010f, py + 0.026f, 0.0116f, pw - 0.018f, kColTextSecondary, 0, 0);
}

// Micro-tag 3D flutuante no mundo com barra de progresso opcional (ex: Ligando VCPD 2.4s, Provocacao, Fala)
inline void drawWorldFloatingTag(const Vector3& worldHeadPos, const std::string& line1,
                                 const std::string& line2, float progress01, uint32_t accent) {
    float sx = 0.0f, sy = 0.0f;
    if (!worldToScreen(worldHeadPos, sx, sy)) return;

    const bool hasLine2 = !line2.empty();
    const bool hasBar   = (progress01 >= 0.0f);
    const float tw = 0.165f;
    const float th = 0.026f + (hasLine2 ? 0.016f : 0.0f) + (hasBar ? 0.008f : 0.0f);
    const float tx = std::max(0.01f, std::min(0.99f - tw, sx - tw * 0.5f));
    const float ty = std::max(0.02f, sy - th - 0.012f);

    drawRect(tx, ty, tw, th, 0x0B0E14CC);
    drawRect(tx, ty, 0.0022f, th, accent);
    drawClippedText(line1, tx + 0.0065f, ty + 0.004f, 0.0118f, tw - 0.011f, kColTextPrimary, 0, 0);
    if (hasLine2) {
        drawClippedText(line2, tx + 0.0065f, ty + 0.0195f, 0.0104f, tw - 0.011f, kColTextSecondary, 0, 0);
    }
    if (hasBar) {
        float clamped = std::max(0.0f, std::min(1.0f, progress01));
        float barY = ty + th - 0.0065f;
        drawRect(tx + 0.0065f, barY, tw - 0.013f, 0.0036f, 0x1E293BCC);
        drawRect(tx + 0.0065f, barY, (tw - 0.013f) * clamped, 0.0036f, accent);
    }
}

static constexpr WORD kPadA     = 0x1000;
static constexpr WORD kPadB     = 0x2000;
static constexpr WORD kPadX     = 0x4000;
static constexpr WORD kPadY     = 0x8000;
static constexpr WORD kPadDUp   = 0x0001;
static constexpr WORD kPadDDown = 0x0002;
static constexpr WORD kPadDLeft = 0x0004;
static constexpr WORD kPadDRight= 0x0008;
static constexpr WORD kPadLB    = 0x0100;
static constexpr WORD kPadRB    = 0x0200;

} // namespace leonida
