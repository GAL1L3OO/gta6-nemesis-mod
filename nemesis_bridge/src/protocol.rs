use std::collections::HashMap;
use std::thread;

/// Versão do protocolo Nemesis Bridge.
pub const PROTOCOL_VERSION: &str = "1.0";

/// Tamanho máximo de mensagem (64 KB).
pub const MAX_MESSAGE_SIZE: usize = 65536;

/// Número máximo de tentativas de reconexão.
pub const MAX_RECONNECT_ATTEMPTS: u32 = 5;

/// Intervalo base entre tentativas de reconexão (ms).
pub const RECONNECT_BASE_INTERVAL_MS: u64 = 500;

/// Timeout de leitura/escrita no named pipe (ms).
pub const PIPE_TIMEOUT_MS: u32 = 5000;

/// Códigos de erro do protocolo.
#[derive(Debug, Clone, PartialEq)]
pub enum ErrorCode {
    InvalidJson,
    InvalidProtocolVersion,
    MissingRequestId,
    UnknownEventType,
    MissingRequiredField,
    InvalidFieldValue,
    EventQueueFull,
    EngineError,
    InternalError,
    NotConnected,
    ConnectionTimeout,
    Disconnected,
}

impl ErrorCode {
    pub fn as_str(&self) -> &'static str {
        match self {
            ErrorCode::InvalidJson => "invalid_json",
            ErrorCode::InvalidProtocolVersion => "invalid_protocol_version",
            ErrorCode::MissingRequestId => "missing_request_id",
            ErrorCode::UnknownEventType => "unknown_event_type",
            ErrorCode::MissingRequiredField => "missing_required_field",
            ErrorCode::InvalidFieldValue => "invalid_field_value",
            ErrorCode::EventQueueFull => "event_queue_full",
            ErrorCode::EngineError => "engine_error",
            ErrorCode::InternalError => "internal_error",
            ErrorCode::NotConnected => "not_connected",
            ErrorCode::ConnectionTimeout => "connection_timeout",
            ErrorCode::Disconnected => "disconnected",
        }
    }
}

impl std::fmt::Display for ErrorCode {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}", self.as_str())
    }
}

/// Tipos de evento suportados pelo protocolo Nemesis Bridge.
#[derive(Debug, Clone, PartialEq)]
pub enum EventType {
    PlayerCombat,
    NpcCombat,
    NpcDeath,
    NpcSurvival,
    PlayerEscape,
    PlayerPursuit,
    NpcEncounter,
    PlayerInteraction,
    NpcBetrayal,
    NpcRevenge,
    NpcTerritoryChange,
    QueryNpcs,
    QueryNextEncounter,
    SaveState,
    LoadState,
}

impl EventType {
    pub fn as_str(&self) -> &'static str {
        match self {
            EventType::PlayerCombat => "player_combat",
            EventType::NpcCombat => "npc_combat",
            EventType::NpcDeath => "npc_death",
            EventType::NpcSurvival => "npc_survival",
            EventType::PlayerEscape => "player_escape",
            EventType::PlayerPursuit => "player_pursuit",
            EventType::NpcEncounter => "npc_encounter",
            EventType::PlayerInteraction => "player_interaction",
            EventType::NpcBetrayal => "npc_betrayal",
            EventType::NpcRevenge => "npc_revenge",
            EventType::NpcTerritoryChange => "npc_territory_change",
            EventType::QueryNpcs => "query_npcs",
            EventType::QueryNextEncounter => "query_next_encounter",
            EventType::SaveState => "save_state",
            EventType::LoadState => "load_state",
        }
    }

    pub fn from_str(s: &str) -> Option<Self> {
        match s {
            "player_combat" => Some(EventType::PlayerCombat),
            "npc_combat" => Some(EventType::NpcCombat),
            "npc_death" => Some(EventType::NpcDeath),
            "npc_survival" => Some(EventType::NpcSurvival),
            "player_escape" => Some(EventType::PlayerEscape),
            "player_pursuit" => Some(EventType::PlayerPursuit),
            "npc_encounter" => Some(EventType::NpcEncounter),
            "player_interaction" => Some(EventType::PlayerInteraction),
            "npc_betrayal" => Some(EventType::NpcBetrayal),
            "npc_revenge" => Some(EventType::NpcRevenge),
            "npc_territory_change" => Some(EventType::NpcTerritoryChange),
            "query_npcs" => Some(EventType::QueryNpcs),
            "query_next_encounter" => Some(EventType::QueryNextEncounter),
            "save_state" => Some(EventType::SaveState),
            "load_state" => Some(EventType::LoadState),
            _ => None,
        }
    }
}

