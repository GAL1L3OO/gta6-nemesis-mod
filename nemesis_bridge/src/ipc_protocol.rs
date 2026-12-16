use serde::{Deserialize, Serialize};
use crate::protocol::{ErrorCode, EventType};

const IPC_PROTOCOL_VERSION: &str = "1.0";

/// Envelope de requisição IPC.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IpcRequest {
    pub ver: String,
    pub req_id: String,
    pub ts: u64,
    #[serde(rename = "type")]
    pub event_type: String,
    pub payload: serde_json::Value,
}

/// Envelope de resposta IPC.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IpcResponse {
    pub ver: String,
    pub req_id: String,
    pub success: bool,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub result: Option<serde_json::Value>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub error: Option<IpcError>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IpcError {
    pub code: String,
    pub message: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub details: Option<String>,
}

/// Payload de evento de combate.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CombatPayload {
    pub player_id: String,
    pub npc_id: String,
    pub damage: i32,
    pub weapon_category: String,
    pub location: Option<Location3D>,
    pub details: Option<String>,
}

/// Payload de evento de morte.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct DeathPayload {
    pub npc_id: String,
    pub killer_id: Option<String>,
    pub cause: Option<String>,
    pub location: Option<Location3D>,
}

/// Payload de evento de sobrevivência.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SurvivalPayload {
    pub npc_id: String,
    pub rounds_survived: u32,
    pub status: String,
}

/// Payload de identificação de entidade (NPC ou jogador).
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IdentificationPayload {
    pub entity_id: String,
    pub entity_type: String,
    pub nome: Option<String>,
    pub faccao: Option<String>,
    pub patente: Option<String>,
    pub confidence: f64,
}

/// Payload de localização 3D.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct LocationPayload {
    pub entity_id: String,
    pub x: f64,
    pub y: f64,
    pub z: f64,
    pub area: Option<String>,
}

/// Payload de solicitação de encontro.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct EncounterRequestPayload {
    pub requester_id: String,
    pub target_npc_id: Option<String>,
    pub preferred_location: Option<Location3D>,
    pub urgency: u8,
}

/// Coordenada 3D para localização no mundo do jogo.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Location3D {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

/// Payload de cadastro de NPC.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RegisterNpcPayload {
    pub id: u64,
    pub nome: String,
    pub faccao: String,
    pub patente: String,
    pub status: Option<String>,
    pub reputacao: Option<i32>,
    pub historico: Option<Vec<String>>,
}

impl IpcRequest {
    pub fn new(event_type: EventType, payload: serde_json::Value) -> Self {
        IpcRequest {
            ver: IPC_PROTOCOL_VERSION.to_string(),
            req_id: uuid::Uuid::new_v4().to_string(),
            ts: std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_secs(),
            event_type: event_type.as_str().to_string(),
            payload,
        }
    }

    pub fn to_json(&self) -> Result<String, serde_json::Error> {
        serde_json::to_string(self)
    }

    pub fn from_json(s: &str) -> Result<Self, serde_json::Error> {
        serde_json::from_str(s)
    }

    /// Valida a versão do protocolo.
    pub fn validate_version(&self) -> bool {
        self.ver == IPC_PROTOCOL_VERSION
    }

    /// Valida se o tipo de evento é conhecido.
    pub fn validate_event_type(&self) -> bool {
        EventType::from_str(&self.event_type).is_some()
    }
}

impl IpcResponse {
    pub fn ok(req_id: &str, result: serde_json::Value) -> Self {
        IpcResponse {
            ver: IPC_PROTOCOL_VERSION.to_string(),
            req_id: req_id.to_string(),
            success: true,
            result: Some(result),
            error: None,
        }
    }

    pub fn err(
        req_id: &str,
        code: ErrorCode,
        message: &str,
        details: Option<&str>,
    ) -> Self {
        IpcResponse {
            ver: IPC_PROTOCOL_VERSION.to_string(),
            req_id: req_id.to_string(),
            success: false,
            result: None,
            error: Some(IpcError {
                code: code.as_str().to_string(),
                message: message.to_string(),
                details: details.map(|s| s.to_string()),
            }),
        }
    }

    pub fn to_json(&self) -> Result<String, serde_json::Error> {
        serde_json::to_string(self)
    }

    pub fn from_json(s: &str) -> Result<Self, serde_json::Error> {
        serde_json::from_str(s)
    }
}

impl Default for IpcResponse {
    fn default() -> Self {
        IpcResponse {
            ver: IPC_PROTOCOL_VERSION.to_string(),
            req_id: String::new(),
            success: false,
            result: None,
            error: Some(IpcError {
                code: "internal_error".to_string(),
                message: "resposta não inicializada".to_string(),
                details: None,
            }),
        }
    }
}
