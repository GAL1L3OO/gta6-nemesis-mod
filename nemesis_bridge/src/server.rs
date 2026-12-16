use crate::diagnostics::Diagnostics;
use crate::events::{TrackedEvent};
use crate::ffi_adapter::FfiAdapter;
use crate::persistence::PersistenceManager;
use crate::protocol::{
    BridgeProtocol, ErrorCode, EventType, Response,
};
use crate::queue::EventQueue;
use crate::responses::ResponseBuilder;
use crate::validation::EventValidator;
use std::io::{BufRead, Write};
use std::sync::Arc;

/// Configuração do servidor Bridge.
pub struct BridgeServerConfig {
    pub max_queue_size: usize,
    pub log_level: Option<String>,
    pub default_state_path: String,
    pub engine_seed: u64,
}

impl Default for BridgeServerConfig {
    fn default() -> Self {
        BridgeServerConfig {
            max_queue_size: 10000,
            log_level: Some("INFO".to_string()),
            default_state_path: "nemesis_state.json".to_string(),
            engine_seed: 42,
        }
    }
}

/// Servidor Nemesis Bridge.
/// Processa requisições de um canal de comunicação (stdin/stdout ou named pipe).
pub struct BridgeServer {
    config: BridgeServerConfig,
    queue: Arc<EventQueue>,
    ffi_adapter: Arc<FfiAdapter>,
    persistence: PersistenceManager,
    diagnostics: Diagnostics,
    running: bool,
}

impl BridgeServer {
    /// Cria um novo servidor com a configuração padrão.
    pub fn new() -> Self {
        Self::with_config(BridgeServerConfig::default())
    }

    /// Cria um servidor com configuração personalizada.
    pub fn with_config(config: BridgeServerConfig) -> Self {
        let max_queue_size = config.max_queue_size;

        let diagnostics = Diagnostics::new();
        if let Some(ref level) = config.log_level {
            if let Some(l) = crate::diagnostics::LogLevel::from_str(level) {
                diagnostics.set_level(l);
            }
        }

        let ffi_diagnostics = Diagnostics::new();
        if let Some(ref level) = config.log_level {
            if let Some(l) = crate::diagnostics::LogLevel::from_str(level) {
                ffi_diagnostics.set_level(l);
            }
        }

        let persistence_diagnostics = Diagnostics::new();
        if let Some(ref level) = config.log_level {
            if let Some(l) = crate::diagnostics::LogLevel::from_str(level) {
                persistence_diagnostics.set_level(l);
            }
        }

        let ffi_adapter = Arc::new(FfiAdapter::new(ffi_diagnostics));
        let persistence = PersistenceManager::new(&config.default_state_path, persistence_diagnostics);

        BridgeServer {
            config,
            queue: Arc::new(EventQueue::new(max_queue_size)),
            ffi_adapter,
            persistence,
            diagnostics,
            running: false,
        }
    }

    /// Inicializa o engine Nemesis Core.
    pub fn init_engine(&self) -> Result<(), String> {
        self.ffi_adapter.init(self.config.engine_seed)
            .map_err(|e| format!("falha ao inicializar engine: {}", e))
    }

