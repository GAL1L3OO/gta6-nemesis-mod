use nemesis_bridge::diagnostics::{Diagnostics, LogLevel};
use nemesis_bridge::events::EventFactory;
use nemesis_bridge::protocol::{BridgeProtocol, EventType};
use std::io::{BufRead, Write};
use std::process::{Command, Stdio};

fn main() {
    println!("=== Nemesis Bridge Host ===");
    println!("Coordenando servidor e cliente...\n");

    let exe_path = std::env::current_exe().unwrap();

    let mut server_child = Command::new(&exe_path)
        .arg("--bridge-server")
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .expect("Falha ao iniciar servidor bridge");

    let server_stdin = server_child.stdin.take().expect("stdin não disponível");
    let server_stdout = server_child.stdout.take().expect("stdout não disponível");

    let mut server_writer = std::io::BufWriter::new(server_stdin);
    let mut server_reader = std::io::BufReader::new(server_stdout);

    // Aguarda a linha de identificação do servidor
    let mut linha = String::new();
    server_reader.read_line(&mut linha).expect("Falha ao ler identificação do servidor");
    println!("Servidor: {}", linha.trim());

    let diag = Diagnostics::new();
    diag.set_level(LogLevel::Debug);

    // 1. Envia player_combat
    let req = BridgeProtocol::new_request(
        EventType::PlayerCombat,
        EventFactory::player_combat("player_001", "npc_001", 75, "melee", "confronto inicial"),
    );
    let json = BridgeProtocol::serialize_request(&req);
    writeln!(server_writer, "{}", json).unwrap();
    server_writer.flush().unwrap();

    linha.clear();
    server_reader.read_line(&mut linha).unwrap();
    println!("Resposta player_combat: {}", linha.trim());

    // 2. Envia npc_betrayal
    let req = BridgeProtocol::new_request(
        EventType::NpcBetrayal,
        EventFactory::npc_betrayal("npc_001", "traição detectada"),
    );
    let json = BridgeProtocol::serialize_request(&req);
    writeln!(server_writer, "{}", json).unwrap();
    server_writer.flush().unwrap();

    linha.clear();
    server_reader.read_line(&mut linha).unwrap();
    println!("Resposta npc_betrayal: {}", linha.trim());

    // 3. Envia query_next_encounter
    let req = BridgeProtocol::new_request(
        EventType::QueryNextEncounter,
        EventFactory::query_next_encounter(),
    );
    let json = BridgeProtocol::serialize_request(&req);
    writeln!(server_writer, "{}", json).unwrap();
    server_writer.flush().unwrap();

    linha.clear();
    server_reader.read_line(&mut linha).unwrap();
    println!("Resposta query_next_encounter: {}", linha.trim());

    // 4. Envia save_state
    let req = BridgeProtocol::new_request(
        EventType::SaveState,
        EventFactory::save_state("nemesis_host_test.json"),
    );
    let json = BridgeProtocol::serialize_request(&req);
    writeln!(server_writer, "{}", json).unwrap();
    server_writer.flush().unwrap();

    linha.clear();
    server_reader.read_line(&mut linha).unwrap();
    println!("Resposta save_state: {}", linha.trim());

    // 5. Fecha o stdin do servidor para encerrar
    drop(server_writer);

    // Aguarda o servidor terminar
    let status = server_child.wait().expect("Falha ao aguardar servidor");
    println!("Servidor finalizado com status: {}", status);

    // Limpa arquivos de teste
    let _ = std::fs::remove_file("nemesis_host_test.json");
    let _ = std::fs::remove_file("nemesis_host_test.json.bak");

    println!("\n=== Host finalizado com sucesso ===");
}
