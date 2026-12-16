use crate::protocol::{
    ErrorCode, NpcOperationResult, NpcsQueryResult, NpcSummary, NextEncounterResult,
    Response, StateResult,
};
use crate::protocol::{BridgeProtocol, JsonValue};

/// Construtor de respostas para o Bridge.
pub struct ResponseBuilder;

impl ResponseBuilder {
    /// Cria resposta de sucesso genérica.
    pub fn success(request_id: &str, message: &str) -> Response {
        BridgeProtocol::success_response(
            request_id,
            JsonValue::Object({
                let mut m = std::collections::HashMap::new();
                m.insert("message".to_string(), JsonValue::String(message.to_string()));
                m
            }),
        )
    }

    /// Cria resposta de operação de NPC.
    pub fn npc_operation(
        request_id: &str,
        result: NpcOperationResult,
    ) -> Response {
        let mut map = std::collections::HashMap::new();
        map.insert("npc_id".to_string(), JsonValue::Number(result.npc_id as i64));
        if let Some(rc) = result.reputation_change {
            map.insert("reputation_change".to_string(), JsonValue::Number(rc as i64));
        }
        if let Some(ref status) = result.rival_status {
            map.insert("rival_status".to_string(), JsonValue::String(status.clone()));
        }
        if let Some(ne) = result.next_encounter {
            map.insert("next_encounter".to_string(), JsonValue::Bool(ne));
        }
        if let Some(ref et) = result.encounter_type {
            map.insert("encounter_type".to_string(), JsonValue::String(et.clone()));
        }
        BridgeProtocol::success_response(request_id, JsonValue::Object(map))
    }

    /// Cria resposta de consulta de NPCs.
    pub fn npcs_query(request_id: &str, result: NpcsQueryResult) -> Response {
        let mut npcs_arr = Vec::new();
        for npc in &result.npcs {
            let mut m = std::collections::HashMap::new();
            m.insert("id".to_string(), JsonValue::Number(npc.id as i64));
            m.insert("nome".to_string(), JsonValue::String(npc.nome.clone()));
            m.insert("faccao".to_string(), JsonValue::String(npc.faccao.clone()));
            m.insert("patente".to_string(), JsonValue::String(npc.patente.clone()));
            m.insert("status".to_string(), JsonValue::String(npc.status.clone()));
            m.insert("revenge_score".to_string(), JsonValue::Number(npc.revenge_score as i64));
            m.insert("fear_score".to_string(), JsonValue::Number(npc.fear_score as i64));
            m.insert("respect_score".to_string(), JsonValue::Number(npc.respect_score as i64));
            npcs_arr.push(JsonValue::Object(m));
        }
        let mut map = std::collections::HashMap::new();
        map.insert("count".to_string(), JsonValue::Number(result.count as i64));
        map.insert("npcs".to_string(), JsonValue::Array(npcs_arr));
        BridgeProtocol::success_response(request_id, JsonValue::Object(map))
    }

    /// Cria resposta de próximo encontro.
    pub fn next_encounter(request_id: &str, result: NextEncounterResult) -> Response {
        let mut map = std::collections::HashMap::new();
        match result.npc_id {
            Some(id) => {
                map.insert("npc_id".to_string(), JsonValue::Number(id as i64));
            }
            None => {
                map.insert("npc_id".to_string(), JsonValue::Null);
            }
        }
        if let Some(ref et) = result.encounter_type {
            map.insert("encounter_type".to_string(), JsonValue::String(et.clone()));
        } else {
            map.insert("encounter_type".to_string(), JsonValue::Null);
        }
        BridgeProtocol::success_response(request_id, JsonValue::Object(map))
    }

    /// Cria resposta de salvamento/carregamento de estado.
    pub fn state_operation(request_id: &str, result: StateResult) -> Response {
        let mut map = std::collections::HashMap::new();
        map.insert("saved".to_string(), JsonValue::Bool(result.saved));
        map.insert("loaded".to_string(), JsonValue::Bool(result.loaded));
        if let Some(ref p) = result.path {
            map.insert("path".to_string(), JsonValue::String(p.clone()));
        } else {
            map.insert("path".to_string(), JsonValue::Null);
        }
        if let Some(ref m) = result.message {
            map.insert("message".to_string(), JsonValue::String(m.clone()));
        } else {
            map.insert("message".to_string(), JsonValue::Null);
        }
        BridgeProtocol::success_response(request_id, JsonValue::Object(map))
    }

