use std::collections::HashMap;
use std::sync::{Mutex};
use std::time::{SystemTime, UNIX_EPOCH};

/// Níveis de log suportados.
/// Ordem: Trace < Debug < Info < Warn < Error (Error é o mais severo).
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum LogLevel {
    Error,
    Warn,
    Info,
    Debug,
    Trace,
}

impl LogLevel {
    pub fn as_str(&self) -> &'static str {
        match self {
            LogLevel::Error => "ERROR",
            LogLevel::Warn => "WARN",
            LogLevel::Info => "INFO",
            LogLevel::Debug => "DEBUG",
            LogLevel::Trace => "TRACE",
        }
    }

    pub fn from_str(s: &str) -> Option<Self> {
        match s.to_uppercase().as_str() {
            "ERROR" => Some(LogLevel::Error),
            "WARN" => Some(LogLevel::Warn),
            "INFO" => Some(LogLevel::Info),
            "DEBUG" => Some(LogLevel::Debug),
            "TRACE" => Some(LogLevel::Trace),
            _ => None,
        }
    }
}

/// Implementa Ord manualmente para que Error > Warn > Info > Debug < Trace.
impl PartialOrd for LogLevel {
    fn partial_cmp(&self, other: &Self) -> Option<std::cmp::Ordering> {
        Some(self.cmp(other))
    }
}

impl Ord for LogLevel {
    fn cmp(&self, other: &Self) -> std::cmp::Ordering {
        let ordem = |l: &LogLevel| match l {
            LogLevel::Trace => 0,
            LogLevel::Debug => 1,
            LogLevel::Info => 2,
            LogLevel::Warn => 3,
            LogLevel::Error => 4,
        };
        ordem(self).cmp(&ordem(other))
    }
}

/// Entrada de log estruturada.
#[derive(Debug, Clone)]
pub struct LogEntry {
    pub timestamp: u64,
    pub level: LogLevel,
    pub component: String,
    pub message: String,
    pub details: Option<String>,
}

impl LogEntry {
    pub fn new(level: LogLevel, component: &str, message: &str) -> Self {
        LogEntry {
            timestamp: SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap_or_default()
                .as_secs(),
            level,
            component: component.to_string(),
            message: message.to_string(),
            details: None,
        }
    }

    pub fn with_details(mut self, details: &str) -> Self {
        self.details = Some(details.to_string());
        self
    }

    pub fn to_string_line(&self) -> String {
        let mut s = format!(
            "[{}] [{}] {}: {}",
            self.timestamp,
            self.level.as_str(),
            self.component,
            self.message
        );
        if let Some(ref d) = self.details {
            s.push_str(&format!(" | {}", d));
        }
        s
    }
}

/// Coletor de métricas e logs do Bridge.
pub struct Diagnostics {
    level: Mutex<LogLevel>,
    logs: Mutex<Vec<LogEntry>>,
    max_logs: usize,
    counters: Mutex<HashMap<String, u64>>,
}

impl Diagnostics {
    pub fn new() -> Self {
        Diagnostics {
            level: Mutex::new(LogLevel::Info),
            logs: Mutex::new(Vec::new()),
            max_logs: 10000,
            counters: Mutex::new(HashMap::new()),
        }
    }

    pub fn with_max_logs(mut self, max: usize) -> Self {
        self.max_logs = max;
        self
    }

    /// Define o nível mínimo de log.
    pub fn set_level(&self, level: LogLevel) {
        *self.level.lock().unwrap() = level;
    }

    /// Registra um log se o nível for suficiente (level >= min_level).
    pub fn log(&self, level: LogLevel, component: &str, message: &str) {
        let min_level = self.level.lock().unwrap().clone();
        if level < min_level {
            return;
        }
        let entry = LogEntry::new(level, component, message);
        let mut logs = self.logs.lock().unwrap();
        logs.push(entry);
        if logs.len() > self.max_logs {
            logs.remove(0);
        }
    }

    /// Registra um log com detalhes.
    pub fn log_with_details(&self, level: LogLevel, component: &str, message: &str, details: &str) {
        let min_level = self.level.lock().unwrap().clone();
        if level < min_level {
            return;
        }
        let entry = LogEntry::new(level, component, message).with_details(details);
        let mut logs = self.logs.lock().unwrap();
        logs.push(entry);
        if logs.len() > self.max_logs {
            logs.remove(0);
        }
    }

    /// Atalhos de conveniência.
    pub fn error(&self, component: &str, message: &str) {
        self.log(LogLevel::Error, component, message);
    }

