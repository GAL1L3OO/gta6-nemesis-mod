use crate::engine::NemesisEngine;
use crate::storage;
use serde::Deserialize;
use std::ffi::{CStr, CString};
use std::os::raw::c_char;

/// Campos de entrada para registro/atualização de NPC via JSON.
#[derive(Debug, Deserialize)]
struct RegistroNpcEntrada {
    id: u64,
    nome: String,
    faccao: String,
    patente: String,
    #[serde(default)]
    status: Option<String>,
    #[serde(default)]
    reputacao: Option<i32>,
    #[serde(default)]
    historico: Option<Vec<String>>,
}

fn cstring_segura(s: String) -> *mut c_char {
    let limpo = s.replace('\0', " ");
    CString::new(limpo)
        .unwrap_or_else(|_| CString::new("{\"erro\":\"cstring\"}").unwrap())
        .into_raw()
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_init(seed: u64) -> *mut std::ffi::c_void {
    let engine = Box::new(NemesisEngine::novo(seed));
    Box::into_raw(engine) as *mut std::ffi::c_void
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_push_event_json(
    engine: *mut std::ffi::c_void,
    json: *const c_char,
) -> *mut c_char {
    if engine.is_null() || json.is_null() {
        return cstring_segura("{\"erro\":\"engine ou json nulo\"}".to_string());
    }

    let json_str = unsafe { CStr::from_ptr(json).to_string_lossy().into_owned() };

    let evento: serde_json::Value = match serde_json::from_str(&json_str) {
        Ok(v) => v,
        Err(_) => {
            return cstring_segura("{\"erro\":\"json invalido\"}".to_string());
        }
    };

    // Aceita tanto o schema Rust (tipo/alvo_id/detalhes) quanto o schema C++ (kind/npc_id/context)
    let tipo = match evento
        .get("tipo")
        .or_else(|| evento.get("kind"))
        .and_then(|v| v.as_str())
    {
        Some(t) => t.to_string(),
        None => {
            return cstring_segura("{\"erro\":\"campo tipo/kind ausente\"}".to_string());
        }
    };

    let alvo_id = match evento
        .get("alvo_id")
        .or_else(|| evento.get("npc_id"))
        .and_then(|v| v.as_u64())
    {
        Some(a) => a,
        None => {
            return cstring_segura(
                "{\"erro\":\"campo alvo_id/npc_id ausente ou invalido\"}".to_string(),
            );
        }
    };

    let detalhes = evento
        .get("detalhes")
        .or_else(|| evento.get("context"))
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .to_string();

    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };

    // Se o C++ enviou nome/faccao/patente junto com o evento, sincroniza ou cria o NPC automaticamente
    let nome_opt = evento.get("nome").or_else(|| evento.get("name")).and_then(|v| v.as_str());
    let fac_opt = evento.get("faccao").or_else(|| evento.get("faction")).and_then(|v| v.as_str());
    let pat_opt = evento.get("patente").or_else(|| evento.get("rank_label")).and_then(|v| v.as_str());
    if nome_opt.is_some() || fac_opt.is_some() || pat_opt.is_some() {
        engine.sincronizar_npc(
            alvo_id,
            nome_opt.unwrap_or("Rival"),
            fac_opt.unwrap_or("Leonida"),
            pat_opt.unwrap_or("Rival"),
        );
    }

    engine.push_event(&tipo, alvo_id, &detalhes);

    if let Some(npc) = engine.obter_npc(alvo_id) {
        let npc_json = storage::npc_para_json(npc);
        cstring_segura(format!("{{\"status\":\"ok\",\"npc\":{}}}", npc_json))
    } else {
        cstring_segura("{\"status\":\"ok\",\"npc\":null}".to_string())
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_register_npc(
    engine: *mut std::ffi::c_void,
    json: *const c_char,
) -> *mut c_char {
    if engine.is_null() || json.is_null() {
        return cstring_segura("{\"erro\":\"engine ou json nulo\"}".to_string());
    }

    let json_str = unsafe { CStr::from_ptr(json).to_string_lossy().into_owned() };

    let entrada: RegistroNpcEntrada = match serde_json::from_str(&json_str) {
        Ok(v) => v,
        Err(e) => {
            return cstring_segura(format!("{{\"erro\":\"json invalido: {}\"}}", e));
        }
    };

    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
    let resultado = engine.registrar_npc(
        entrada.id,
        &entrada.nome,
        &entrada.faccao,
        &entrada.patente,
        entrada.status.as_deref(),
        entrada.reputacao,
        entrada.historico,
    );
    if resultado.duplicado {
        engine.sincronizar_npc(
            entrada.id,
            &entrada.nome,
            &entrada.faccao,
            &entrada.patente,
        );
    }

    let json_resultado = serde_json::to_string(&resultado)
        .unwrap_or_else(|e| format!("{{\"erro\":\"serializacao: {}\"}}", e));
    cstring_segura(json_resultado)
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_get_npc_json(
    engine: *mut std::ffi::c_void,
    npc_id: u64,
) -> *mut c_char {
    if engine.is_null() {
        return cstring_segura("{\"erro\":\"engine nulo\"}".to_string());
    }
    let engine = unsafe { &*(engine as *mut NemesisEngine) };
    match engine.obter_npc(npc_id) {
        Some(npc) => cstring_segura(storage::npc_para_json(npc)),
        None => cstring_segura("{\"erro\":\"nao_encontrado\"}".to_string()),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_decay(engine: *mut std::ffi::c_void) -> *mut c_char {
    if engine.is_null() {
        return cstring_segura("{\"erro\":\"engine nulo\"}".to_string());
    }
    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
    engine.evoluir_reputacao();
    cstring_segura("{\"status\":\"ok\"}".to_string())
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_next_encounter_json(
    engine: *mut std::ffi::c_void,
) -> *mut c_char {
    if engine.is_null() {
        return cstring_segura("{\"erro\":\"engine nulo\"}".to_string());
    }
    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
    if let Some(id) = engine.proximo_encontro() {
        cstring_segura(format!("{{\"proximo_encontro_id\":{}}}", id))
    } else {
        cstring_segura("{\"proximo_encontro_id\":null}".to_string())
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_load(
    engine: *mut std::ffi::c_void,
    caminho: *const c_char,
) -> *mut c_char {
    if engine.is_null() || caminho.is_null() {
        return cstring_segura("{\"erro\":\"engine ou caminho nulo\"}".to_string());
    }

    let caminho_str = unsafe { CStr::from_ptr(caminho).to_string_lossy().into_owned() };

    match storage::carregar_estado(&caminho_str) {
        Ok(loaded_engine) => {
            let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
            *engine = loaded_engine;
            cstring_segura(format!(
                "{{\"status\":\"carregado\",\"npcs_count\":{}}}",
                engine.npcs().len()
            ))
        }
        Err(e) => cstring_segura(format!("{{\"erro\":\"{}\"}}", e)),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_save(
    engine: *mut std::ffi::c_void,
    caminho: *const c_char,
) -> *mut c_char {
    if engine.is_null() || caminho.is_null() {
        return cstring_segura("{\"erro\":\"parametros nulos\"}".to_string());
    }
    let engine = unsafe { &*(engine as *mut NemesisEngine) };
    let caminho_str = unsafe { CStr::from_ptr(caminho).to_string_lossy().into_owned() };
    match storage::salvar_estado(engine, &caminho_str) {
        Ok(()) => cstring_segura("{\"status\":\"salvo\"}".to_string()),
        Err(e) => cstring_segura(format!("{{\"erro\":\"{}\"}}", e)),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_free_string(s: *mut c_char) {
    if !s.is_null() {
        unsafe {
            let _ = CString::from_raw(s);
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_shutdown(engine: *mut std::ffi::c_void) {
    if !engine.is_null() {
        unsafe {
            let _ = Box::from_raw(engine as *mut NemesisEngine);
        }
    }
}
