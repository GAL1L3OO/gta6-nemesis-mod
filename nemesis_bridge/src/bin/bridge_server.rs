use nemesis_bridge::server::BridgeServer;
use std::env;
use std::io::Write;

fn main() {
    let args: Vec<String> = env::args().collect();

    if args.contains(&"--bridge-server".to_string()) {
        // Modo servidor: processa requisições via stdio
        let mut server = BridgeServer::new();
        server.run_stdio();
    } else {
        // Modo padrão: imprime linha de identificação para o host
        println!("NEMESIS_BRIDGE_READY");
        std::io::stdout().flush().unwrap();

        let mut server = BridgeServer::new();
        server.run_stdio();
    }
}