impl std::fmt::Display for EventType {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}", self.as_str())
    }
}

/// Coordenada 3D para localização no mundo do jogo.
#[derive(Debug, Clone)]
pub struct Location {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

/// Payload genérico de evento.
#[derive(Debug, Clone)]
pub struct EventPayload {
    pub player_id: Option<String>,
    pub npc_id: Option<String>,
    pub damage: Option<i32>,
    pub weapon_category: Option<String>,
    pub location: Option<Location>,
    pub details: Option<String>,
    pub new_rank: Option<String>,
    pub scar_description: Option<String>,
    pub faction: Option<String>,
    pub territory: Option<String>,
    pub extra: HashMap<String, JsonValue>,
}

/// Valor JSON simplificado (sem dependência externa).
#[derive(Debug, Clone)]
pub enum JsonValue {
    Null,
    Bool(bool),
    Number(i64),
    Float(f64),
    String(String),
    Array(Vec<JsonValue>),
    Object(HashMap<String, JsonValue>),
}

/// Requisição recebida pelo Bridge.
#[derive(Debug, Clone)]
pub struct Request {
    pub protocol_version: String,
    pub request_id: String,
    pub event_type: String,
    pub timestamp: u64,
    pub payload: EventPayload,
}

/// Resposta enviada pelo Bridge.
#[derive(Debug, Clone)]
pub struct Response {
    pub protocol_version: String,
    pub request_id: String,
    pub success: bool,
    pub result: Option<JsonValue>,
    pub error: Option<ResponseError>,
}

/// Informação de erro na resposta.
#[derive(Debug, Clone)]
pub struct ResponseError {
    pub code: ErrorCode,
    pub message: String,
    pub details: Option<String>,
}

/// Resultado de operação de NPC.
#[derive(Debug, Clone)]
pub struct NpcOperationResult {
    pub npc_id: u64,
    pub reputation_change: Option<i32>,
    pub rival_status: Option<String>,
    pub next_encounter: Option<bool>,
    pub encounter_type: Option<String>,
}

/// Resultado de consulta de NPCs.
#[derive(Debug, Clone)]
pub struct NpcsQueryResult {
    pub count: usize,
    pub npcs: Vec<NpcSummary>,
}

/// Resumo de NPC para consulta.
#[derive(Debug, Clone)]
pub struct NpcSummary {
    pub id: u64,
    pub nome: String,
    pub faccao: String,
    pub patente: String,
    pub status: String,
    pub revenge_score: i32,
    pub fear_score: i32,
    pub respect_score: i32,
}

/// Resultado de próximo encontro.
#[derive(Debug, Clone)]
pub struct NextEncounterResult {
    pub npc_id: Option<u64>,
    pub encounter_type: Option<String>,
}

/// Resultado de salvamento/carregamento de estado.
#[derive(Debug, Clone)]
pub struct StateResult {
    pub saved: bool,
    pub loaded: bool,
    pub path: Option<String>,
    pub message: Option<String>,
}

/// Implementação do protocolo Bridge.
pub struct BridgeProtocol;

impl BridgeProtocol {
    /// Cria uma requisição válida.
    pub fn new_request(event_type: EventType, payload: EventPayload) -> Request {
        Request {
            protocol_version: PROTOCOL_VERSION.to_string(),
            request_id: Self::generate_request_id(),
            event_type: event_type.as_str().to_string(),
            timestamp: std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_secs(),
            payload,
        }
    }

