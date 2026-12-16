use crate::model::{NpcRival, NemesisEvent, RegistroNpcResultado};

struct Lcg {
    state: u64,
}

impl Lcg {
    fn new(seed: u64) -> Self {
        Lcg { state: seed }
    }
    fn next_u64(&mut self) -> u64 {
        self.state = self.state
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
        // Verifica se o ID já existe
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
            "[{}] cadastro: NPC {} registrado na facção {}",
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

    /// Resolve um ID de NPC: se o NPC existe, retorna seu ID.
    /// Se não existe e auto_registro está habilitado, cria um NPC placeholder
    /// e retorna o novo ID.
    /// Se não existe e auto_registro está desabilitado, retorna None.
    pub fn resolver_ou_registrar_npc(
        &mut self,
        id_referenciado: u64,
        nome_sugerido: Option<&str>,
    ) -> Option<u64> {
        // Verifica se já existe
        if self.npcs.iter().any(|n| n.id == id_referenciado) {
            return Some(id_referenciado);
        }

        if !self.auto_registro {
            return None;
        }

        // Auto-registro: cria NPC placeholder com ID gerado automaticamente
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
        // Se o alvo não existe e auto_registro está habilitado, registra automaticamente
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

        if let Some(npc) = self.npcs.iter_mut().find(|n| n.id == alvo_id) {
            match tipo {
                "reputacao_positiva" => npc.respect_score = (npc.respect_score + 5).clamp(0, 100),
                "medo" => npc.fear_score = (npc.fear_score + 5).clamp(0, 100),
                "rancor" => npc.revenge_score = (npc.revenge_score + 10).clamp(0, 100),
                "dano_grave" => {
                    npc.revenge_score = (npc.revenge_score + 5).clamp(0, 100);
                    npc.fear_score = (npc.fear_score + 3).clamp(0, 100);
                    if !npc.cicatrizes.contains(&"ferida grave".to_string()) {
                        npc.cicatrizes.push("ferida grave".to_string());
                    }
                    npc.status = "ferido".to_string();
                }
                _ => {}
            }
            npc.adicionar_historico(&format!(
                "[{}] {}: {}",
                self.time, tipo, detalhes
            ));
        }
    }

    pub fn proximo_encontro(&mut self) -> Option<u64> {
        // Filtra apenas NPCs vivos (status != "morto")
        let vivos: Vec<(usize, &NpcRival)> = self
            .npcs
            .iter()
            .enumerate()
            .filter(|(_, npc)| npc.status != "morto")
            .collect();

        if vivos.is_empty() {
            return None;
        }

        // Encontra o NPC com a maior chave (revenge_score * 1000 + fear_score)
        let mut melhor_idx = 0;
        let mut melhor_chave = vivos[0].1.revenge_score * 1000 + vivos[0].1.fear_score;

        for (i, npc) in vivos.iter().enumerate().skip(1) {
            let chave = npc.1.revenge_score * 1000 + npc.1.fear_score;
            if chave > melhor_chave {
                melhor_chave = chave;
                melhor_idx = i;
            } else if chave == melhor_chave {
                // Desempate determinístico usando self.rng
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
            if !npc.cicatrizes.contains(&descricao.to_string()) {
                npc.cicatrizes.push(descricao.to_string());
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
            npc.revenge_score = npc.revenge_score.saturating_sub(1).clamp(0, 100);
            npc.fear_score = npc.fear_score.saturating_sub(1).clamp(0, 100);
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

    /// Define o estado do RNG (útil para carregamento de persistência).
    pub fn set_rng_state(&mut self, state: u64) {
        self.rng.state = state;
    }

    /// Retorna o estado atual do RNG (útil para persistência).
    pub fn rng_state(&self) -> u64 {
        self.rng.state
    }

    /// Retorna a lista de NPCs como JSON serializável.
    pub fn npcs_json(&self) -> Vec<crate::model::NpcRival> {
        self.npcs.clone()
    }
}
