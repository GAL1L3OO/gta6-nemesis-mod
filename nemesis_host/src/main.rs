use nemesis_bridge::diagnostics::{Diagnostics, LogLevel};
use nemesis_bridge::ffi_adapter::FfiAdapter;

fn main() {
    println!("=== Nemesis Host v0.2 ===\n");

    let diag = Diagnostics::new();
    diag.set_level(LogLevel::Info);

    // Cria adaptador FFI e inicializa engine
    let adapter = FfiAdapter::new(diag);
    adapter.init(42).expect("Falha ao inicializar engine Nemesis Core");
    println!("[OK] Engine inicializado com seed=42\n");

    // 1. Envia eventos via FFI (mesmo sem NPCs pré-existentes, eventos são registrados)
    println!("--- Enviando eventos via FFI ---");
    let eventos = [
        r#"{"tipo":"rancor","alvo_id":1,"detalhes":"traição inicial"}"#,
        r#"{"tipo":"medo","alvo_id":2,"detalhes":"NPC avistou o jogador"}"#,
        r#"{"tipo":"reputacao_positiva","alvo_id":1,"detalhes":"ajudou o grupo"}"#,
    ];

    for (i, json) in eventos.iter().enumerate() {
        match adapter.push_event_json(json) {
            Ok(resp) => println!("  Evento {}: {}", i + 1, resp.trim()),
            Err(e) => println!("  Evento {}: ERRO - {}", i + 1, e),
        }
    }
    println!();

    // 2. Consulta próximo encontro
    println!("--- Consultando próximo encontro ---");
    match adapter.next_encounter() {
        Ok(resp) => println!("  Resultado: {}", resp.trim()),
        Err(e) => println!("  ERRO: {}", e),
    }
    println!();

    // 3. Salva estado
    let caminho_estado = "nemesis_host_state.json";
    println!("--- Salvando estado em '{}' ---", caminho_estado);
    match adapter.save(caminho_estado) {
        Ok(resp) => println!("  Resultado: {}", resp.trim()),
        Err(e) => println!("  ERRO: {}", e),
    }
    println!();

    // 4. Recarrega estado
    println!("--- Recarregando estado de '{}' ---", caminho_estado);
    match adapter.load(caminho_estado) {
        Ok(resp) => println!("  Resultado: {}", resp.trim()),
        Err(e) => println!("  ERRO: {}", e),
    }
    println!();

    // 5. Consulta próximo encontro após recarga
    println!("--- Consultando próximo encontro após recarga ---");
    match adapter.next_encounter() {
        Ok(resp) => println!("  Resultado: {}", resp.trim()),
        Err(e) => println!("  ERRO: {}", e),
    }
    println!();

    // 6. Desliga engine
    adapter.shutdown().expect("Falha ao desligar engine");
    println!("[OK] Engine desligado");

    // Limpa arquivo de teste
    let _ = std::fs::remove_file(caminho_estado);
    let _ = std::fs::remove_file(format!("{}.bak", caminho_estado));

    println!("\n=== Nemesis Host finalizado com sucesso ===");
}
