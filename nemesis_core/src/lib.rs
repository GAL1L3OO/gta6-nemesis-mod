pub mod engine;
pub mod ffi;
pub mod model;
pub mod storage;
pub mod vodka_adapter;

pub use engine::NemesisEngine;
pub use model::{NpcRival, NemesisEvent, RegistroNpcResultado};
pub use vodka_adapter::{ExternalEvent, ExternalEventType, VodkaAdapter, VodkaEventSource};

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_criar_engine() {
        let engine = NemesisEngine::novo(42);
        assert_eq!(engine.npcs().len(), 0);
        assert_eq!(engine.eventos().len(), 0);
    }

    #[test]
    fn test_adicionar_npc_e_evento() {
        let mut engine = NemesisEngine::novo(7);
        let npc = NpcRival::novo(1, "Villain", "Cartel", "Sicario");
        engine.adicionar_npc(npc);
        assert_eq!(engine.npcs().len(), 1);

        engine.push_event("rancor", 1, "traiu o grupo");
        assert_eq!(engine.eventos().len(), 1);
        assert!(engine.npcs()[0].revenge_score > 0);
    }

    #[test]
    fn test_proximo_encontro() {
        let mut engine = NemesisEngine::novo(99);
        let npc = NpcRival::novo(5, "Rival", "Gang", "Lider");
        engine.adicionar_npc(npc);
        engine.push_event("rancor", 5, "mata aliado");
        let id = engine.proximo_encontro();
        assert_eq!(id, Some(5));
    }

    #[test]
    fn test_promover_e_cicatriz() {
        let mut engine = NemesisEngine::novo(3);
        let npc = NpcRival::novo(9, "Boss", "Mafia", "Soldado");
        engine.adicionar_npc(npc);
        assert!(engine.promover(9, "Capo"));
        assert!(engine.adicionar_cicatriz(9, "corte na face"));
        assert_eq!(engine.npcs()[0].patente, "Capo");
        assert!(engine.npcs()[0].cicatrizes.contains(&"corte na face".to_string()));
    }

    #[test]
    fn test_ffi_roundtrip() {
        unsafe {
            let ptr = ffi::nemesis_init(123);
            assert!(!ptr.is_null());
            let resultado = ffi::nemesis_next_encounter_json(ptr);
            assert!(!resultado.is_null());
            let s = std::ffi::CStr::from_ptr(resultado).to_string_lossy().into_owned();
            ffi::nemesis_free_string(resultado);
            assert!(s.contains("proximo_encontro_id"));
            ffi::nemesis_shutdown(ptr);
        }
    }

    #[test]
    fn test_salvar_estado() {
        let mut engine = NemesisEngine::novo(55);
        let npc = NpcRival::novo(77, "Test", "Faccao", "Patente");
        engine.adicionar_npc(npc);
        engine.push_event("medo", 77, "assusta civis");

        let caminho = "nemesis_state_test.json";
        let resultado = storage::salvar_estado(&engine, caminho);
        assert!(resultado.is_ok());
        assert!(std::path::Path::new(caminho).exists());
        let _ = std::fs::remove_file(caminho);
    }

    #[test]
    fn test_registro_npc_sucesso() {
        let mut engine = NemesisEngine::novo(42);
        let resultado = engine.registrar_npc(
            1,
            "Villain",
            "Cartel",
            "Sicario",
            Some("ativo"),
            Some(50),
            Some(vec!["entrada inicial".to_string()]),
        );
        assert!(resultado.sucesso);
        assert!(!resultado.duplicado);
        assert_eq!(resultado.id, 1);
        assert_eq!(engine.npcs().len(), 1);
    }

    #[test]
    fn test_registro_npc_duplicado() {
        let mut engine = NemesisEngine::novo(42);
        let r1 = engine.registrar_npc(1, "Villain", "Cartel", "Sicario", None, None, None);
        assert!(r1.sucesso);
        let r2 = engine.registrar_npc(1, "Villain2", "Cartel", "Sicario", None, None, None);
        assert!(!r2.sucesso);
        assert!(r2.duplicado);
        assert_eq!(engine.npcs().len(), 1);
    }

    #[test]
    fn test_auto_registro_desabilitado() {
        let mut engine = NemesisEngine::novo(42);
        assert!(!engine.auto_registro());
        engine.push_event("rancor", 999, "evento para NPC inexistente");
        assert_eq!(engine.npcs().len(), 0); // Não deve criar NPC
        assert_eq!(engine.eventos().len(), 1); // Evento registrado mesmo sem NPC
    }

    #[test]
    fn test_auto_registro_habilitado() {
        let mut engine = NemesisEngine::novo(42);
        engine.set_auto_registro(true);
        assert!(engine.auto_registro());
        engine.push_event("rancor", 999, "evento para NPC inexistente");
        // Deve ter criado um NPC placeholder
        assert_eq!(engine.npcs().len(), 1);
        assert_eq!(engine.npcs()[0].id, 1000);
    }

    #[test]
    fn test_vodka_adapter_inject_and_fetch() {
        let mut adapter = VodkaAdapter::new("test_source");
        assert!(adapter.is_available());

        let evento = ExternalEvent {
            source: "test_source".to_string(),
            event_type: ExternalEventType::Death,
            actor_id: Some("player_1".to_string()),
            target_id: Some("42".to_string()),
            timestamp_ms: 1000,
            payload: serde_json::json!({"causa": "dano_grave"}),
        };
        adapter.inject_event(evento);

        let eventos = adapter.fetch_events().unwrap();
        assert_eq!(eventos.len(), 1);
        assert_eq!(eventos[0].event_type, ExternalEventType::Death);
    }

    #[test]
    fn test_vodka_to_nemesis_event() {
        let adapter = VodkaAdapter::new("test_source");
        let evento = ExternalEvent {
            source: "test_source".to_string(),
            event_type: ExternalEventType::NpcIdentified,
            actor_id: Some("npc_1".to_string()),
            target_id: Some("10".to_string()),
            timestamp_ms: 2000,
            payload: serde_json::json!({"nome": "Villain", "facao": "Cartel"}),
        };
        let nemesis_ev = adapter.to_nemesis_event(&evento).unwrap();
        assert_eq!(nemesis_ev.tipo, "npc_identified");
        assert_eq!(nemesis_ev.alvo_id, 10);
        assert!(nemesis_ev.detalhes.contains("Villain"));
    }

    #[test]
    fn test_registro_npc_json_serializavel() {
        let mut engine = NemesisEngine::novo(42);
        engine.registrar_npc(1, "Test", "Fac", "Pat", Some("ativo"), Some(30), None);

        let json = storage::engine_para_json(&engine);
        let estado: serde_json::Value = serde_json::from_str(&json).unwrap();
        assert_eq!(estado["npcs"].as_array().unwrap().len(), 1);
        assert_eq!(estado["npcs"][0]["id"], 1);
    }

    #[test]
    fn test_restauracao_nao_reaplica_eventos() {
        let mut engine = NemesisEngine::novo(77);
        engine.adicionar_npc(NpcRival::novo(5, "Teste", "Grupo", "A"));
        engine.push_event("rancor", 5, "primeiro");
        engine.push_event("medo", 5, "segundo");
        let caminho = std::env::temp_dir().join(format!("nemesis_roundtrip_{}.json", std::process::id()));
        let caminho = caminho.to_str().unwrap();
        storage::salvar_estado(&engine, caminho).unwrap();
        let mut loaded = storage::carregar_estado(caminho).unwrap();
        assert_eq!(storage::engine_para_json(&engine), storage::engine_para_json(&loaded));
        loaded.push_event("medo", 5, "terceiro");
        assert_eq!(loaded.eventos()[2].timestamp, 2);
        assert_eq!(loaded.npcs()[0].historico.len(), engine.npcs()[0].historico.len() + 1);
        std::fs::remove_file(caminho).unwrap();
    }

    #[test]
    fn test_roundtrip_com_npcs() {
        let mut engine = NemesisEngine::novo(77);
        engine.registrar_npc(
            5,
            "Rival",
            "Gang",
            "Lider",
            Some("ativo"),
            Some(80),
            Some(vec!["primeiro encontro".to_string()]),
        );
        engine.push_event("medo", 5, "assusta o jogador");

        let caminho = "nemesis_roundtrip_test.json";
        storage::salvar_estado(&engine, caminho).unwrap();

        let engine_carregado = storage::carregar_estado(caminho).unwrap();
        assert_eq!(engine_carregado.npcs().len(), 1);
        assert_eq!(engine_carregado.npcs()[0].id, 5);
        assert_eq!(engine_carregado.npcs()[0].respect_score, 80);
        assert_eq!(engine_carregado.eventos().len(), 1);
        assert_eq!(engine_carregado.eventos()[0].tipo, "medo");

        let _ = std::fs::remove_file(caminho);
    }

    #[test]
    fn test_load_idempotente_sem_duplicar_historico_ou_scores() {
        let mut engine = NemesisEngine::novo(1234);
        engine.registrar_npc(10, "Salvadore", "Italian Mafia", "Tenente", Some("ativo"), Some(30), None);
        engine.push_event("nocaute", 10, "Nocauteado em Vice Beach");
        engine.push_event("humilhado", 10, "Poupado e humilhado na rua");

        let rev_antes = engine.obter_npc(10).unwrap().revenge_score;
        let fear_antes = engine.obter_npc(10).unwrap().fear_score;
        let hist_antes = engine.obter_npc(10).unwrap().historico.len();
        let tracos_antes = engine.obter_npc(10).unwrap().tracos.clone();

        let caminho = "nemesis_idempotency_test.json";
        storage::salvar_estado(&engine, caminho).unwrap();
        let recarregado1 = storage::carregar_estado(caminho).unwrap();
        storage::salvar_estado(&recarregado1, caminho).unwrap();
        let recarregado2 = storage::carregar_estado(caminho).unwrap();

        let npc = recarregado2.obter_npc(10).unwrap();
        assert_eq!(npc.revenge_score, rev_antes);
        assert_eq!(npc.fear_score, fear_antes);
        assert_eq!(npc.historico.len(), hist_antes);
        assert_eq!(npc.tracos, tracos_antes);

        let _ = std::fs::remove_file(caminho);
    }

    #[test]
    fn test_ffi_cpp_schema_e_dossie_npc() {
        unsafe {
            let ptr = ffi::nemesis_init(2026);
            let ev_cpp = std::ffi::CString::new(
                r#"{"npc_id":101,"kind":"nocaute","context":"Briga em Downtown","nome":"Victor Navarro","faccao":"Kingfishers","patente":"Tenente"}"#,
            )
            .unwrap();
            let resp = ffi::nemesis_push_event_json(ptr, ev_cpp.as_ptr());
            let resp_s = std::ffi::CStr::from_ptr(resp).to_string_lossy().into_owned();
            ffi::nemesis_free_string(resp);
            assert!(resp_s.contains("\"status\":\"ok\""));
            assert!(resp_s.contains("anti_melee"));

            let doc = ffi::nemesis_get_npc_json(ptr, 101);
            let doc_s = std::ffi::CStr::from_ptr(doc).to_string_lossy().into_owned();
            ffi::nemesis_free_string(doc);
            assert!(doc_s.contains("Victor Navarro"));
            assert!(doc_s.contains("hematomas de briga"));

            ffi::nemesis_shutdown(ptr);
        }
    }
}
