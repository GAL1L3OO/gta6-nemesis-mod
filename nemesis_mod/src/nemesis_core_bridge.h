// Leonida Nemesis v1.1 — Ponte C-ABI com nemesis_core.dll (Rust) & Persistencia Segura (by LucVoid)
// Zero std::thread().detach(): debounce no fiber do script elimina 100% dos crashes (CTD) no hot-reload (Insert)
#pragma once
#include "nemesis_api.h"
#include "nemesis_config.h"
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace nemesis {

using FnInit          = NemesisEngine* (*)(uint64_t);
using FnPushEventJson = char* (*)(NemesisEngine*, const char*);
using FnRegisterNpc   = char* (*)(NemesisEngine*, const char*);
using FnGetNpcJson    = char* (*)(NemesisEngine*, uint64_t);
using FnDecay         = char* (*)(NemesisEngine*);
using FnNextEncounter = char* (*)(NemesisEngine*);
using FnSave          = char* (*)(NemesisEngine*, const char*);
using FnLoad          = char* (*)(NemesisEngine*, const char*);
using FnFreeString    = void (*)(char*);
using FnShutdown      = void (*)(NemesisEngine*);

struct CoreBridge {
    HMODULE         dll = nullptr;
    NemesisEngine*  engine = nullptr;
    FnInit          init = nullptr;
    FnPushEventJson push_event_json = nullptr;
    FnRegisterNpc   register_npc = nullptr;
    FnGetNpcJson    get_npc_json = nullptr;
    FnDecay         decay = nullptr;
    FnNextEncounter next_encounter_json = nullptr;
    FnSave          save = nullptr;
    FnLoad          load = nullptr;
    FnFreeString    free_string = nullptr;
    FnShutdown      shutdown = nullptr;

    bool ready() const {
        return dll && engine && push_event_json && next_encounter_json && save && free_string && shutdown;
    }

    static std::string escapeJson(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (unsigned char c : s) {
            if (c == '"') out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += ' ';
            else if (c == '\r' || c == '\t') out += ' ';
            else if (c >= 0x20) out += static_cast<char>(c);
        }
        return out;
    }

    void syncRival(const RivalProfile& r, const char* rankTitle) {
        if (!ready() || !register_npc) return;
        std::ostringstream js;
        js << "{\"id\":" << r.id
           << ",\"nome\":\"" << escapeJson(r.name) << "\""
           << ",\"faccao\":\"" << escapeJson(r.faction) << "\""
           << ",\"patente\":\"" << escapeJson(rankTitle ? rankTitle : "Rival") << "\""
           << ",\"status\":\"" << (r.status == STATUS_DEAD ? "morto" : "ativo") << "\""
           << ",\"reputacao\":" << r.revenge << "}";
        char* resp = register_npc(engine, js.str().c_str());
        if (resp) free_string(resp);
    }

    void pushEvent(const RivalProfile& r, const char* rankTitle, const char* kind, const std::string& detail) {
        if (!ready()) return;
        std::ostringstream js;
        js << "{\"npc_id\":" << r.id
           << ",\"kind\":\"" << escapeJson(kind ? kind : "rancor") << "\""
           << ",\"context\":\"" << escapeJson(detail) << "\""
           << ",\"nome\":\"" << escapeJson(r.name) << "\""
           << ",\"faccao\":\"" << escapeJson(r.faction) << "\""
           << ",\"patente\":\"" << escapeJson(rankTitle ? rankTitle : "Rival") << "\"}";
        char* resp = push_event_json(engine, js.str().c_str());
        if (resp) free_string(resp);
    }

    void applyDecay() {
        if (!ready() || !decay) return;
        char* resp = decay(engine);
        if (resp) free_string(resp);
    }

    // Extrai as ultimas linhas do array "historico":[...] retornado por nemesis_get_npc_json
    std::vector<std::string> fetchRivalHistory(uint64_t npcId, size_t maxEntries = 5) const {
        std::vector<std::string> lines;
        if (!ready() || !get_npc_json) return lines;
        char* raw = get_npc_json(engine, npcId);
        if (!raw) return lines;
        std::string s(raw);
        free_string(raw);

        size_t keyPos = s.find("\"historico\"");
        if (keyPos == std::string::npos) return lines;
        size_t lb = s.find('[', keyPos);
        size_t rb = (lb != std::string::npos) ? s.find(']', lb) : std::string::npos;
        if (lb == std::string::npos || rb == std::string::npos || rb <= lb) return lines;

        size_t pos = lb + 1;
        while (pos < rb) {
            size_t q1 = s.find('"', pos);
            if (q1 == std::string::npos || q1 >= rb) break;
            std::string entry;
            size_t i = q1 + 1;
            while (i < rb) {
                if (s[i] == '\\' && i + 1 < rb) {
                    entry += s[i + 1];
                    i += 2;
                    continue;
                }
                if (s[i] == '"') break;
                entry += s[i];
                ++i;
            }
            if (!entry.empty()) lines.push_back(entry);
            pos = i + 1;
        }
        if (lines.size() > maxEntries) {
            lines.erase(lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(lines.size() - maxEntries));
        }
        return lines;
    }

    void saveState(const std::string& statePath) {
        if (!ready() || statePath.empty()) return;
        char* resp = save(engine, statePath.c_str());
        if (resp) free_string(resp);
    }

    void resetEngine(uint64_t seed) {
        if (!dll || !shutdown || !init) return;
        if (engine) {
            shutdown(engine);
            engine = nullptr;
        }
        engine = init(seed);
    }

    void unload() {
        if (engine && shutdown) {
            shutdown(engine);
            engine = nullptr;
        }
        if (dll) {
            FreeLibrary(dll);
            dll = nullptr;
        }
        init = nullptr;
        push_event_json = nullptr;
        register_npc = nullptr;
        get_npc_json = nullptr;
        decay = nullptr;
        next_encounter_json = nullptr;
        save = nullptr;
        load = nullptr;
        free_string = nullptr;
        shutdown = nullptr;
    }
};

} // namespace nemesis
