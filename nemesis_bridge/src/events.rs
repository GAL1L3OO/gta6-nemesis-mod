use crate::protocol::{EventPayload, EventType, Location};

/// Constantes de tipos de evento para referência.
pub mod types {
    pub const PLAYER_COMBAT: &str = "player_combat";
    pub const NPC_COMBAT: &str = "npc_combat";
    pub const NPC_DEATH: &str = "npc_death";
    pub const NPC_SURVIVAL: &str = "npc_survival";
    pub const PLAYER_ESCAPE: &str = "player_escape";
    pub const PLAYER_PURSUIT: &str = "player_pursuit";
    pub const NPC_ENCOUNTER: &str = "npc_encounter";
    pub const PLAYER_INTERACTION: &str = "player_interaction";
    pub const NPC_BETRAYAL: &str = "npc_betrayal";
    pub const NPC_REVENGE: &str = "npc_revenge";
    pub const NPC_TERRITORY_CHANGE: &str = "npc_territory_change";
    pub const QUERY_NPCS: &str = "query_npcs";
    pub const QUERY_NEXT_ENCOUNTER: &str = "query_next_encounter";
    pub const SAVE_STATE: &str = "save_state";
    pub const LOAD_STATE: &str = "load_state";
}

/// Factory para criação de payloads de evento comuns.
pub struct EventFactory;

impl EventFactory {
    pub fn player_combat(
        player_id: &str,
        npc_id: &str,
        damage: i32,
        weapon_category: &str,
        details: &str,
    ) -> EventPayload {
        EventPayload {
            player_id: Some(player_id.to_string()),
            npc_id: Some(npc_id.to_string()),
            damage: Some(damage),
            weapon_category: Some(weapon_category.to_string()),
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn player_combat_with_location(
        player_id: &str,
        npc_id: &str,
        damage: i32,
        weapon_category: &str,
        location: Location,
        details: &str,
    ) -> EventPayload {
        EventPayload {
            player_id: Some(player_id.to_string()),
            npc_id: Some(npc_id.to_string()),
            damage: Some(damage),
            weapon_category: Some(weapon_category.to_string()),
            location: Some(location),
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_combat(npc_id: &str, damage: i32, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: Some(damage),
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_death(npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_survival(npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn player_escape(player_id: &str, npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: Some(player_id.to_string()),
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn player_pursuit(player_id: &str, npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: Some(player_id.to_string()),
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_encounter(npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn player_interaction(player_id: &str, npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: Some(player_id.to_string()),
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_betrayal(npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_revenge(npc_id: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn npc_territory_change(npc_id: &str, territory: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: Some(territory.to_string()),
            extra: Default::default(),
        }
    }

    pub fn promote_npc(npc_id: &str, new_rank: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: Some(new_rank.to_string()),
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn add_scar(npc_id: &str, scar_description: &str, details: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: Some(npc_id.to_string()),
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(details.to_string()),
            new_rank: None,
            scar_description: Some(scar_description.to_string()),
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn query_npcs() -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: None,
            damage: None,
            weapon_category: None,
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn query_next_encounter() -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: None,
            damage: None,
            weapon_category: None,
            location: None,
            details: None,
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn save_state(path: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: None,
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(path.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }

    pub fn load_state(path: &str) -> EventPayload {
        EventPayload {
            player_id: None,
            npc_id: None,
            damage: None,
            weapon_category: None,
            location: None,
            details: Some(path.to_string()),
            new_rank: None,
            scar_description: None,
            faction: None,
            territory: None,
            extra: Default::default(),
        }
    }
}

/// Wrapper de evento com metadados de rastreamento.
#[derive(Debug, Clone)]
pub struct TrackedEvent {
    pub request_id: String,
    pub event_type: EventType,
    pub payload: EventPayload,
    pub received_at: u64,
    pub processed_at: Option<u64>,
}

impl TrackedEvent {
    pub fn new(request_id: String, event_type: EventType, payload: EventPayload) -> Self {
        TrackedEvent {
            request_id,
            event_type,
            payload,
            received_at: std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_secs(),
            processed_at: None,
        }
    }

    pub fn mark_processed(&mut self) {
        self.processed_at = Some(
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_secs(),
        );
    }

    pub fn processing_time_ms(&self) -> Option<u64> {
        self.processed_at.map(|pt| pt.saturating_sub(self.received_at) * 1000)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_player_combat_factory() {
        let payload = EventFactory::player_combat("p1", "n1", 50, "melee", "teste");
        assert_eq!(payload.player_id, Some("p1".to_string()));
        assert_eq!(payload.npc_id, Some("n1".to_string()));
        assert_eq!(payload.damage, Some(50));
        assert_eq!(payload.weapon_category, Some("melee".to_string()));
    }

    #[test]
    fn test_npc_death_factory() {
        let payload = EventFactory::npc_death("n1", "morreu em combate");
        assert_eq!(payload.npc_id, Some("n1".to_string()));
        assert_eq!(payload.damage, None);
        assert_eq!(payload.player_id, None);
    }

    #[test]
    fn test_tracked_event_processing_time() {
        let mut ev = TrackedEvent::new("req1".to_string(), EventType::PlayerCombat, EventFactory::player_combat("p1", "n1", 10, "gun", "test"));
        assert!(ev.processed_at.is_none());
        ev.mark_processed();
        assert!(ev.processed_at.is_some());
        assert!(ev.processing_time_ms().is_some());
    }
}
