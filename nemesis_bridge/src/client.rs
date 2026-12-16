use crate::diagnostics::Diagnostics;
use crate::protocol::{BridgeProtocol, Request, Response};
use std::io::{BufRead, BufWriter, Write};
use std::process::{Command, Stdio};

/// Configuração do cliente Bridge.
pub struct BridgeClientConfig {
    pub bridge_executable: String,
    pub connect_timeout_ms: u64,
    pub request_timeout_ms: u64,
    pub max_reconnect_attempts: u32,
}

impl Default for BridgeClientConfig {
    fn default() -> Self {
        BridgeClientConfig {
            bridge_executable: "nemesis_bridge_server".to_string(),
            connect_timeout_ms: 5000,
            request_timeout_ms: 10000,
            max_reconnect_attempts: 5,
        }
    }
}

/// Cliente Nemesis Bridge.
/// Comunica com o servidor Bridge via protocolo de linha JSON (stdio).
pub struct BridgeClient {
    config: BridgeClientConfig,
    diagnostics: Diagnostics,
    connected: bool,
    process_child: Option<std::process::Child>,
    writer: Option<BufWriter<std::process::ChildStdin>>,
    reader: Option<std::io::BufReader<std::process::ChildStdout>>,
}

impl BridgeClient {
    /// Cria um novo cliente com a configuração padrão.
    pub fn new() -> Self {
        Self::with_config(BridgeClientConfig::default())
    }

    /// Cria um cliente com configuração personalizada.
    pub fn with_config(config: BridgeClientConfig) -> Self {
        BridgeClient {
            config,
            diagnostics: Diagnostics::new(),
            connected: false,
            process_child: None,
            writer: None,
            reader: None,
        }
    }

    /// Conecta ao servidor Bridge (inicia o processo se necessário).
    pub fn connect(&mut self) -> Result<(), String> {
        if self.connected {
            self.diagnostics.warn("client", "já conectado");
            return Ok(());
        }

        self.diagnostics.info("client", &format!("conectando ao bridge: {}", self.config.bridge_executable));

        let mut child = Command::new(&self.config.bridge_executable)
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .spawn()
            .map_err(|e| format!("falha ao iniciar processo do bridge: {}", e))?;

        let writer = BufWriter::new(child.stdin.take().ok_or("stdin não disponível")?);
        let reader = std::io::BufReader::new(child.stdout.take().ok_or("stdout não disponível")?);

        self.process_child = Some(child);
        self.writer = Some(writer);
        self.reader = Some(reader);
        self.connected = true;

        self.diagnostics.info("client", "conexão estabelecida");
        Ok(())
    }

    /// Envia uma requisição e aguarda a resposta.
    pub fn send_request(&mut self, request: &Request) -> Result<Response, String> {
        if !self.connected {
            return Err("não conectado ao bridge".to_string());
        }

        let request_json = BridgeProtocol::serialize_request(request);
        self.diagnostics.debug("client", &format!("enviando: {}", request_json));

        // Escreve a requisição
        let writer = self.writer.as_mut().ok_or("writer não disponível")?;
        writeln!(writer, "{}", request_json)
            .map_err(|e| format!("falha ao enviar requisição: {}", e))?;
        writer.flush().map_err(|e| format!("falha ao fazer flush: {}", e))?;

        // Lê a resposta
        let reader = self.reader.as_mut().ok_or("reader não disponível")?;
        let mut linha = String::new();
        reader.read_line(&mut linha)
            .map_err(|e| format!("falha ao ler resposta: {}", e))?;

        if linha.trim().is_empty() {
            return Err("resposta vazia recebida".to_string());
        }

        let response = BridgeProtocol::deserialize_response(linha.trim())
            .map_err(|e| format!("falha ao deserializar resposta: {}", e))?;

        self.diagnostics.debug("client", &format!("resposta: {}", linha.trim()));
        Ok(response)
    }

    /// Envia um evento de tipo específico com payload.
    pub fn send_event(
        &mut self,
        event_type: crate::protocol::EventType,
        payload: crate::protocol::EventPayload,
    ) -> Result<Response, String> {
        let request = BridgeProtocol::new_request(event_type, payload);
        self.send_request(&request)
    }

    /// Envia uma requisição JSON bruta e retorna a resposta JSON bruta.
    pub fn send_raw(&mut self, json: &str) -> Result<String, String> {
        if !self.connected {
            return Err("não conectado ao bridge".to_string());
        }

        let writer = self.writer.as_mut().ok_or("writer não disponível")?;
        writeln!(writer, "{}", json)
            .map_err(|e| format!("falha ao enviar: {}", e))?;
        writer.flush().map_err(|e| format!("falha ao fazer flush: {}", e))?;

        let reader = self.reader.as_mut().ok_or("reader não disponível")?;
        let mut linha = String::new();
        reader.read_line(&mut linha)
            .map_err(|e| format!("falha ao ler resposta: {}", e))?;

        Ok(linha.trim().to_string())
    }

