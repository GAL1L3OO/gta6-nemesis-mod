use nemesis_core::engine::NemesisEngine;
use nemesis_core::model::NpcRival;
use nemesis_core::storage;
use std::path::Path;

fn main() {
    println!("=== Nemesis Simulator v0.1 ===");
    let mut engine = NemesisEngine::novo(20240615);

    // Cria NPCs rivais
    let mut r1 = NpcRival::novo(101, "Viktor", "Cartel del Norte", "Sicario");
    r1.tracos.push("implacavel".to_string());
    r1.tracos.push("tatico".to_string());

    let mut r2 = NpcRival::novo(102, "Mara", "Las Sombras", "Tenente");
    r2.tracos.push("volatil".to_string());

    let mut r3 = NpcRival::novo(103, "Rico", "Cartel del Norte", "Capo");
    r3.tracos.push("carismatico".to_string());

    engine.adicionar_npc(r1);
    engine.adicionar_npc(r2);
    engine.adicionar_npc(r3);

    println!("\n[NPCs criados]");
    for npc in engine.npcs() {
        println!(
            "  {} - {} ({}) | Patente: {} | R:{} F:{} Rsp:{}",
            npc.id,
            npc.nome,
            npc.faccao,
            npc.patente,
            npc.revenge_score,
            npc.fear_score,
            npc.respect_score
        );
    }

    // Encontros e eventos
    println!("\n[Eventos da campanha]");
    engine.push_event(
        "rancor",
        101,
        "Viktor traiu o jogador em um assalto",
    );
    engine.push_event("medo", 102, "Mara assustou um informante");
    engine.push_event(
        "dano_grave",
        103,
        "Rico foi alvejado em troca de tiros",
    );
    engine.push_event(
        "rancor",
        101,
        "Viktor sequestrou um aliado",
    );

    // Evolui reputacao
    engine.evoluir_reputacao();

    println!("\n[Pos evolucao de reputacao]");
    for npc in engine.npcs() {
        println!(
            "  {} | Status: {} | Cicatrizes: {:?} | R:{} F:{} Rsp:{}",
            npc.nome,
            npc.status,
            npc.cicatrizes,
            npc.revenge_score,
            npc.fear_score,
            npc.respect_score
        );
    }

    // Promove o mais vingativo / proximo encontro
    println!("\n[Proximo encontro / emboscada]");
    if let Some(id) = engine.proximo_encontro() {
        println!("  Alvo selecionado: ID {}", id);
        engine.promover(id, "Lider de Celula");
        engine.adicionar_cicatriz(id, "marca de bala");
        println!("  Promovido e cicatriz adicionada.");
    } else {
        println!("  Nenhum NPC disponivel.");
    }

    // Salva estado
    let caminho = "nemesis_state.json";
    match storage::salvar_estado(&engine, caminho) {
        Ok(()) => println!("\n[Salvo] Estado persistido em {}", caminho),
        Err(e) => eprintln!("\n[Erro ao salvar] {}", e),
    }

    // Recarrega (simulacao)
    println!("\n[Recarga de estado]");
    match storage::carregar_estado(caminho) {
        Ok(engine2) => {
            println!("  Estado carregado. NPCs: {}", engine2.npcs().len());
        }
        Err(e) => {
            eprintln!("  [Erro ao carregar] {}", e);
        }
    }

    // Limpa arquivo de teste
    let _ = std::fs::remove_file(caminho);

    println!("\n=== Simulacao concluida com sucesso ===");
}