    /// Cria resposta de erro.
    pub fn error(request_id: &str, code: ErrorCode, message: &str, details: Option<&str>) -> Response {
        BridgeProtocol::error_response(request_id, code, message, details)
    }

    /// Cria resposta de erro de versão incompatível.
    pub fn protocol_version_error(request_id: &str, received: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::InvalidProtocolVersion,
            &format!("versão do protocolo incompatível: {}", received),
            Some("esperado: 1.0"),
        )
    }

    /// Cria resposta de erro de evento desconhecido.
    pub fn unknown_event_error(request_id: &str, event_type: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::UnknownEventType,
            &format!("tipo de evento não reconhecido: {}", event_type),
            Some("consulte a documentação do protocolo Nemesis Bridge"),
        )
    }

    /// Cria resposta de erro de fila cheia.
    pub fn queue_full_error(request_id: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::EventQueueFull,
            "fila de eventos está cheia",
            Some("tente novamente em instantes"),
        )
    }

    /// Cria resposta de erro de engine.
    pub fn engine_error(request_id: &str, details: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::EngineError,
            "erro ao processar evento no Nemesis Core",
            Some(details),
        )
    }

    /// Cria resposta de erro interno.
    pub fn internal_error(request_id: &str, details: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::InternalError,
            "erro interno do Bridge",
            Some(details),
        )
    }

    /// Cria resposta de não conectado.
    pub fn not_connected_error(request_id: &str) -> Response {
        Self::error(
            request_id,
            ErrorCode::NotConnected,
            "não conectado ao Nemesis Core",
            Some("inicie a sessão primeiro"),
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_success_response() {
        let resp = ResponseBuilder::success("req1", "operação concluída");
        assert!(resp.success);
        assert_eq!(resp.request_id, "req1");
        assert!(resp.error.is_none());
    }

    #[test]
    fn test_npc_operation_response() {
        let result = NpcOperationResult {
            npc_id: 42,
            reputation_change: Some(15),
            rival_status: Some("hostile".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("ambush".to_string()),
        };
        let resp = ResponseBuilder::npc_operation("req2", result);
        assert!(resp.success);
        let json = crate::protocol::BridgeProtocol::serialize_response(&resp);
        assert!(json.contains("npc_id"));
        assert!(json.contains("reputation_change"));
        assert!(json.contains("hostile"));
    }

    #[test]
    fn test_npcs_query_response() {
        let result = NpcsQueryResult {
            count: 1,
            npcs: vec![NpcSummary {
                id: 7,
                nome: "Villain".to_string(),
                faccao: "Cartel".to_string(),
                patente: "Sicario".to_string(),
                status: "ativo".to_string(),
                revenge_score: 30,
                fear_score: 10,
                respect_score: 5,
            }],
        };
        let resp = ResponseBuilder::npcs_query("req3", result);
        assert!(resp.success);
        let json = crate::protocol::BridgeProtocol::serialize_response(&resp);
        assert!(json.contains("Villain"));
        assert!(json.contains("Cartel"));
    }

    #[test]
    fn test_next_encounter_response() {
        let result = NextEncounterResult {
            npc_id: Some(99),
            encounter_type: Some("ambush".to_string()),
        };
        let resp = ResponseBuilder::next_encounter("req4", result);
        assert!(resp.success);
        let json = crate::protocol::BridgeProtocol::serialize_response(&resp);
        assert!(json.contains("99"));
        assert!(json.contains("ambush"));
    }

    #[test]
    fn test_error_response() {
        let resp = ResponseBuilder::error("req5", ErrorCode::InvalidJson, "JSON malformado", None);
        assert!(!resp.success);
        assert_eq!(resp.error.unwrap().code, ErrorCode::InvalidJson);
    }

    #[test]
    fn test_state_operation_response() {
        let result = StateResult {
            saved: true,
            loaded: false,
            path: Some("nemesis_state.json".to_string()),
            message: Some("estado salvo com sucesso".to_string()),
        };
        let resp = ResponseBuilder::state_operation("req6", result);
        assert!(resp.success);
        let json = crate::protocol::BridgeProtocol::serialize_response(&resp);
        assert!(json.contains("saved"));
        assert!(json.contains("nemesis_state.json"));
    }
}
