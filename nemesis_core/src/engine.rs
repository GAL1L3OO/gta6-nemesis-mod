use crate::model::{NemesisEvent, NpcRival, RegistroNpcResultado};

const MAX_EVENTOS_ENGINE: usize = 256;

struct Lcg {
    state: u64,
}

impl Lcg {
    fn new(seed: u64) -> Self {
        Lcg { state: seed }
    }
    fn next_u64(&mut self) -> u64 {
        self.state = self
            .state
            .wrapping_mul(6364136223846793005)
            .wrapping_add(1442695040888963407);
        self.state
    }
    fn range(&mut self, min: i32, max: i32) -> i32 {
        if min >= max {
            return min;
        }
        let span = (max - min) as u64;
        let val = self.next_u64() % span;
        min + val as i32
    }
}

pub struct NemesisEngine {
    rng: Lcg,
    npcs: Vec<NpcRival>,
    events: Vec<NemesisEvent>,
    time: u64,
    seed: u64,
    /// Quando verdadeiro, eventos que referenciam um NPC desconhecido
    /// farão auto-registro automático desse NPC.
    auto_registro: bool,
    /// Contador para gerar IDs únicos no auto-registro.
    proximo_id_auto: u64,
}

impl NemesisEngine {
    pub fn novo(seed: u64) -> Self {
        NemesisEngine {
            rng: Lcg::new(seed),
            npcs: Vec::new(),
            events: Vec::new(),
            time: 0,
            seed,
            auto_registro: false,
            proximo_id_auto: 1000,
        }
    }

    /// Restaura o estado completo a partir da persistência SEM reexecutar eventos
    /// (evitando inflação duplicada de scores e histórico a cada load).
    pub fn restaurar_estado(
        seed: u64,
        time: u64,
        rng_state: u64,
        npcs: Vec<NpcRival>,
        mut events: Vec<NemesisEvent>,
    ) -> Self {
        if events.len() > MAX_EVENTOS_ENGINE {
            let excesso = events.len() - MAX_EVENTOS_ENGINE;
            events.drain(0..excesso);
        }
        let max_id = npcs.iter().map(|n| n.id).max().unwrap_or(999);
        let mut engine = NemesisEngine::novo(seed);
        engine.time = time;
        engine.set_rng_state(rng_state);
        engine.npcs = npcs;
        engine.events = events;
        engine.proximo_id_auto = max_id.saturating_add(1).max(1000);
        engine
    }

    /// Habilita ou desabilita o auto-registro de NPCs desconhecidos.
    pub fn set_auto_registro(&mut self, habilitado: bool) {
        self.auto_registro = habilitado;
    }

    /// Retorna se o auto-registro está habilitado.
    pub fn auto_registro(&self) -> bool {
        self.auto_registro
    }

    /// Adiciona um NPC diretamente ao engine.
    pub fn adicionar_npc(&mut self, npc: NpcRival) {
        self.npcs.push(npc);
    }

    /// Busca um NPC pelo ID.
    pub fn obter_npc(&self, id: u64) -> Option<&NpcRival> {
        self.npcs.iter().find(|n| n.id == id)
    }

    /// Sincroniza metadados básicos (nome, facção, patente) ou cria o NPC caso ainda não exista.
    pub fn sincronizar_npc(&mut self, id: u64, nome: &str, faccao: &str, patente: &str) {
        if let Some(npc) = self.npcs.iter_mut().find(|n| n.id == id) {
            if !nome.is_empty() {
                npc.nome = nome.to_string();
            }
            if !faccao.is_empty() {
                npc.faccao = faccao.to_string();
            }
            if !patente.is_empty() {
                npc.patente = patente.to_string();
            }
            return;
        }
        let _ = self.registrar_npc(id, nome, faccao, patente, Some("ativo"), None, None);
    }