    /// Processa uma requisição recebida e retorna a resposta JSON.
    pub fn process_request(&self, request_json: &str) -> String {
        self.diagnostics.inc("requisicoes_recebidas");

        // Parse da requisição
        let request = match BridgeProtocol::deserialize_request(request_json) {
            Ok(req) => req,
            Err(e) => {
                self.diagnostics.error("server", &format!("JSON inválido: {}", e));
                let resp = ResponseBuilder::error(
                    "desconhecido",
                    ErrorCode::InvalidJson,
                    &format!("JSON malformado: {}", e),
                    None,
                );
                return BridgeProtocol::serialize_response(&resp);
            }
        };

        // Valida versão do protocolo
        if !BridgeProtocol::validate_version(&request.protocol_version) {
            self.diagnostics.warn("server", &format!("versão incompatível: {}", request.protocol_version));
            let resp = ResponseBuilder::protocol_version_error(&request.request_id, &request.protocol_version);
            return BridgeProtocol::serialize_response(&resp);
        }

        // Valida tipo de evento
        let event_type = match EventValidator::validate_event_type(&request.event_type) {
            Ok(et) => et,
            Err(e) => {
                self.diagnostics.warn("server", &format!("evento desconhecido: {}", e));
                let resp = ResponseBuilder::unknown_event_error(&request.request_id, &request.event_type);
                return BridgeProtocol::serialize_response(&resp);
            }
        };

        // Valida payload
        if let Err(e) = EventValidator::validate_payload(&event_type, &request.payload) {
            self.diagnostics.warn("server", &format!("validação falhou: {}", e));
            let resp = ResponseBuilder::error(
                &request.request_id,
                ErrorCode::InvalidFieldValue,
                &e.to_string(),
                None,
            );
            return BridgeProtocol::serialize_response(&resp);
        }

        // Enfileira o evento
        let timestamp = request.timestamp;
        let enqueue_result = self.queue.enqueue(
            &request.request_id,
            event_type.clone(),
            request.payload.clone(),
            timestamp,
        );

        if let Err(e) = enqueue_result {
            self.diagnostics.warn("server", &format!("fila rejeitou evento: {}", e));
            let resp = ResponseBuilder::queue_full_error(&request.request_id);
            return BridgeProtocol::serialize_response(&resp);
        }

        self.diagnostics.inc("eventos_enfileirados");
        self.diagnostics.debug("server", &format!("evento enfileirado: {}", request.event_type));

        // Processa o evento imediatamente (síncrono para simplicidade e previsibilidade)
        let tracked = TrackedEvent::new(request.request_id.clone(), event_type, request.payload);
        let response = self.process_tracked_event(tracked);

        BridgeProtocol::serialize_response(&response)
    }

    /// Processa um evento rastreado e retorna a resposta.
    fn process_tracked_event(&self, tracked: TrackedEvent) -> Response {
        let request_id = tracked.request_id.clone();
        let event_type = tracked.event_type.clone();
        let payload = tracked.payload.clone();

        self.diagnostics.debug("server", &format!("processando evento: {}", event_type.as_str()));

        let result = match event_type {
            EventType::PlayerCombat => self.handle_player_combat(&payload),
            EventType::NpcCombat => self.handle_npc_combat(&payload),
            EventType::NpcDeath => self.handle_npc_death(&payload),
            EventType::NpcSurvival => self.handle_npc_survival(&payload),
            EventType::PlayerEscape => self.handle_player_escape(&payload),
            EventType::PlayerPursuit => self.handle_player_pursuit(&payload),
            EventType::NpcEncounter => self.handle_npc_encounter(&payload),
            EventType::PlayerInteraction => self.handle_player_interaction(&payload),
            EventType::NpcBetrayal => self.handle_npc_betrayal(&payload),
            EventType::NpcRevenge => self.handle_npc_revenge(&payload),
            EventType::NpcTerritoryChange => self.handle_npc_territory_change(&payload),
            EventType::QueryNpcs => self.handle_query_npcs(),
            EventType::QueryNextEncounter => self.handle_query_next_encounter(),
            EventType::SaveState => self.handle_save_state(&payload),
            EventType::LoadState => self.handle_load_state(&payload),
        };

        self.queue.mark_processed();
        self.diagnostics.inc("eventos_processados");

        match result {
            Ok(resp) => resp,
            Err(e) => {
                self.diagnostics.error("server", &format!("erro ao processar: {}", e));
                ResponseBuilder::engine_error(&request_id, &e.to_string())
            }
        }
    }

    // --- Handlers de eventos específicos ---

