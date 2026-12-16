use crate::protocol::{EventPayload, EventType, Location};

/// Erros de validação de eventos.
#[derive(Debug, Clone, PartialEq)]
pub enum ValidationError {
    UnknownEventType(String),
    MissingField(String),
    InvalidFieldValue(String, String),
    PayloadTooLarge(usize),
    InvalidNpcId(String),
    InvalidPlayerId(String),
    InvalidDamage(i32),
    InvalidTimestamp(u64),
}

impl std::fmt::Display for ValidationError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            ValidationError::UnknownEventType(t) => write!(f, "tipo de evento desconhecido: {}", t),
            ValidationError::MissingField(campo) => write!(f, "campo obrigatório ausente: {}", campo),
            ValidationError::InvalidFieldValue(campo, valor) => {
                write!(f, "valor inválido para {}: {}", campo, valor)
            }
            ValidationError::PayloadTooLarge(tamanho) => {
                write!(f, "payload excede limite: {} bytes", tamanho)
            }
            ValidationError::InvalidNpcId(id) => write!(f, "ID de NPC inválido: {}", id),
            ValidationError::InvalidPlayerId(id) => write!(f, "ID de jogador inválido: {}", id),
            ValidationError::InvalidDamage(dano) => write!(f, "dano inválido: {}", dano),
            ValidationError::InvalidTimestamp(ts) => write!(f, "timestamp inválido: {}", ts),
        }
    }
}

/// Função auxiliar para validar evento completo.
pub fn validate_event(event_type: &str, payload: &EventPayload) -> Result<EventType, ValidationError> {
    EventValidator::validate_event_type(event_type).and_then(|et| {
        EventValidator::validate_payload(&et, payload).map(|_| et)
    })
}

/// Validador de eventos do protocolo Nemesis Bridge.
pub struct EventValidator;

impl EventValidator {
    /// Valida um tipo de evento string.
    pub fn validate_event_type(event_type: &str) -> Result<EventType, ValidationError> {
        EventType::from_str(event_type).ok_or_else(|| {
            ValidationError::UnknownEventType(event_type.to_string())
        })
    }

    /// Valida um payload de evento completo.
    pub fn validate_payload(event_type: &EventType, payload: &EventPayload) -> Result<(), ValidationError> {
        match event_type {
            EventType::PlayerCombat => {
                Self::validate_player_combat(payload)?;
            }
            EventType::NpcCombat => {
                Self::validate_npc_combat(payload)?;
            }
            EventType::NpcDeath => {
                Self::validate_npc_death(payload)?;
            }
            EventType::NpcSurvival => {
                Self::validate_npc_survival(payload)?;
            }
            EventType::PlayerEscape => {
                Self::validate_player_escape(payload)?;
            }
            EventType::PlayerPursuit => {
                Self::validate_player_pursuit(payload)?;
            }
            EventType::NpcEncounter => {
                Self::validate_npc_encounter(payload)?;
            }
            EventType::PlayerInteraction => {
                Self::validate_player_interaction(payload)?;
            }
            EventType::NpcBetrayal => {
                Self::validate_npc_betrayal(payload)?;
            }
            EventType::NpcRevenge => {
                Self::validate_npc_revenge(payload)?;
            }
            EventType::NpcTerritoryChange => {
                Self::validate_npc_territory_change(payload)?;
            }
            EventType::QueryNpcs => {}
            EventType::QueryNextEncounter => {}
            EventType::SaveState => {}
            EventType::LoadState => {}
        }
        Ok(())
    }

    fn validate_player_combat(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.player_id.is_none() {
            return Err(ValidationError::MissingField("player_id".to_string()));
        }
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        if let Some(dano) = payload.damage {
            if dano < 0 {
                return Err(ValidationError::InvalidDamage(dano));
            }
        }
        Ok(())
    }

    fn validate_npc_combat(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        if let Some(dano) = payload.damage {
            if dano < 0 {
                return Err(ValidationError::InvalidDamage(dano));
            }
        }
        Ok(())
    }