    pub fn warn(&self, component: &str, message: &str) {
        self.log(LogLevel::Warn, component, message);
    }

    pub fn info(&self, component: &str, message: &str) {
        self.log(LogLevel::Info, component, message);
    }

    pub fn debug(&self, component: &str, message: &str) {
        self.log(LogLevel::Debug, component, message);
    }

    pub fn trace(&self, component: &str, message: &str) {
        self.log(LogLevel::Trace, component, message);
    }

    /// Incrementa um contador nomeado.
    pub fn inc(&self, name: &str) {
        let mut counters = self.counters.lock().unwrap();
        *counters.entry(name.to_string()).or_insert(0) += 1;
    }

    /// Retorna o valor de um contador.
    pub fn get_counter(&self, name: &str) -> u64 {
        self.counters.lock().unwrap().get(name).copied().unwrap_or(0)
    }

    /// Retorna todos os logs.
    pub fn logs(&self) -> Vec<LogEntry> {
        self.logs.lock().unwrap().clone()
    }

    /// Retorna logs filtrados por nível.
    pub fn logs_by_level(&self, level: LogLevel) -> Vec<LogEntry> {
        self.logs.lock().unwrap().iter().filter(|e| e.level == level).cloned().collect()
    }

    /// Limpa todos os logs.
    pub fn clear_logs(&self) {
        self.logs.lock().unwrap().clear();
    }

    /// Retorna o número total de logs.
    pub fn log_count(&self) -> usize {
        self.logs.lock().unwrap().len()
    }

    /// Resumo de diagnóstico.
    pub fn summary(&self) -> DiagnosticsSummary {
        let logs = self.logs.lock().unwrap();
        let counters = self.counters.lock().unwrap();
        let error_count = logs.iter().filter(|e| e.level == LogLevel::Error).count();
        let warn_count = logs.iter().filter(|e| e.level == LogLevel::Warn).count();
        let info_count = logs.iter().filter(|e| e.level == LogLevel::Info).count();
        DiagnosticsSummary {
            total_logs: logs.len(),
            error_count,
            warn_count,
            info_count,
            counters: counters.clone(),
        }
    }
}

/// Resumo de diagnóstico.
#[derive(Debug, Clone)]
pub struct DiagnosticsSummary {
    pub total_logs: usize,
    pub error_count: usize,
    pub warn_count: usize,
    pub info_count: usize,
    pub counters: HashMap<String, u64>,
}

impl Default for Diagnostics {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_log_levels() {
        assert!(LogLevel::Error > LogLevel::Warn);
        assert!(LogLevel::Warn > LogLevel::Info);
        assert!(LogLevel::Info > LogLevel::Debug);
        assert!(LogLevel::Debug > LogLevel::Trace);
    }

    #[test]
    fn test_log_filtering() {
        let diag = Diagnostics::new();
        diag.set_level(LogLevel::Warn);
        diag.trace("test", "mensagem trace");
        diag.debug("test", "mensagem debug");
        diag.info("test", "mensagem info");
        diag.warn("test", "mensagem warn");
        diag.error("test", "mensagem error");

        let logs = diag.logs();
        assert_eq!(logs.len(), 2); // apenas warn e error
        assert_eq!(logs[0].level, LogLevel::Warn);
        assert_eq!(logs[1].level, LogLevel::Error);
    }

    #[test]
    fn test_counters() {
        let diag = Diagnostics::new();
        diag.inc("eventos_recebidos");
        diag.inc("eventos_recebidos");
        diag.inc("eventos_processados");
        assert_eq!(diag.get_counter("eventos_recebidos"), 2);
        assert_eq!(diag.get_counter("eventos_processados"), 1);
        assert_eq!(diag.get_counter("inexistente"), 0);
    }

    #[test]
    fn test_summary() {
        let diag = Diagnostics::new();
        diag.error("test", "erro 1");
        diag.error("test", "erro 2");
        diag.warn("test", "aviso");
        diag.info("test", "info");

        let summary = diag.summary();
        assert_eq!(summary.total_logs, 4);
        assert_eq!(summary.error_count, 2);
        assert_eq!(summary.warn_count, 1);
        assert_eq!(summary.info_count, 1);
    }

    #[test]
    fn test_log_to_string_line() {
        let entry = LogEntry::new(LogLevel::Error, "bridge", "falha na conexão")
            .with_details("pipe não encontrado");
        let line = entry.to_string_line();
        assert!(line.contains("ERROR"));
        assert!(line.contains("bridge"));
        assert!(line.contains("falha na conexão"));
        assert!(line.contains("pipe não encontrado"));
    }
}
