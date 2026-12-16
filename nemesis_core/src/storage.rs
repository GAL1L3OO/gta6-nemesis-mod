use crate::engine::NemesisEngine;
use crate::model::{NpcRival, NemesisEvent};
use serde::{Deserialize, Serialize};
use std::fs;
use std::io::Write;
use std::path::Path;

/// Representa o estado serializável do engine para persistência.
#[derive(Debug, Serialize, Deserialize)]
struct EstadoEngine {
    seed: u64,
    time: u64,
    rng_state: u64,
    npcs: Vec<NpcRival>,
    eventos: Vec<NemesisEvent>,
}

pub fn npc_para_json(npc: &NpcRival) -> String {
    serde_json::to_string(npc).unwrap_or_else(|e| format!("{{erro:\"{}\"}}", e))
}

pub fn engine_para_json(engine: &NemesisEngine) -> String {
    let estado = EstadoEngine {
        seed: engine.seed(),
        time: engine.time(),
        rng_state: engine.rng_state(),
        npcs: engine.npcs_json(),
        eventos: engine.eventos().to_vec(),
    };
    serde_json::to_string(&estado).unwrap_or_else(|e| format!("{{erro:\"{}\"}}", e))
}

pub fn salvar_estado(engine: &NemesisEngine, caminho: &str) -> Result<(), String> {
    let json = engine_para_json(engine);
    let caminho_tmp = format!("{}.tmp", caminho);
    {
        let mut f = fs::File::create(&caminho_tmp)
            .map_err(|e| format!("erro ao criar arquivo temporario: {}", e))?;
        f.write_all(json.as_bytes())
            .map_err(|e| format!("erro ao escrever: {}", e))?;
    }
    // Rename é atômico no Windows quando origem e destino estão no mesmo volume
    fs::rename(&caminho_tmp, caminho)
        .map_err(|e| format!("erro ao renomear: {}", e))?;
    Ok(())
}

/// Faz parse de uma string JSON representando um NPC.
fn npc_de_json(json: &str) -> Result<NpcRival, String> {
    serde_json::from_str(json).map_err(|e| format!("erro ao fazer parse de NPC: {}", e))
}

/// Faz parse de uma string JSON representando um evento.
fn evento_de_json(json: &str) -> Result<NemesisEvent, String> {
    serde_json::from_str(json).map_err(|e| format!("erro ao fazer parse de evento: {}", e))
}

pub fn carregar_estado(caminho: &str) -> Result<NemesisEngine, String> {
    if !Path::new(caminho).exists() {
        return Err(format!("arquivo não encontrado: {}", caminho));
    }
    let dados = fs::read_to_string(caminho)
        .map_err(|e| format!("erro ao ler arquivo: {}", e))?;

    let s = dados.trim();
    if !(s.starts_with('{') && s.ends_with('}')) {
        return Err("conteúdo do arquivo não é um objeto JSON".to_string());
    }

    let estado: EstadoEngine = serde_json::from_str(s)
        .map_err(|e| format!("erro ao fazer parse do estado: {}", e))?;

    let mut engine = NemesisEngine::novo(estado.seed);
    engine.set_rng_state(estado.rng_state);
    // Nota: 'time' é ignorado propositalmente pois o engine controla seu próprio tempo

    for npc in estado.npcs {
        engine.adicionar_npc(npc);
    }

    for ev in estado.eventos {
        engine.push_event(&ev.tipo, ev.alvo_id, &ev.detalhes);
    }

    Ok(engine)
}

pub fn evento_para_json(ev: &NemesisEvent) -> String {
    serde_json::to_string(ev).unwrap_or_else(|e| format!("{{erro:\"{}\"}}", e))
}

/// Serializa uma lista de NPCs para JSON array.
pub fn npcs_para_json_array(npcs: &[NpcRival]) -> String {
    serde_json::to_string(npcs).unwrap_or_else(|e| format!("[]"))
}

/// Deserializa um JSON array de NPCs.
pub fn npcs_de_json_array(json: &str) -> Result<Vec<NpcRival>, String> {
    serde_json::from_str(json).map_err(|e| format!("erro ao fazer parse de array de NPCs: {}", e))
}