    /// Serializa uma requisição para JSON.
    pub fn serialize_request(req: &Request) -> String {
        let mut s = String::new();
        s.push_str("{\"protocol_version\":");
        s.push_str(&json_escape(&req.protocol_version));
        s.push_str(",\"request_id\":");
        s.push_str(&json_escape(&req.request_id));
        s.push_str(",\"event_type\":");
        s.push_str(&json_escape(&req.event_type));
        s.push_str(",\"timestamp\":");
        s.push_str(&req.timestamp.to_string());
        s.push_str(",\"payload\":{");
        let mut first = true;
        if let Some(ref v) = req.payload.player_id {
            if !first { s.push(','); }
            s.push_str("\"player_id\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref v) = req.payload.npc_id {
            if !first { s.push(','); }
            s.push_str("\"npc_id\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(v) = req.payload.damage {
            if !first { s.push(','); }
            s.push_str("\"damage\":");
            s.push_str(&v.to_string());
            first = false;
        }
        if let Some(ref v) = req.payload.weapon_category {
            if !first { s.push(','); }
            s.push_str("\"weapon_category\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref loc) = req.payload.location {
            if !first { s.push(','); }
            s.push_str("\"location\":{\"x\":");
            s.push_str(&loc.x.to_string());
            s.push_str(",\"y\":");
            s.push_str(&loc.y.to_string());
            s.push_str(",\"z\":");
            s.push_str(&loc.z.to_string());
            s.push_str("}");
            first = false;
        }
        if let Some(ref v) = req.payload.details {
            if !first { s.push(','); }
            s.push_str("\"details\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref v) = req.payload.new_rank {
            if !first { s.push(','); }
            s.push_str("\"new_rank\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref v) = req.payload.scar_description {
            if !first { s.push(','); }
            s.push_str("\"scar_description\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref v) = req.payload.faction {
            if !first { s.push(','); }
            s.push_str("\"faction\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        if let Some(ref v) = req.payload.territory {
            if !first { s.push(','); }
            s.push_str("\"territory\":");
            s.push_str(&json_escape(v));
            first = false;
        }
        s.push_str("}}");
        s
    }

    /// Deserializa JSON para uma requisição.
    pub fn deserialize_request(json: &str) -> Result<Request, String> {
        let parsed = parse_json_object(json)?;
        let protocol_version = get_str_field(&parsed, "protocol_version")?
            .ok_or_else(|| "campo protocol_version ausente".to_string())?;
        let request_id = get_str_field(&parsed, "request_id")?
            .ok_or_else(|| "campo request_id ausente".to_string())?;
        let event_type = get_str_field(&parsed, "event_type")?
            .ok_or_else(|| "campo event_type ausente".to_string())?;
        let timestamp = get_u64_field(&parsed, "timestamp")
            .map(|v| v.unwrap_or(0))
            .unwrap_or(0);

        // Extrai o objeto "payload" do objeto raiz antes de parsear os campos
        let payload_obj = match get_field(&parsed, "payload") {
            Some(JsonValue::Object(obj)) => obj.clone(),
            Some(JsonValue::Null) => HashMap::new(),
            _ => return Err("campo payload ausente ou inválido".to_string()),
        };
        let payload = parse_event_payload(&payload_obj)?;

        Ok(Request {
            protocol_version,
            request_id,
            event_type,
            timestamp,
            payload,
        })
    }

    /// Cria uma resposta de sucesso.
    pub fn success_response(request_id: &str, result: JsonValue) -> Response {
        Response {
            protocol_version: PROTOCOL_VERSION.to_string(),
            request_id: request_id.to_string(),
            success: true,
            result: Some(result),
            error: None,
        }
    }

    /// Cria uma resposta de erro.
    pub fn error_response(
        request_id: &str,
        code: ErrorCode,
        message: &str,
        details: Option<&str>,
    ) -> Response {
        Response {
            protocol_version: PROTOCOL_VERSION.to_string(),
            request_id: request_id.to_string(),
            success: false,
            result: None,
            error: Some(ResponseError {
                code,
                message: message.to_string(),
                details: details.map(|s| s.to_string()),
            }),
        }
    }

    /// Serializa uma resposta para JSON.
    pub fn serialize_response(resp: &Response) -> String {
        let mut s = String::new();
        s.push_str("{\"protocol_version\":");
        s.push_str(&json_escape(&resp.protocol_version));
        s.push_str(",\"request_id\":");
        s.push_str(&json_escape(&resp.request_id));
        s.push_str(",\"success\":");
        s.push_str(if resp.success { "true" } else { "false" });

        s.push_str(",\"result\":");
        match &resp.result {
            Some(v) => s.push_str(&json_value_to_string(v)),
            None => s.push_str("null"),
        }

        s.push_str(",\"error\":");
        match &resp.error {
            Some(e) => {
                s.push_str("{\"code\":");
                s.push_str(&json_escape(e.code.as_str()));
                s.push_str(",\"message\":");
                s.push_str(&json_escape(&e.message));
                s.push_str(",\"details\":");
                match &e.details {
                    Some(d) => s.push_str(&json_escape(d)),
                    None => s.push_str("null"),
                }
                s.push_str("}");
            }
            None => s.push_str("null"),
        }

        s.push('}');
        s
    }

    /// Deserializa JSON para uma resposta.
    pub fn deserialize_response(json: &str) -> Result<Response, String> {
        let parsed = parse_json_object(json)?;
        let protocol_version = get_str_field(&parsed, "protocol_version")?
            .unwrap_or_else(|| PROTOCOL_VERSION.to_string());
        let request_id = get_str_field(&parsed, "request_id")?
            .unwrap_or_default();
        let success = get_bool_field(&parsed, "success")
            .map(|v| v.unwrap_or(false))
            .unwrap_or(false);
        let result = if let Some(JsonValue::Null) = get_field(&parsed, "result") {
            None
        } else {
            get_field(&parsed, "result").cloned()
        };
        let error = get_field(&parsed, "error").and_then(|v| {
            if let JsonValue::Object(obj) = v {
                let code_result: Result<String, String> = get_str_field_inner(obj, "code");
                let code_str = code_result.unwrap_or_else(|_| "internal_error".to_string());
                let code = match code_str.as_str() {
                    "invalid_json" => ErrorCode::InvalidJson,
                    "invalid_protocol_version" => ErrorCode::InvalidProtocolVersion,
                    "missing_request_id" => ErrorCode::MissingRequestId,
                    "unknown_event_type" => ErrorCode::UnknownEventType,
                    "missing_required_field" => ErrorCode::MissingRequiredField,
                    "invalid_field_value" => ErrorCode::InvalidFieldValue,
                    "event_queue_full" => ErrorCode::EventQueueFull,
                    "engine_error" => ErrorCode::EngineError,
                    "internal_error" => ErrorCode::InternalError,
                    "not_connected" => ErrorCode::NotConnected,
                    "connection_timeout" => ErrorCode::ConnectionTimeout,
                    "disconnected" => ErrorCode::Disconnected,
                    _ => ErrorCode::InternalError,
                };
                let message_result: Result<String, String> =
                    get_str_field_inner(obj, "message");
                let message = message_result.unwrap_or_else(|_| "erro desconhecido".to_string());
                let details_result: Result<String, String> =
                    get_str_field_inner(obj, "details");
                let details = details_result.ok().filter(|d| !d.is_empty());
                Some(ResponseError { code, message, details })
            } else {
                None
            }
        });

        Ok(Response {
            protocol_version,
            request_id,
            success,
            result,
            error,
        })
    }

    /// Valida se a versão do protocolo é compatível.
    pub fn validate_version(version: &str) -> bool {
        version == PROTOCOL_VERSION
    }

    /// Valida se o tipo de evento é conhecido.
    pub fn validate_event_type(event_type: &str) -> bool {
        EventType::from_str(event_type).is_some()
    }

    fn generate_request_id() -> String {
        use std::collections::hash_map::DefaultHasher;
        use std::hash::{Hash, Hasher};
        let mut hasher = DefaultHasher::new();
        std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap_or_default()
            .as_nanos()
            .hash(&mut hasher);
        thread::current().id().hash(&mut hasher);
        format!("{:x}", hasher.finish())
    }
}

/// Escapa uma string para inclusão em JSON.
fn json_escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len() + 2);
    out.push('"');
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                out.push_str(&format!("\\u{:04x}", c as u32));
            }
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

/// Converte JsonValue para string JSON.
fn json_value_to_string(v: &JsonValue) -> String {
    match v {
        JsonValue::Null => "null".to_string(),
        JsonValue::Bool(b) => b.to_string(),
        JsonValue::Number(n) => n.to_string(),
        JsonValue::Float(f) => f.to_string(),
        JsonValue::String(s) => json_escape(s),
        JsonValue::Array(arr) => {
            let mut s = String::from("[");
            for (i, item) in arr.iter().enumerate() {
                if i > 0 { s.push(','); }
                s.push_str(&json_value_to_string(item));
            }
            s.push(']');
            s
        }
        JsonValue::Object(obj) => {
            let mut s = String::from("{");
            let mut first = true;
            for (k, v) in obj.iter() {
                if !first { s.push(','); }
                s.push_str(&json_escape(k));
                s.push(':');
                s.push_str(&json_value_to_string(v));
                first = false;
            }
            s.push('}');
            s
        }
    }
}

/// Representação simplificada de objeto JSON para parsing interno.
type JsonObject = HashMap<String, JsonValue>;

/// Faz parsing de um objeto JSON (deve começar com {).
fn parse_json_object(s: &str) -> Result<JsonObject, String> {
    let s = s.trim();
    if !s.starts_with('{') || !s.ends_with('}') {
        return Err("JSON não é um objeto".to_string());
    }
    parse_object_inner(&s[1..s.len() - 1])
}

fn parse_object_inner(s: &str) -> Result<JsonObject, String> {
    let mut obj = HashMap::new();
    let s = s.trim();
    if s.is_empty() {
        return Ok(obj);
    }

    let mut depth = 0;
    let mut in_string = false;
    let mut escaped = false;
    let mut pairs: Vec<(usize, usize)> = Vec::new();
    let mut pair_start = 0;

    for (i, c) in s.char_indices() {
        if escaped {
            escaped = false;
            continue;
        }
        if c == '\\' && in_string {
            escaped = true;
            continue;
        }
        if c == '"' {
            in_string = !in_string;
            continue;
        }
        if in_string {
            continue;
        }
        match c {
            '{' | '[' => depth += 1,
            '}' | ']' => depth -= 1,
            ':' if depth == 0 => {}
            ',' if depth == 0 => {
                pairs.push((pair_start, i));
                pair_start = i + 1;
            }
            _ => {}
        }
    }
    if !s[pair_start..].trim().is_empty() {
        pairs.push((pair_start, s.len()));
    }

    for (start, end) in pairs {
        let pair = s[start..end].trim();
        let colon_pos = pair.find(':').ok_or_else(|| format!("par inválido: {}", pair))?;
        let key_str = pair[..colon_pos].trim();
        let val_str = pair[colon_pos + 1..].trim();

        let key = if key_str.starts_with('"') && key_str.ends_with('"') {
            key_str[1..key_str.len() - 1].to_string()
        } else {
            return Err(format!("chave não é string: {}", key_str));
        };

        let value = parse_json_value(val_str)?;
        obj.insert(key, value);
    }

    Ok(obj)
}

/// Faz parsing de um valor JSON genérico.
fn parse_json_value(s: &str) -> Result<JsonValue, String> {
    let s = s.trim();
    if s.is_empty() {
        return Err("valor vazio".to_string());
    }

    match s.chars().next() {
        Some('{') => {
            if !s.ends_with('}') {
                return Err("objeto não fechado".to_string());
            }
            parse_object_inner(&s[1..s.len() - 1]).map(JsonValue::Object)
        }
        Some('[') => {
            if !s.ends_with(']') {
                return Err("array não fechado".to_string());
            }
            parse_array_inner(&s[1..s.len() - 1]).map(JsonValue::Array)
        }
        Some('"') => {
            if !s.ends_with('"') {
                return Err("string não fechada".to_string());
            }
            Ok(JsonValue::String(s[1..s.len() - 1].to_string()))
        }
        Some('t') if s == "true" => Ok(JsonValue::Bool(true)),
        Some('f') if s == "false" => Ok(JsonValue::Bool(false)),
        Some('n') if s == "null" => Ok(JsonValue::Null),
        Some(c) if c == '-' || c.is_ascii_digit() => {
            if s.contains('.') {
                s.parse::<f64>()
                    .map(JsonValue::Float)
                    .map_err(|e| format!("número inválido: {}", e))
            } else {
                s.parse::<i64>()
                    .map(JsonValue::Number)
                    .map_err(|e| format!("número inválido: {}", e))
            }
        }
        _ => Err(format!("valor JSON não reconhecido: {}", s)),
    }
}

/// Faz parsing de um array JSON.
fn parse_array_inner(s: &str) -> Result<Vec<JsonValue>, String> {
    let s = s.trim();
    if s.is_empty() {
        return Ok(Vec::new());
    }

    let mut items = Vec::new();
    let mut depth = 0;
    let mut in_string = false;
    let mut escaped = false;
    let mut item_start = 0;

    for (i, c) in s.char_indices() {
        if escaped {
            escaped = false;
            continue;
        }
        if c == '\\' && in_string {
            escaped = true;
            continue;
        }
        if c == '"' {
            in_string = !in_string;
            continue;
        }
        if in_string {
            continue;
        }
        match c {
            '{' | '[' => depth += 1,
            '}' | ']' => depth -= 1,
            ',' if depth == 0 => {
                items.push(parse_json_value(s[item_start..i].trim())?);
                item_start = i + 1;
            }
            _ => {}
        }
    }
    if item_start < s.len() {
        items.push(parse_json_value(s[item_start..].trim())?);
    }

    Ok(items)
}

/// Obtém um campo string de um objeto JSON.
fn get_str_field(obj: &JsonObject, key: &str) -> Result<Option<String>, String> {
    match obj.get(key) {
        Some(JsonValue::String(s)) => Ok(Some(s.clone())),
        Some(JsonValue::Null) => Ok(None),
        Some(_) => Err(format!("campo {} não é string", key)),
        None => Ok(None),
    }
}

fn get_str_field_inner(obj: &JsonObject, key: &str) -> Result<String, String> {
    match obj.get(key) {
        Some(JsonValue::String(s)) => Ok(s.clone()),
        Some(JsonValue::Null) => Ok(String::new()),
        Some(_) => Err(format!("campo {} não é string", key)),
        None => Err(format!("campo {} ausente", key)),
    }
}

/// Obtém um campo opcional de um objeto JSON.
fn get_field<'a>(obj: &'a JsonObject, key: &str) -> Option<&'a JsonValue> {
    obj.get(key)
}

/// Obtém um campo booleano de um objeto JSON.
fn get_bool_field(obj: &JsonObject, key: &str) -> Result<Option<bool>, String> {
    match obj.get(key) {
        Some(JsonValue::Bool(b)) => Ok(Some(*b)),
        Some(JsonValue::Null) => Ok(None),
        Some(_) => Err(format!("campo {} não é booleano", key)),
        None => Ok(None),
    }
}

/// Obtém um campo u64 de um objeto JSON.
fn get_u64_field(obj: &JsonObject, key: &str) -> Result<Option<u64>, String> {
    match obj.get(key) {
        Some(JsonValue::Number(n)) => Ok(Some(*n as u64)),
        Some(JsonValue::Null) => Ok(None),
        Some(_) => Err(format!("campo {} não é número inteiro", key)),
        None => Ok(None),
    }
}

/// Faz parsing do payload de evento a partir de um objeto JSON (já extraído do campo "payload").
fn parse_event_payload(obj: &JsonObject) -> Result<EventPayload, String> {
    let mut extra = HashMap::new();

    let player_id = get_str_field(obj, "player_id")?;
    let npc_id = get_str_field(obj, "npc_id")?;
    let damage = match obj.get("damage") {
        Some(JsonValue::Number(n)) => Some(*n as i32),
        Some(JsonValue::Null) => None,
        None => None,
        Some(_) => return Err("campo damage não é número".to_string()),
    };
    let weapon_category = get_str_field(obj, "weapon_category")?;
    let details = get_str_field(obj, "details")?;
    let new_rank = get_str_field(obj, "new_rank")?;
    let scar_description = get_str_field(obj, "scar_description")?;
    let faction = get_str_field(obj, "faction")?;
    let territory = get_str_field(obj, "territory")?;

    let location = match obj.get("location") {
        Some(JsonValue::Object(loc_obj)) => {
            let x = match loc_obj.get("x") {
                Some(JsonValue::Number(n)) => *n as f64,
                _ => return Err("campo location.x inválido".to_string()),
            };
            let y = match loc_obj.get("y") {
                Some(JsonValue::Number(n)) => *n as f64,
                _ => return Err("campo location.y inválido".to_string()),
            };
            let z = match loc_obj.get("z") {
                Some(JsonValue::Number(n)) => *n as f64,
                _ => return Err("campo location.z inválido".to_string()),
            };
            Some(Location { x, y, z })
        }
        Some(JsonValue::Null) => None,
        None => None,
        Some(_) => return Err("campo location não é objeto".to_string()),
    };

    // Campos extras não mapeados vão para o mapa extra
    let known_fields = [
        "player_id", "npc_id", "damage", "weapon_category", "location",
        "details", "new_rank", "scar_description", "faction", "territory",
    ];
    for (k, v) in obj.iter() {
        if !known_fields.contains(&k.as_str()) {
            extra.insert(k.clone(), v.clone());
        }
    }

    Ok(EventPayload {
        player_id,
        npc_id,
        damage,
        weapon_category,
        location,
        details,
        new_rank,
        scar_description,
        faction,
        territory,
        extra,
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::events::EventFactory;

    #[test]
    fn test_serialize_deserialize_request() {
        let payload = EventFactory::player_combat("player_001", "npc_001", 75, "melee", "confronto inicial");
        let request = BridgeProtocol::new_request(EventType::PlayerCombat, payload);
        let json = BridgeProtocol::serialize_request(&request);
        let request2 = BridgeProtocol::deserialize_request(&json).unwrap();
        assert_eq!(request.request_id, request2.request_id);
        assert_eq!(request.event_type, request2.event_type);
        assert_eq!(request2.payload.player_id, Some("player_001".to_string()));
        assert_eq!(request2.payload.npc_id, Some("npc_001".to_string()));
        assert_eq!(request2.payload.damage, Some(75));
    }

    #[test]
    fn test_serialize_deserialize_response() {
        let result = JsonValue::String("ok".to_string());
        let resp = BridgeProtocol::success_response("r1", result);
        let json = BridgeProtocol::serialize_response(&resp);
        let resp2 = BridgeProtocol::deserialize_response(&json).unwrap();
        assert!(resp2.success);
        assert_eq!(resp2.request_id, "r1");
    }

    #[test]
    fn test_error_response() {
        let resp = BridgeProtocol::error_response(
            "r1",
            ErrorCode::InvalidJson,
            "JSON malformado",
            Some("linha 1, coluna 5"),
        );
        let json = BridgeProtocol::serialize_response(&resp);
        let resp2 = BridgeProtocol::deserialize_response(&json).unwrap();
        assert!(!resp2.success);
        assert_eq!(resp2.error.unwrap().code, ErrorCode::InvalidJson);
    }

    #[test]
    fn test_event_type_from_str() {
        assert_eq!(EventType::from_str("player_combat"), Some(EventType::PlayerCombat));
        assert_eq!(EventType::from_str("npc_death"), Some(EventType::NpcDeath));
        assert_eq!(EventType::from_str("evento_invalido"), None);
    }

    #[test]
    fn test_validate_version() {
        assert!(BridgeProtocol::validate_version("1.0"));
        assert!(!BridgeProtocol::validate_version("2.0"));
    }

    #[test]
    fn test_json_escape() {
        let escaped = json_escape(r#"hello "world" test"#);
        assert!(escaped.contains(r#"\""#));
    }
}