    /// Verifica se está conectado.
    pub fn is_connected(&self) -> bool {
        self.connected
    }

    /// Desconecta do servidor.
    pub fn disconnect(&mut self) -> Result<(), String> {
        if !self.connected {
            return Ok(());
        }

        // Fecha o writer para sinalizar EOF
        if let Some(writer) = self.writer.take() {
            drop(writer);
        }

        // Finaliza o processo
        if let Some(mut child) = self.process_child.take() {
            let _ = child.kill();
            let _ = child.wait();
        }

        self.reader = None;
        self.connected = false;

        self.diagnostics.info("client", "desconectado");
        Ok(())
    }

    /// Executa uma sequência de operações de demonstração.
    pub fn run_demo(&mut self) -> Result<(), String> {
        self.diagnostics.info("client", "iniciando modo demonstração");

        // 1. Criar um NPC (via player_combat que adiciona ao engine)
        let payload = crate::events::EventFactory::player_combat(
            "player_001",
            "npc_001",
            75,
            "melee",
            "confronto inicial",
        );
        let resp = self.send_event(crate::protocol::EventType::PlayerCombat, payload)?;
        if !resp.success {
            return Err(format!("falha ao criar NPC: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "NPC criado com sucesso");

        // 2. Registrar confronto
        let payload = crate::events::EventFactory::player_combat(
            "player_001",
            "npc_001",
            90,
            "firearm",
            "segundo confronto",
        );
        let resp = self.send_event(crate::protocol::EventType::PlayerCombat, payload)?;
        if !resp.success {
            return Err(format!("falha no confronto: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "confronto registrado");

        // 3. Registrar fuga do jogador
        let payload = crate::events::EventFactory::player_escape(
            "player_001",
            "npc_001",
            "jogador fugiu do confronto",
        );
        let resp = self.send_event(crate::protocol::EventType::PlayerEscape, payload)?;
        if !resp.success {
            return Err(format!("falha na fuga: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "fuga registrada");

        // 4. Consultar próximo encontro
        let payload = crate::events::EventFactory::query_next_encounter();
        let resp = self.send_event(crate::protocol::EventType::QueryNextEncounter, payload)?;
        if !resp.success {
            return Err(format!("falha ao consultar encontro: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "próximo encontro consultado");

        // 5. Salvar estado
        let payload = crate::events::EventFactory::save_state("nemesis_demo_state.json");
        let resp = self.send_event(crate::protocol::EventType::SaveState, payload)?;
        if !resp.success {
            return Err(format!("falha ao salvar: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "estado salvo");

        // 6. Desconectar e reconectar (simular reinicialização)
        self.disconnect()?;
        self.connect()?;

        // 7. Carregar estado
        let payload = crate::events::EventFactory::load_state("nemesis_demo_state.json");
        let resp = self.send_event(crate::protocol::EventType::LoadState, payload)?;
        if !resp.success {
            return Err(format!("falha ao carregar: {:?}", resp.error));
        }
        self.diagnostics.info("demo", "estado carregado após reconexão");

        // Limpa arquivo de teste
        let _ = std::fs::remove_file("nemesis_demo_state.json");
        let _ = std::fs::remove_file("nemesis_demo_state.json.bak");

        self.diagnostics.info("demo", "demonstração concluída com sucesso");
        Ok(())
    }
}

impl Drop for BridgeClient {
    fn drop(&mut self) {
        if self.connected {
            let _ = self.disconnect();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::events::EventFactory;

    #[test]
    fn test_client_creation() {
        let client = BridgeClient::new();
        assert!(!client.is_connected());
    }

    #[test]
    fn test_config_default() {
        let config = BridgeClientConfig::default();
        assert_eq!(config.connect_timeout_ms, 5000);
        assert_eq!(config.max_reconnect_attempts, 5);
    }

    #[test]
    fn test_serialize_roundtrip() {
        let payload = EventFactory::player_combat("p1", "n1", 50, "gun", "teste");
        let request = BridgeProtocol::new_request(crate::protocol::EventType::PlayerCombat, payload);
        let json = BridgeProtocol::serialize_request(&request);
        let request2 = BridgeProtocol::deserialize_request(&json).unwrap();
        assert_eq!(request.request_id, request2.request_id);
        assert_eq!(request.event_type, request2.event_type);
    }
}
