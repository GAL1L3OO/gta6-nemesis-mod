use crate::model::{NemesisEvent, NpcRival};
use serde::{Deserialize, Serialize};
use thiserror::Error;

/// Erro da camada VODKA.
#[derive(Debug, Error)]
pub enum VodkaError {
    #[error("source unavailable: {0}")]
    SourceUnavailable(String),
    #[error("invalid external event: {0}")]
    InvalidEvent(String),
    #[error("mapping failed: {0}")]
    MappingFailed(String),
    #[error("io: {0}")]
    Io(#[from] std::io::Error),
}

/// Evento externo normalizado, vindo de qualquer fonte (VODKA, log, replay, etc.).
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ExternalEvent {
    pub source: String,           // nome da fonte externa (ex: "vodka_match_01")
    pub event_type: ExternalEventType,
    pub actor_id: Option<String>, // jogador ou NPC
    pub target_id: Option<String>,
    pub timestamp_ms: u64,
    pub payload: serde_json::Value,
}

/// Tipos de evento externos suportados (pré-VODKA).
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub enum ExternalEventType {
    CombatStart,
    CombatEnd,
    Death,
    Survival,
    NpcIdentified,
    PlayerIdentified,
    LocationUpdate,
    EncounterRequest,
    Unknown(String),
}

/// Trait de abstração para fontes externas de eventos (VODKA preparation).
/// Qualquer implementação pode ser injetada no engine sem acoplamento direto.
pub trait VodkaEventSource: Send + Sync {
    /// Nome identificador da fonte.
    fn source_name(&self) -> &str;

    /// Busca eventos pendentes da fonte externa.
    /// Retorna vetor de eventos normalizados ou erro.
    fn fetch_events(&mut self) -> Result<Vec<ExternalEvent>, VodkaError>;

    /// Converte um ExternalEvent para NemesisEvent do core.
    fn to_nemesis_event(&self, ext: &ExternalEvent) -> Result<NemesisEvent, VodkaError>;

    /// Verifica se a fonte está ativa/disponível.
    fn is_available(&self) -> bool;
}

/// Adaptador concreto VODKA (placeholder para integração futura).
pub struct VodkaAdapter {
    source_name: String,
    buffer: Vec<ExternalEvent>,
}

impl VodkaAdapter {
    pub fn new(source_name: &str) -> Self {
        VodkaAdapter {
            source_name: source_name.to_string(),
            buffer: Vec::new(),
        }
    }

    /// Injeta um evento externo no buffer (para testes ou simulação de fonte externa).
    pub fn inject_event(&mut self, event: ExternalEvent) {
        self.buffer.push(event);
    }
}

impl Default for VodkaAdapter {
    fn default() -> Self {
        Self::new("vodka_default")
    }
}

impl VodkaEventSource for VodkaAdapter {
    fn source_name(&self) -> &str {
        &self.source_name
    }

    fn fetch_events(&mut self) -> Result<Vec<ExternalEvent>, VodkaError> {
        if !self.is_available() {
            return Err(VodkaError::SourceUnavailable(format!(
                "{} offline",
                self.source_name
            )));
        }
        let events = std::mem::take(&mut self.buffer);
        Ok(events)
    }

    fn to_nemesis_event(&self, ext: &ExternalEvent) -> Result<NemesisEvent, VodkaError> {
        let tipo = match ext.event_type {
            ExternalEventType::CombatStart => "player_combat",
            ExternalEventType::CombatEnd => "player_combat",
            ExternalEventType::Death => "npc_death",
            ExternalEventType::Survival => "npc_survival",
            ExternalEventType::NpcIdentified => "npc_identified",
            ExternalEventType::PlayerIdentified => "player_identified",
            ExternalEventType::LocationUpdate => "location_update",
            ExternalEventType::EncounterRequest => "encounter_request",
            ExternalEventType::Unknown(ref s) => s.as_str(),
        };

        let alvo_id = ext
            .target_id
            .as_ref()
            .and_then(|s| s.parse::<u64>().ok())
            .unwrap_or(0);

        let detalhes = serde_json::to_string(&ext.payload)
            .map_err(|e| VodkaError::MappingFailed(e.to_string()))?;

        Ok(NemesisEvent {
            tipo: tipo.to_string(),
            alvo_id,
            detalhes,
            timestamp: ext.timestamp_ms,
        })
    }

    fn is_available(&self) -> bool {
        true
    }
}

/// Processa uma lista de ExternalEvents e os converte para NemesisEvents,
/// retornando os eventos válidos e os erros encontrados.
pub fn processar_eventos_externos<S: VodkaEventSource>(
    source: &S,
    eventos: Vec<ExternalEvent>,
) -> Result<Vec<NemesisEvent>, VodkaError> {
    let mut resultados = Vec::new();
    for ext in eventos {
        match source.to_nemesis_event(&ext) {
            Ok(ev) => resultados.push(ev),
            Err(e) => {
                // Log do erro mas continua processando os demais
                eprintln!(
                    "VODKA: erro ao converter evento de {}: {}",
                    source.source_name(),
                    e
                );
            }
        }
    }
    Ok(resultados)
}