    /// Registra um NPC com tratamento de IDs duplicados.
    /// Retorna RegistroNpcResultado com sucesso, id, mensagem e flag de duplicado.
    pub fn registrar_npc(
        &mut self,
        id: u64,
        nome: &str,
        faccao: &str,
        patente: &str,
        status: Option<&str>,
        reputacao: Option<i32>,
        historico: Option<Vec<String>>,
    ) -> RegistroNpcResultado {
        if self.npcs.iter().any(|n| n.id == id) {
            return RegistroNpcResultado {
                sucesso: false,
                id,
                mensagem: format!("ID {} já cadastrado", id),
                duplicado: true,
            };
        }

        let mut npc = NpcRival::novo(id, nome, faccao, patente);

        if let Some(s) = status {
            npc.status = s.to_string();
        }

        if let Some(r) = reputacao {
            npc.respect_score = r.clamp(0, 100);
            npc.revenge_score = r.clamp(0, 100);
        }

        if let Some(h) = historico {
            npc.historico = h;
        }

        npc.adicionar_historico(&format!(
            "[{}] Origem: {} ({})",
            self.time, nome, faccao
        ));

        self.npcs.push(npc);

        RegistroNpcResultado {
            sucesso: true,
            id,
            mensagem: format!("NPC {} cadastrado com sucesso", nome),
            duplicado: false,
        }
    }

    /// Resolve um ID de NPC ou cria placeholder se auto_registro estiver habilitado.
    pub fn resolver_ou_registrar_npc(
        &mut self,
        id_referenciado: u64,
        nome_sugerido: Option<&str>,
    ) -> Option<u64> {
        if self.npcs.iter().any(|n| n.id == id_referenciado) {
            return Some(id_referenciado);
        }

        if !self.auto_registro {
            return None;
        }

        let novo_id = self.proximo_id_auto;
        self.proximo_id_auto += 1;

        let nome = nome_sugerido
            .unwrap_or(&format!("NPC_{}", novo_id))
            .to_string();

        let mut npc = NpcRival::novo(novo_id, &nome, "desconhecida", "recruta");
        npc.status = "ativo".to_string();
        npc.adicionar_historico(&format!(
            "[{}] auto-registro: NPC criado a partir de referência id={}",
            self.time, id_referenciado
        ));

        self.npcs.push(npc);

        Some(novo_id)
    }

    pub fn npcs(&self) -> &[NpcRival] {
        &self.npcs
    }

    pub fn seed(&self) -> u64 {
        self.seed
    }

    pub fn time(&self) -> u64 {
        self.time
    }

