use crate::engine::NemesisEngine;
use crate::model::RegistroNpcResultado;
use crate::storage;
use serde::Deserialize;
use std::ffi::{CStr, CString};
use std::os::raw::c_char;

/// Campos de entrada para registro de NPC via JSON.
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
        return CString::new("{\"erro\":\"engine ou json nulo\"}").unwrap().into_raw();
    }

    let json_str = unsafe { CStr::from_ptr(json).to_string_lossy().into_owned() };

    // Parse com serde_json para suporte robusto a vírgulas, aspas escapadas, Unicode, etc.
    let evento: serde_json::Value = match serde_json::from_str(&json_str) {
        Ok(v) => v,
        Err(_) => {
            return CString::new("{\"erro\":\"json invalido\"}").unwrap().into_raw();
        }
    };

    let tipo = match evento.get("tipo").and_then(|v| v.as_str()) {
        Some(t) => t.to_string(),
        None => {
            return CString::new("{\"erro\":\"campo tipo ausente\"}").unwrap().into_raw();
        }
    };
    let alvo_id = match evento.get("alvo_id").and_then(|v| v.as_u64()) {
        Some(a) => a,
        None => {
            return CString::new("{\"erro\":\"campo alvo_id ausente ou invalido\"}")
                .unwrap()
                .into_raw();
        }
    };
    let detalhes = evento
        .get("detalhes")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .to_string();

    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
    engine.push_event(&tipo, alvo_id, &detalhes);

    // Retorna JSON com status de sucesso mais o estado do engine
    let estado_json = storage::engine_para_json(engine);
    let resultado = format!(
        "{{\"status\":\"ok\",{}}}",
        &estado_json[1..estado_json.len() - 1]
    );
    CString::new(resultado).unwrap().into_raw()
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_register_npc(
    engine: *mut std::ffi::c_void,
    json: *const c_char,
) -> *mut c_char {
    if engine.is_null() || json.is_null() {
        return CString::new("{\"erro\":\"engine ou json nulo\"}").unwrap().into_raw();
    }

    let json_str = unsafe { CStr::from_ptr(json).to_string_lossy().into_owned() };

    let entrada: RegistroNpcEntrada = match serde_json::from_str(&json_str) {
        Ok(v) => v,
        Err(e) => {
            let erro = format!("{{\"erro\":\"json invalido: {}\"}}", e);
            return CString::new(erro).unwrap().into_raw();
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

    let json_resultado = serde_json::to_string(&resultado)
        .unwrap_or_else(|e| format!("{{\"erro\":\"serializacao: {}\"}}", e));
    CString::new(json_resultado).unwrap().into_raw()
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_next_encounter_json(
    engine: *mut std::ffi::c_void,
) -> *mut c_char {
    if engine.is_null() {
        return CString::new("{\"erro\":\"engine nulo\"}").unwrap().into_raw();
    }
    let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
    if let Some(id) = engine.proximo_encontro() {
        let resultado = format!("{{\"proximo_encontro_id\":{}}}", id);
        CString::new(resultado).unwrap().into_raw()
    } else {
        CString::new("{\"proximo_encontro_id\":null}").unwrap().into_raw()
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_load(
    engine: *mut std::ffi::c_void,
    caminho: *const c_char,
) -> *mut c_char {
    if engine.is_null() || caminho.is_null() {
        return CString::new("{\"erro\":\"engine ou caminho nulo\"}").unwrap().into_raw();
    }

    let caminho_str = unsafe { CStr::from_ptr(caminho).to_string_lossy().into_owned() };

    match storage::carregar_estado(&caminho_str) {
        Ok(loaded_engine) => {
            let engine = unsafe { &mut *(engine as *mut NemesisEngine) };
            *engine = loaded_engine;
            let estado_json = storage::engine_para_json(engine);
            let resultado = format!("{{\"status\":\"carregado\",{}}}", &estado_json[1..estado_json.len() - 1]);
            CString::new(resultado).unwrap().into_raw()
        }
        Err(e) => {
            let resultado = format!("{{\"erro\":\"{}\"}}", e);
            CString::new(resultado).unwrap().into_raw()
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nemesis_save(
    engine: *mut std::ffi::c_void,
    caminho: *const c_char,
) -> *mut c_char {
    if engine.is_null() || caminho.is_null() {
        return CString::new("{\"erro\":\"parametros nulos\"}").unwrap().into_raw();
    }
    let engine = unsafe { &*(engine as *mut NemesisEngine) };
    let caminho_str = unsafe { CStr::from_ptr(caminho).to_string_lossy().into_owned() };
    match storage::salvar_estado(engine, &caminho_str) {
        Ok(()) => CString::new("{\"status\":\"salvo\"}").unwrap().into_raw(),
        Err(e) => {
            let resultado = format!("{{\"erro\":\"{}\"}}", e);
            CString::new(resultado).unwrap().into_raw()
        }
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