    fn validate_npc_death(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_npc_survival(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_player_escape(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.player_id.is_none() {
            return Err(ValidationError::MissingField("player_id".to_string()));
        }
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_player_pursuit(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.player_id.is_none() {
            return Err(ValidationError::MissingField("player_id".to_string()));
        }
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_npc_encounter(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_player_interaction(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.player_id.is_none() {
            return Err(ValidationError::MissingField("player_id".to_string()));
        }
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_npc_betrayal(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_npc_revenge(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        Ok(())
    }

    fn validate_npc_territory_change(payload: &EventPayload) -> Result<(), ValidationError> {
        if payload.npc_id.is_none() {
            return Err(ValidationError::MissingField("npc_id".to_string()));
        }
        if payload.territory.is_none() {
            return Err(ValidationError::MissingField("territory".to_string()));
        }
        Ok(())
    }

    /// Valida um ID de NPC (string numérica não vazia).
    pub fn validate_npc_id(id: &str) -> Result<u64, ValidationError> {
        if id.is_empty() {
            return Err(ValidationError::InvalidNpcId(id.to_string()));
        }
        id.parse::<u64>()
            .map_err(|_| ValidationError::InvalidNpcId(id.to_string()))
    }

    /// Valida um ID de jogador (não vazio).
    pub fn validate_player_id(id: &str) -> Result<(), ValidationError> {
        if id.is_empty() || id.len() > 64 {
            return Err(ValidationError::InvalidPlayerId(id.to_string()));
        }
        Ok(())
    }

    /// Valida um timestamp.
    pub fn validate_timestamp(ts: u64) -> Result<(), ValidationError> {
        if ts > u64::MAX / 2 {
            return Err(ValidationError::InvalidTimestamp(ts));
        }
        Ok(())
    }

    /// Valida o tamanho de um payload serializado.
    pub fn validate_size(tamanho_bytes: usize) -> Result<(), ValidationError> {
        const MAX_PAYLOAD: usize = 65536;
        if tamanho_bytes > MAX_PAYLOAD {
            return Err(ValidationError::PayloadTooLarge(tamanho_bytes));
        }
        Ok(())
    }

    /// Valida uma localização (coordenadas finitas).
    pub fn validate_location(loc: &Location) -> Result<(), ValidationError> {
        if !loc.x.is_finite() || !loc.y.is_finite() || !loc.z.is_finite() {
            return Err(ValidationError::InvalidFieldValue(
                "location".to_string(),
                "coordenadas não finitas".to_string(),
            ));
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::protocol::EventPayload;

    #[test]
    fn test_validate_player_combat_ok() {
        let payload = EventPayload {
            player_id: Some("player_001".to_string()),
            npc_id: Some("npc_104".to_string()),
            damage: Some(75),
            weapon_category: Some("melee".to_string()),
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        };
        assert!(EventValidator::validate_payload(&EventType::PlayerCombat, &payload).is_ok());
    }

    #[test]
    fn test_validate_player_combat_missing_player() {
        let payload = EventPayload {
            player_id: None,
            npc_id: Some("npc_104".to_string()),
            damage: Some(75),
            weapon_category: None,
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        };
        let err = EventValidator::validate_payload(&EventType::PlayerCombat, &payload).unwrap_err();
        assert!(matches!(err, ValidationError::MissingField(_)));
    }

    #[test]
    fn test_validate_invalid_damage() {
        let payload = EventPayload {
            player_id: Some("p1".to_string()),
            npc_id: Some("n1".to_string()),
            damage: Some(-10),
            weapon_category: None,
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        };
        let err = EventValidator::validate_payload(&EventType::PlayerCombat, &payload).unwrap_err();
        assert!(matches!(err, ValidationError::InvalidDamage(_)));
    }

    #[test]
    fn test_validate_unknown_event_type() {
        let err = EventValidator::validate_event_type("evento_invalido").unwrap_err();
        assert!(matches!(err, ValidationError::UnknownEventType(_)));
    }

    #[test]
    fn test_validate_npc_id() {
        assert_eq!(EventValidator::validate_npc_id("42"), Ok(42));
        assert!(EventValidator::validate_npc_id("").is_err());
        assert!(EventValidator::validate_npc_id("abc").is_err());
    }

    #[test]
    fn test_validate_player_id() {
        assert!(EventValidator::validate_player_id("player_001").is_ok());
        assert!(EventValidator::validate_player_id("").is_err());
    }

    #[test]
    fn test_validate_event_function() {
        let payload = EventPayload {
            player_id: Some("p1".to_string()),
            npc_id: Some("n1".to_string()),
            damage: Some(50),
            weapon_category: None,
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        };
        let result = validate_event("player_combat", &payload);
        assert!(result.is_ok());
        assert_eq!(result.unwrap(), EventType::PlayerCombat);
    }
}
