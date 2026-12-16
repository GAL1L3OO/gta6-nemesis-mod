use std::io;
use std::sync::Arc;
use serde::Serialize;

/// Identificador de endpoint de conexão TCP.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PipeName {
    pub server: String,
    pub client: String,
}

impl Default for PipeName {
    fn default() -> Self {
        PipeName {
            server: "127.0.0.1:9876".to_string(),
            client: "127.0.0.1:9876".to_string(),
        }
    }
}

/// Configuração do servidor TCP.
#[derive(Debug, Clone)]
pub struct IpcServerConfig {
    pub pipe_name: PipeName,
    pub max_connections: usize,
    pub message_max_size: usize,
    pub read_timeout_ms: u64,
    pub write_timeout_ms: u64,
}

impl Default for IpcServerConfig {
    fn default() -> Self {
        IpcServerConfig {
            pipe_name: PipeName::default(),
            max_connections: 32,
            message_max_size: 65536,
            read_timeout_ms: 5000,
            write_timeout_ms: 5000,
        }
    }
}

/// Abstração de transporte de mensagem bruta (bytes).
pub trait IpcTransport: Send + Sync {
    fn send(&mut self, data: &[u8]) -> io::Result<()>;
    fn receive(&mut self, buf: &mut [u8]) -> io::Result<usize>;
}

/// Servidor de IPC (TCP).
pub trait IpcServer: Send + Sync {
    type Client: IpcTransport;
    type Error: std::error::Error + Send + Sync;

    fn listen(&self) -> Result<(), Self::Error>;
    fn accept(&self) -> Result<Self::Client, Self::Error>;
    fn shutdown(&self) -> Result<(), Self::Error>;
}

/// Cliente de IPC (TCP).
pub trait IpcClient: Send + Sync {
    type Error: std::error::Error + Send + Sync;

    fn connect(&mut self) -> Result<(), Self::Error>;
    fn request(&mut self, payload: &[u8]) -> Result<Vec<u8>, Self::Error>;
    fn disconnect(&mut self) -> Result<(), Self::Error>;
}

/// Mensagem IPC serializável.
pub trait IpcMessage: Serialize + serde::de::DeserializeOwned + Send + Sync {
    const PROTOCOL_VERSION: &'static str = "1.0";
    fn version(&self) -> &'static str {
        Self::PROTOCOL_VERSION
    }
}

/// Resultado de operação IPC.
#[derive(Debug, Clone)]
pub enum IpcResult {
    Success(Vec<u8>),
    Error(String),
    Disconnected,
}

impl Default for IpcResult {
    fn default() -> Self {
        IpcResult::Error("resultado não definido".to_string())
    }
}

/// Gerenciador de conexões ativas do servidor.
pub struct ConnectionManager {
    connections: Arc<std::sync::Mutex<Vec<String>>>,
}

impl ConnectionManager {
    pub fn new() -> Self {
        ConnectionManager {
            connections: Arc::new(std::sync::Mutex::new(Vec::new())),
        }
    }

    pub fn add(&self, id: String) {
        if let Ok(mut conns) = self.connections.lock() {
            conns.push(id);
        }
    }

    pub fn remove(&self, id: &str) {
        if let Ok(mut conns) = self.connections.lock() {
            conns.retain(|c| c != id);
        }
    }

    pub fn count(&self) -> usize {
        self.connections.lock().map(|c| c.len()).unwrap_or(0)
    }

    pub fn list(&self) -> Vec<String> {
        self.connections.lock().map(|c| c.clone()).unwrap_or_default()
    }
}

impl Default for ConnectionManager {
    fn default() -> Self {
        Self::new()
    }
}