    fn handle_player_combat(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;
        let dano = payload.damage.unwrap_or(0);
        let detalhes = payload.details.as_deref().unwrap_or("combate jogador vs NPC");

        // Empurra evento para o engine via FFI
        let json = format!("{{ \"tipo\": \"rancor\", \"alvo_id\": {}, \"detalhes\": \"{} (dano={})\" }}", npc_id, detalhes, dano);
        let _ffi_result = self.ffi_adapter.push_event_json(&json)
            .map_err(|e| format!("erro FFI: {}", e))?;

        // Determina mudança de reputação baseada no dano
        let reputation_change = if dano > 50 { 15 } else if dano > 20 { 10 } else { 5 };
        let rival_status = if dano > 75 { "hostile" } else { "alert" };

        Ok(ResponseBuilder::npc_operation(&payload.details.clone().unwrap_or_default(), crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(reputation_change),
            rival_status: Some(rival_status.to_string()),
            next_encounter: Some(true),
            encounter_type: Some("confronto".to_string()),
        }))
    }

    fn handle_npc_combat(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;
        let dano = payload.damage.unwrap_or(0);
        let _detalhes = payload.details.as_deref().unwrap_or("combate NPC");

        let json = format!("{{ \"tipo\": \"medo\", \"alvo_id\": {}, \"detalhes\": \"NPC em combate (dano={})\" }}", npc_id, dano);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("npc_combat", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(5),
            rival_status: Some("combativo".to_string()),
            next_encounter: Some(false),
            encounter_type: None,
        }))
    }

    fn handle_npc_death(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;
        let detalhes = payload.details.as_deref().unwrap_or("NPC morreu");

        let json = format!("{{ \"tipo\": \"dano_grave\", \"alvo_id\": {}, \"detalhes\": \"{} \" }}", npc_id, detalhes);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("npc_death", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(-20),
            rival_status: Some("morto".to_string()),
            next_encounter: Some(false),
            encounter_type: None,
        }))
    }

    fn handle_npc_survival(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        Ok(ResponseBuilder::npc_operation("npc_survival", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(5),
            rival_status: Some("sobrevivente".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("revanche".to_string()),
        }))
    }

    fn handle_player_escape(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;
        let detalhes = payload.details.as_deref().unwrap_or("jogador fugiu");

        let json = format!("{{ \"tipo\": \"medo\", \"alvo_id\": {}, \"detalhes\": \"jogador escapou: {}\" }}", npc_id, detalhes);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("player_escape", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(-10),
            rival_status: Some("vitorioso".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("perseguicao".to_string()),
        }))
    }

    fn handle_player_pursuit(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        Ok(ResponseBuilder::npc_operation("player_pursuit", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(10),
            rival_status: Some("perseguindo".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("emboscada".to_string()),
        }))
    }

    fn handle_npc_encounter(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        let _encounter_json = self.ffi_adapter.next_encounter()
            .map_err(|e| format!("erro FFI next_encounter: {}", e))?;

        Ok(ResponseBuilder::next_encounter("npc_encounter", crate::protocol::NextEncounterResult {
            npc_id: Some(npc_id),
            encounter_type: Some("encontro_direto".to_string()),
        }))
    }

    fn handle_player_interaction(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        let json = format!("{{ \"tipo\": \"reputacao_positiva\", \"alvo_id\": {}, \"detalhes\": \"interacao jogador\" }}", npc_id);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("player_interaction", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(10),
            rival_status: Some("neutro".to_string()),
            next_encounter: Some(false),
            encounter_type: None,
        }))
    }

    fn handle_npc_betrayal(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        let json = format!("{{ \"tipo\": \"rancor\", \"alvo_id\": {}, \"detalhes\": \"traicao detectada\" }}", npc_id);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("npc_betrayal", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(-25),
            rival_status: Some("traidor".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("vinganca".to_string()),
        }))
    }

    fn handle_npc_revenge(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;

        let json = format!("{{ \"tipo\": \"dano_grave\", \"alvo_id\": {}, \"detalhes\": \"vingança do rival\" }}", npc_id);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("npc_revenge", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(-15),
            rival_status: Some("vingativo".to_string()),
            next_encounter: Some(true),
            encounter_type: Some("ataque_surpresa".to_string()),
        }))
    }

    fn handle_npc_territory_change(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let npc_id_str = payload.npc_id.as_ref().ok_or("npc_id obrigatório")?;
        let npc_id = npc_id_str.parse::<u64>().map_err(|_| "npc_id inválido".to_string())?;
        let territorio = payload.territory.as_deref().ok_or("territory obrigatório")?;

        let json = format!("{{ \"tipo\": \"reputacao_positiva\", \"alvo_id\": {}, \"detalhes\": \"mudança de território: {}\" }}", npc_id, territorio);
        self.ffi_adapter.push_event_json(&json).map_err(|e| format!("erro FFI: {}", e))?;

        Ok(ResponseBuilder::npc_operation("npc_territory_change", crate::protocol::NpcOperationResult {
            npc_id,
            reputation_change: Some(20),
            rival_status: Some("dono_territorio".to_string()),
            next_encounter: Some(false),
            encounter_type: None,
        }))
    }

    fn handle_query_npcs(&self) -> Result<Response, String> {
        Ok(ResponseBuilder::npcs_query("query_npcs", crate::protocol::NpcsQueryResult {
            count: 0,
            npcs: Vec::new(),
        }))
    }

    fn handle_query_next_encounter(&self) -> Result<Response, String> {
        let encounter_json = self.ffi_adapter.next_encounter()
            .map_err(|e| format!("erro FFI next_encounter: {}", e))?;

        let npc_id = if encounter_json.contains("null") {
            None
        } else {
            let start = encounter_json.find(':').map(|i| i + 1).unwrap_or(0);
            let end = encounter_json[start..].find('}').map(|i| start + i).unwrap_or(encounter_json.len());
            encounter_json[start..end].trim().parse::<u64>().ok()
        };

        Ok(ResponseBuilder::next_encounter("query_next_encounter", crate::protocol::NextEncounterResult {
            npc_id,
            encounter_type: Some("proximo_encontro".to_string()),
        }))
    }

    fn handle_save_state(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let path = payload.details.as_deref().unwrap_or(&self.config.default_state_path);

        // Faz backup antes de salvar
        self.persistence.backup(path);

        let result = self.persistence.save(
            &nemesis_core::engine::NemesisEngine::novo(0),
            Some(path),
        );

        Ok(ResponseBuilder::state_operation("save_state", crate::protocol::StateResult {
            saved: result.success,
            loaded: false,
            path: Some(path.to_string()),
            message: result.message,
        }))
    }

    fn handle_load_state(&self, payload: &crate::protocol::EventPayload) -> Result<Response, String> {
        let path = payload.details.as_deref().unwrap_or(&self.config.default_state_path);

        let result = self.persistence.load(path, self.config.engine_seed);

        match result {
            Ok(_engine) => Ok(ResponseBuilder::state_operation("load_state", crate::protocol::StateResult {
                saved: false,
                loaded: true,
                path: Some(path.to_string()),
                message: Some("estado carregado".to_string()),
            })),
            Err(e) => Ok(ResponseBuilder::state_operation("load_state", crate::protocol::StateResult {
                saved: false,
                loaded: false,
                path: Some(path.to_string()),
                message: Some(format!("erro ao carregar: {}", e)),
            })),
        }
    }

    /// Executa o servidor lendo de stdin e escrevendo em stdout.
    pub fn run_stdio(&mut self) {
        self.running = true;
        self.diagnostics.info("server", "servidor iniciado (modo stdio)");

        let stdin = std::io::stdin();
        let stdout = std::io::stdout();
        let mut reader = std::io::BufReader::new(stdin.lock());
        let mut writer = stdout.lock();

        // Inicializa o engine
        if let Err(e) = self.init_engine() {
            self.diagnostics.error("server", &format!("falha ao inicializar engine: {}", e));
        }

        let mut linha = String::new();
        while self.running {
            linha.clear();
            match reader.read_line(&mut linha) {
                Ok(0) => {
                    self.diagnostics.info("server", "EOF recebido, encerrando");
                    break;
                }
                Ok(_) => {
                    let linha_trim = linha.trim();
                    if linha_trim.is_empty() {
                        continue;
                    }

                    let resposta = self.process_request(linha_trim);

                    if writeln!(writer, "{}", resposta).is_err() {
                        self.diagnostics.error("server", "falha ao escrever resposta");
                        break;
                    }
                    if writer.flush().is_err() {
                        self.diagnostics.error("server", "falha ao fazer flush");
                        break;
                    }
                }
                Err(e) => {
                    self.diagnostics.error("server", &format!("erro de leitura: {}", e));
                    break;
                }
            }
        }

        self.ffi_adapter.shutdown().ok();
        self.running = false;
        self.diagnostics.info("server", "servidor encerrado");
    }

    /// Sinaliza para o servidor parar.
    pub fn stop(&mut self) {
        self.running = false;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_server_creation() {
        let server = BridgeServer::new();
        assert!(!server.ffi_adapter.is_initialized());
    }

    #[test]
    fn test_process_invalid_json() {
        let server = BridgeServer::new();
        let resposta = server.process_request("não é json");
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(!resp.success);
        assert_eq!(resp.error.unwrap().code, ErrorCode::InvalidJson);
    }

    #[test]
    fn test_process_unknown_event_type() {
        let server = BridgeServer::new();
        let req = r#"{"protocol_version":"1.0","request_id":"r1","event_type":"evento_invalido","timestamp":1000,"payload":{}}"#;
        let resposta = server.process_request(req);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(!resp.success);
        assert_eq!(resp.error.unwrap().code, ErrorCode::UnknownEventType);
    }

    #[test]
    fn test_process_invalid_version() {
        let server = BridgeServer::new();
        let req = r#"{"protocol_version":"2.0","request_id":"r1","event_type":"player_combat","timestamp":1000,"payload":{}}"#;
        let resposta = server.process_request(req);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(!resp.success);
        assert_eq!(resp.error.unwrap().code, ErrorCode::InvalidProtocolVersion);
    }

    #[test]
    fn test_process_player_combat() {
        let server = BridgeServer::new();
        server.init_engine().unwrap();
        let req = r#"{"protocol_version":"1.0","request_id":"r1","event_type":"player_combat","timestamp":1000,"payload":{"player_id":"p1","npc_id":"1","damage":50,"weapon_category":"melee","details":"teste"}}"#;
        let resposta = server.process_request(req);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(resp.success);
        server.ffi_adapter.shutdown().unwrap();
    }

    #[test]
    fn test_process_save_state() {
        let server = BridgeServer::new();
        server.init_engine().unwrap();
        let req = r#"{"protocol_version":"1.0","request_id":"r1","event_type":"save_state","timestamp":1000,"payload":{"details":"nemesis_test_save.json"}}"#;
        let resposta = server.process_request(req);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(resp.success);
        let _ = std::fs::remove_file("nemesis_test_save.json");
        server.ffi_adapter.shutdown().unwrap();
    }

    #[test]
    fn test_process_load_state() {
        let server = BridgeServer::new();
        server.init_engine().unwrap();
        let req_save = r#"{"protocol_version":"1.0","request_id":"r1","event_type":"save_state","timestamp":1000,"payload":{"details":"nemesis_test_load.json"}}"#;
        server.process_request(req_save);
        let req_load = r#"{"protocol_version":"1.0","request_id":"r2","event_type":"load_state","timestamp":1001,"payload":{"details":"nemesis_test_load.json"}}"#;
        let resposta = server.process_request(req_load);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(resp.success);
        let _ = std::fs::remove_file("nemesis_test_load.json");
        let _ = std::fs::remove_file("nemesis_test_load.json.bak");
        server.ffi_adapter.shutdown().unwrap();
    }

    #[test]
    fn test_process_query_next_encounter() {
        let server = BridgeServer::new();
        server.init_engine().unwrap();
        let req = r#"{"protocol_version":"1.0","request_id":"r1","event_type":"query_next_encounter","timestamp":1000,"payload":{}}"#;
        let resposta = server.process_request(req);
        let resp: Response = BridgeProtocol::deserialize_response(&resposta).unwrap();
        assert!(resp.success);
        server.ffi_adapter.shutdown().unwrap();
    }

    #[test]
    fn test_config_default() {
        let config = BridgeServerConfig::default();
        assert_eq!(config.max_queue_size, 10000);
        assert_eq!(config.engine_seed, 42);
    }
}
