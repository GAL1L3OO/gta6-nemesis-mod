use crate::ipc_transport::{IpcClient, PipeName, IpcTransport};
use std::io::{Read, Write};
use std::net::{TcpStream, Shutdown};
use std::time::Duration;

/// Erro do cliente IPC (TCP).
#[derive(Debug)]
pub enum TcpClientError {
    Io(std::io::Error),
    NotConnected,
    InvalidAddress,
}

impl std::fmt::Display for TcpClientError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            TcpClientError::Io(e) => write!(f, "erro de I/O: {}", e),
            TcpClientError::NotConnected => write!(f, "não conectado"),
            TcpClientError::InvalidAddress => write!(f, "endereço inválido"),
        }
    }
}

impl std::error::Error for TcpClientError {}

impl From<std::io::Error> for TcpClientError {
    fn from(e: std::io::Error) -> Self {
        TcpClientError::Io(e)
    }
}

/// Transporte TCP para o lado do cliente.
pub struct TcpTransport {
    stream: Option<TcpStream>,
    connected: bool,
}

impl TcpTransport {
    pub fn new() -> Self {
        TcpTransport {
            stream: None,
            connected: false,
        }
    }
}

impl Drop for TcpTransport {
    fn drop(&mut self) {
        if let Some(ref stream) = self.stream {
            let _ = stream.shutdown(Shutdown::Both);
        }
    }
}

impl crate::ipc_transport::IpcTransport for TcpTransport {
    fn send(&mut self, data: &[u8]) -> std::io::Result<()> {
        if !self.connected {
            return Err(std::io::Error::new(std::io::ErrorKind::NotConnected, "não conectado"));
        }
        let stream = self.stream.as_mut().unwrap();
        stream.write_all(data)?;
        Ok(())
    }

    fn receive(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        if !self.connected {
            return Err(std::io::Error::new(std::io::ErrorKind::NotConnected, "não conectado"));
        }
        let stream = self.stream.as_mut().unwrap();
        stream.read(buf)
    }
}

/// Cliente TCP para IPC.
pub struct TcpClient {
    pipe_name: PipeName,
    transport: Option<TcpTransport>,
    connect_timeout_ms: u64,
}

impl TcpClient {
    pub fn new() -> Self {
        TcpClient {
            pipe_name: PipeName::default(),
            transport: None,
            connect_timeout_ms: 5000,
        }
    }

    pub fn with_pipe_name(pipe_name: PipeName) -> Self {
        TcpClient {
            pipe_name,
            transport: None,
            connect_timeout_ms: 5000,
        }
    }

    pub fn with_timeout(mut self, timeout_ms: u64) -> Self {
        self.connect_timeout_ms = timeout_ms;
        self
    }
}

impl IpcClient for TcpClient {
    type Error = TcpClientError;

    fn connect(&mut self) -> Result<(), Self::Error> {
        let addr = self.pipe_name.client.as_str();
        let stream = TcpStream::connect(addr)
            .map_err(|_| TcpClientError::InvalidAddress)?;
        stream.set_read_timeout(Some(Duration::from_millis(self.connect_timeout_ms)))?;
        stream.set_write_timeout(Some(Duration::from_millis(self.connect_timeout_ms)))?;
        self.transport = Some(TcpTransport {
            stream: Some(stream),
            connected: true,
        });
        Ok(())
    }

    fn request(&mut self, payload: &[u8]) -> Result<Vec<u8>, Self::Error> {
        if self.transport.is_none() {
            return Err(TcpClientError::NotConnected);
        }

        let transport = self.transport.as_mut().unwrap();
        transport.send(payload)?;

        let mut response_buf = vec![0u8; 65536];
        let bytes_read = transport.receive(&mut response_buf)?;

        Ok(response_buf[..bytes_read].to_vec())
    }

    fn disconnect(&mut self) -> Result<(), Self::Error> {
        if let Some(mut transport) = self.transport.take() {
            if let Some(stream) = transport.stream.take() {
                let _ = stream.shutdown(Shutdown::Both);
            }
        }
        Ok(())
    }
}

impl Default for TcpClient {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_pipe_name_default() {
        let name = PipeName::default();
        assert!(!name.client.is_empty());
    }

    #[test]
    fn test_client_creation() {
        let client = TcpClient::new();
        assert!(client.transport.is_none());
    }

    #[test]
    fn test_client_with_timeout() {
        let client = TcpClient::new().with_timeout(10000);
        assert!(client.transport.is_none());
    }
}