    pub fn push_event(&mut self, tipo: &str, alvo_id: u64, detalhes: &str) {
        if !self.npcs.iter().any(|n| n.id == alvo_id) && self.auto_registro {
            self.resolver_ou_registrar_npc(alvo_id, None);
        }

        let ev = NemesisEvent {
            tipo: tipo.to_string(),
            alvo_id,
            detalhes: detalhes.to_string(),
            timestamp: self.time,
        };
        self.time += 1;
        self.events.push(ev);
        if self.events.len() > MAX_EVENTOS_ENGINE {
            let excesso = self.events.len() - MAX_EVENTOS_ENGINE;
            self.events.drain(0..excesso);
        }

        if let Some(npc) = self.npcs.iter_mut().find(|n| n.id == alvo_id) {
            match tipo {
                "reputacao_positiva" | "amenizado" => {
                    npc.respect_score = (npc.respect_score + 8).clamp(0, 100);
                    npc.revenge_score = (npc.revenge_score - 12).clamp(0, 100);
                }
                "poupado" => {
                    npc.respect_score = (npc.respect_score + 18).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 20).clamp(0, 100);
                    npc.revenge_score = (npc.revenge_score - 18).clamp(0, 100);
                    npc.adicionar_traco_unico("divida_de_honra");
                    npc.ultima_causa = "poupado".to_string();
                }
                "humilhado" => {
                    npc.revenge_score = (npc.revenge_score + 35).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 10).clamp(0, 100);
                    npc.adicionar_traco_unico("humilhado");
                    npc.status = "vingativo".to_string();
                    npc.ultima_causa = "humilhado".to_string();
                }
                "medo" | "fuga" => {
                    npc.fear_score = (npc.fear_score + 12).clamp(0, 100);
                    npc.revenge_score = (npc.revenge_score + 8).clamp(0, 100);
                    npc.adicionar_traco_unico("oportunista");
                    npc.ultima_causa = "fuga".to_string();
                }
                "rancor" => {
                    npc.revenge_score = (npc.revenge_score + 10).clamp(0, 100);
                }
                "matou_jogador" => {
                    npc.revenge_score = (npc.revenge_score + 20).clamp(0, 100);
                    npc.respect_score = (npc.respect_score + 15).clamp(0, 100);
                    npc.fear_score = (npc.fear_score - 15).clamp(0, 100);
                    npc.adicionar_traco_unico("matador_implacavel");
                    npc.status = "vingativo".to_string();
                    npc.ultima_causa = "vitoria_sobre_jogador".to_string();
                }
                "nocaute" | "dano_melee" => {
                    npc.revenge_score = (npc.revenge_score + 14).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 6).clamp(0, 100);
                    npc.adicionar_cicatriz_unica("hematomas de briga");
                    npc.adicionar_traco_unico("anti_melee");
                    npc.status = "ferido".to_string();
                    npc.ultima_causa = "nocaute".to_string();
                }
                "atropelado" | "dano_veiculo" => {
                    npc.revenge_score = (npc.revenge_score + 18).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 8).clamp(0, 100);
                    npc.adicionar_cicatriz_unica("sequela de atropelamento");
                    npc.adicionar_traco_unico("cacador_motorizado");
                    npc.status = "ferido".to_string();
                    npc.ultima_causa = "veiculo".to_string();
                }
                "dano_grave" | "dano_tiro" => {
                    npc.revenge_score = (npc.revenge_score + 12).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 5).clamp(0, 100);
                    npc.adicionar_cicatriz_unica("ferida grave");
                    npc.adicionar_traco_unico("veterano_cobertura");
                    npc.status = "ferido".to_string();
                    npc.ultima_causa = "tiroteio".to_string();
                }
                "executado" | "morto" => {
                    npc.status = "morto".to_string();
                    npc.ultima_causa = "executado".to_string();
                }
                _ => {}
            }
            npc.adicionar_historico(&format!("[{}] {}: {}", self.time, tipo, detalhes));
        }
    }

    pub fn proximo_encontro(&mut self) -> Option<u64> {
        let vivos: Vec<(usize, &NpcRival)> = self
            .npcs
            .iter()
            .enumerate()
            .filter(|(_, npc)| npc.status != "morto")
            .collect();

        if vivos.is_empty() {
            return None;
        }

        let mut melhor_idx = 0;
        let mut melhor_chave = vivos[0].1.revenge_score * 1000 + vivos[0].1.fear_score;

        for (i, npc) in vivos.iter().enumerate().skip(1) {
            let chave = npc.1.revenge_score * 1000 + npc.1.fear_score;
            if chave > melhor_chave {
                melhor_chave = chave;
                melhor_idx = i;
            } else if chave == melhor_chave {
                let sorteio = self.rng.range(0, 2);
                if sorteio == 1 {
                    melhor_chave = chave;
                    melhor_idx = i;
                }
            }
        }

        Some(vivos[melhor_idx].1.id)
    }

    pub fn promover(&mut self, npc_id: u64, nova_patente: &str) -> bool {
        if let Some(npc) = self.npcs.iter_mut().find(|n| n.id == npc_id) {
            npc.patente = nova_patente.to_string();
            npc.respect_score = (npc.respect_score + 10).clamp(0, 100);
            npc.adicionar_historico(&format!("promovido para {}", nova_patente));
            true
        } else {
            false
        }
    }

    pub fn adicionar_cicatriz(&mut self, npc_id: u64, descricao: &str) -> bool {
        if let Some(npc) = self.npcs.iter_mut().find(|n| n.id == npc_id) {
            let ja_tinha = npc.cicatrizes.iter().any(|c| c == descricao);
            if !ja_tinha {
                npc.adicionar_cicatriz_unica(descricao);
                npc.revenge_score = (npc.revenge_score + 5).clamp(0, 100);
                npc.adicionar_historico(&format!("cicatriz: {}", descricao));
            }
            true
        } else {
            false
        }
    }

    pub fn evoluir_reputacao(&mut self) {
        for npc in self.npcs.iter_mut() {
            if npc.status == "morto" {
                continue;
            }
            npc.revenge_score = npc.revenge_score.saturating_sub(4).clamp(0, 100);
            npc.fear_score = npc.fear_score.saturating_sub(3).clamp(0, 100);
            if npc.revenge_score > 70 {
                npc.status = "vingativo".to_string();
            } else if npc.fear_score > 70 {
                npc.status = "medroso".to_string();
            } else {
                npc.status = "ativo".to_string();
            }
        }
    }

    pub fn eventos(&self) -> &[NemesisEvent] {
        &self.events
    }

    pub fn set_rng_state(&mut self, state: u64) {
        self.rng.state = state;
    }

    pub fn rng_state(&self) -> u64 {
        self.rng.state
    }

    pub fn npcs_json(&self) -> Vec<crate::model::NpcRival> {
        self.npcs.clone()
    }
}
