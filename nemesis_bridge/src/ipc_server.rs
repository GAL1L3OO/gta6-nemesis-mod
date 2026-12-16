use crate::ipc_transport::{IpcServer, IpcServerConfig, ConnectionManager, PipeName};
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::sync::Mutex;
use std::thread;

/// Erro do servidor IPC (TCP).
#[derive(Debug)]
pub enum TcpServerError {
    Io(std::io::Error),
    InvalidAddress,
}

impl std::fmt::Display for TcpServerError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            TcpServerError::Io(e) => write!(f, "erro de I/O: {}", e),
            TcpServerError::InvalidAddress => write!(f, "endereço inválido"),
        }
    }
}

impl std::error::Error for TcpServerError {}

impl From<std::io::Error> for TcpServerError {
    fn from(e: std::io::Error) -> Self {
        TcpServerError::Io(e)
    }
}

/// Transporte TCP para o lado do servidor.
pub struct TcpTransport {
    stream: TcpStream,
}

impl TcpTransport {
    pub fn new(stream: TcpStream) -> Self {
        TcpTransport { stream }
    }
}

impl crate::ipc_transport::IpcTransport for TcpTransport {
    fn send(&mut self, data: &[u8]) -> std::io::Result<()> {
        self.stream.write_all(data)?;
        Ok(())
    }

    fn receive(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        self.stream.read(buf)
    }
}

/// Servidor TCP para IPC.
pub struct TcpServer {
    config: IpcServerConfig,
    listener: Mutex<Option<TcpListener>>,
    running: Mutex<bool>,
    connection_manager: ConnectionManager,
}

impl TcpServer {
    pub fn new(config: IpcServerConfig) -> Self {
        TcpServer {
            config,
            listener: Mutex::new(None),
            running: Mutex::new(false),
            connection_manager: ConnectionManager::new(),
        }
    }
}

impl IpcServer for TcpServer {
    type Client = TcpTransport;
    type Error = TcpServerError;

    fn listen(&self) -> Result<(), Self::Error> {
        let addr = self.config.pipe_name.server.as_str();
        let listener = TcpListener::bind(addr)
            .map_err(|_| TcpServerError::InvalidAddress)?;
        listener.set_nonblocking(true).map_err(TcpServerError::Io)?;

        {
            let mut l = self.listener.lock().unwrap();
            *l = Some(listener);
        }

        *self.running.lock().unwrap() = true;

        while *self.running.lock().unwrap() {
            let listener_opt = {
                let l = self.listener.lock().unwrap();
                l.as_ref().map(|l| l.try_clone())
            };

            if let Some(Ok(listener)) = listener_opt {
                match listener.accept() {
                    Ok((stream, addr)) => {
                        let connection_id = format!("{}:{}", addr.ip(), addr.port());
                        self.connection_manager.add(connection_id);

                        stream.set_read_timeout(Some(std::time::Duration::from_millis(
                            self.config.read_timeout_ms,
                        )))?;
                        stream.set_write_timeout(Some(std::time::Duration::from_millis(
                            self.config.write_timeout_ms,
                        )))?;

                        let transport = TcpTransport::new(stream);
                        drop(transport);
                    }
                    Err(ref e) if e.kind() == std::io::ErrorKind::WouldBlock => {
                        thread::sleep(std::time::Duration::from_millis(100));
                    }
                    Err(e) => return Err(TcpServerError::Io(e)),
                }
            } else {
                break;
            }
        }

        Ok(())
    }

    fn accept(&self) -> Result<Self::Client, Self::Error> {
        let listener_opt = {
            let l = self.listener.lock().unwrap();
            l.as_ref().map(|l| l.try_clone())
        };

        if let Some(Ok(listener)) = listener_opt {
            listener.set_nonblocking(false)?;
            let (stream, addr) = listener.accept()
                .map_err(TcpServerError::Io)?;
            let connection_id = format!("{}:{}", addr.ip(), addr.port());
            self.connection_manager.add(connection_id);

            stream.set_read_timeout(Some(std::time::Duration::from_millis(
                self.config.read_timeout_ms,
            )))?;
            stream.set_write_timeout(Some(std::time::Duration::from_millis(
                self.config.write_timeout_ms,
            )))?;

            Ok(TcpTransport::new(stream))
        } else {
            Err(TcpServerError::InvalidAddress)
        }
    }

    fn shutdown(&self) -> Result<(), Self::Error> {
        *self.running.lock().unwrap() = false;
        let mut l = self.listener.lock().unwrap();
        if let Some(listener) = l.take() {
            drop(listener);
        }
        Ok(())
    }
}

impl Default for TcpServer {
    fn default() -> Self {
        Self::new(IpcServerConfig::default())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_pipe_name_default() {
        let name = PipeName::default();
        assert!(!name.server.is_empty());
        assert!(!name.client.is_empty());
    }

    #[test]
    fn test_config_default() {
        let config = IpcServerConfig::default();
        assert_eq!(config.max_connections, 32);
        assert_eq!(config.message_max_size, 65536);
    }

    #[test]
    fn test_connection_manager() {
        let mgr = ConnectionManager::new();
        assert_eq!(mgr.count(), 0);
        mgr.add("conn1".to_string());
        mgr.add("conn2".to_string());
        assert_eq!(mgr.count(), 2);
        mgr.remove("conn1");
        assert_eq!(mgr.count(), 1);
        assert_eq!(mgr.list(), vec!["conn2".to_string()]);
    }
}
