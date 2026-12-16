use crate::protocol::{EventPayload, EventType};
use std::collections::VecDeque;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;

/// Estatísticas da fila de eventos.
#[derive(Debug, Clone, Default)]
pub struct QueueStats {
    pub enqueued: u64,
    pub processed: u64,
    pub rejected: u64,
    pub duplicates: u64,
    pub current_size: usize,
}

/// Evento na fila com identificador de deduplicação.
#[derive(Debug, Clone)]
pub struct QueuedEvent {
    pub id: u64,
    pub request_id: String,
    pub event_type: EventType,
    pub payload: EventPayload,
    pub timestamp: u64,
}

/// Fila de eventos com controle de duplicação e backpressure.
pub struct EventQueue {
    max_size: usize,
    queue: Mutex<VecDeque<QueuedEvent>>,
    stats: Mutex<QueueStats>,
    next_id: AtomicU64,
    recent_ids: Mutex<Vec<u64>>,
    max_recent_ids: usize,
}

impl EventQueue {
    /// Cria uma nova fila com limite configurável.
    pub fn new(max_size: usize) -> Self {
        EventQueue {
            max_size,
            queue: Mutex::new(VecDeque::new()),
            stats: Mutex::new(QueueStats::default()),
            next_id: AtomicU64::new(1),
            recent_ids: Mutex::new(Vec::new()),
            max_recent_ids: 1000,
        }
    }

    /// Insere um evento na fila. Retorna erro se a fila estiver cheia ou for duplicado.
    pub fn enqueue(
        &self,
        request_id: &str,
        event_type: EventType,
        payload: EventPayload,
        timestamp: u64,
    ) -> Result<u64, String> {
        let id = self.next_id.fetch_add(1, Ordering::SeqCst);

        // Verifica duplicação por request_id (hash simples)
        let request_hash = Self::hash_request_id(request_id);
        {
            let mut recent = self.recent_ids.lock().unwrap();
            if recent.contains(&request_hash) {
                let mut stats = self.stats.lock().unwrap();
                stats.duplicates += 1;
                stats.rejected += 1;
                return Err(format!("evento duplicado: request_id={}", request_id));
            }
            recent.push(request_hash);
            if recent.len() > self.max_recent_ids {
                recent.remove(0);
            }
        }

        // Verifica limite da fila
        {
            let q = self.queue.lock().unwrap();
            if q.len() >= self.max_size {
                let mut stats = self.stats.lock().unwrap();
                stats.rejected += 1;
                return Err("fila de eventos cheia".to_string());
            }
            drop(q);
        }

        let event = QueuedEvent {
            id,
            request_id: request_id.to_string(),
            event_type,
            payload,
            timestamp,
        };

        {
            let mut q = self.queue.lock().unwrap();
            q.push_back(event);
            let mut stats = self.stats.lock().unwrap();
            stats.enqueued += 1;
            stats.current_size = q.len();
        }

        Ok(id)
    }

    /// Remove e retorna o próximo evento da fila.
    pub fn dequeue(&self) -> Option<QueuedEvent> {
        let event = self.queue.lock().unwrap().pop_front();
        if event.is_some() {
            let mut stats = self.stats.lock().unwrap();
            stats.current_size = self.queue.lock().unwrap().len();
        }
        event
    }

    /// Marca um evento como processado.
    pub fn mark_processed(&self) {
        let mut stats = self.stats.lock().unwrap();
        stats.processed += 1;
    }

    /// Marca um evento como rejeitado.
    pub fn mark_rejected(&self) {
        let mut stats = self.stats.lock().unwrap();
        stats.rejected += 1;
    }

    /// Retorna estatísticas da fila.
    pub fn stats(&self) -> QueueStats {
        self.stats.lock().unwrap().clone()
    }

    /// Retorna o tamanho atual da fila.
    pub fn len(&self) -> usize {
        self.queue.lock().unwrap().len()
    }

    /// Verifica se a fila está vazia.
    pub fn is_empty(&self) -> bool {
        self.queue.lock().unwrap().is_empty()
    }

    /// Limpa a fila (para testes/reinicialização).
    pub fn clear(&self) {
        self.queue.lock().unwrap().clear();
        let mut stats = self.stats.lock().unwrap();
        stats.current_size = 0;
    }

    fn hash_request_id(request_id: &str) -> u64 {
        use std::collections::hash_map::DefaultHasher;
        use std::hash::{Hash, Hasher};
        let mut hasher = DefaultHasher::new();
        request_id.hash(&mut hasher);
        hasher.finish()
    }
}

impl Default for EventQueue {
    fn default() -> Self {
        Self::new(10000)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::events::EventFactory;

    #[test]
    fn test_enqueue_dequeue() {
        let queue = EventQueue::new(10);
        let payload = EventFactory::player_combat("p1", "n1", 10, "gun", "test");
        let id = queue.enqueue("req1", EventType::PlayerCombat, payload, 1000).unwrap();
        assert_eq!(id, 1);
        assert_eq!(queue.len(), 1);

        let ev = queue.dequeue().unwrap();
        assert_eq!(ev.id, id);
        assert_eq!(ev.request_id, "req1");
        assert!(queue.is_empty());
    }

    #[test]
    fn test_duplicate_detection() {
        let queue = EventQueue::new(10);
        let payload = EventFactory::player_combat("p1", "n1", 10, "gun", "test");
        queue.enqueue("req_dup", EventType::PlayerCombat, payload.clone(), 1000).unwrap();
        let result = queue.enqueue("req_dup", EventType::PlayerCombat, payload, 1000);
        assert!(result.is_err());
        let stats = queue.stats();
        assert_eq!(stats.duplicates, 1);
    }

    #[test]
    fn test_queue_full() {
        let queue = EventQueue::new(2);
        let payload = EventFactory::player_combat("p1", "n1", 10, "gun", "test");
        queue.enqueue("r1", EventType::PlayerCombat, payload.clone(), 1000).unwrap();
        queue.enqueue("r2", EventType::PlayerCombat, payload.clone(), 1000).unwrap();
        let result = queue.enqueue("r3", EventType::PlayerCombat, payload, 1000);
        assert!(result.is_err());
        let stats = queue.stats();
        assert_eq!(stats.rejected, 1);
    }
}
