use serde::{Deserialize, Serialize};

const MAX_HISTORICO_NPC: usize = 16;

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct NpcRival {
    pub id: u64,
    pub nome: String,
    pub faccao: String,
    pub patente: String,
    pub status: String,
    #[serde(default)]
    pub tracos: Vec<String>,
    #[serde(default)]
    pub cicatrizes: Vec<String>,
    #[serde(default)]
    pub revenge_score: i32,
    #[serde(default)]
    pub fear_score: i32,
    #[serde(default)]
    pub respect_score: i32,
    #[serde(default)]
    pub historico: Vec<String>,
    #[serde(default)]
    pub ultima_causa: String,
}

impl NpcRival {
    pub fn novo(id: u64, nome: &str, faccao: &str, patente: &str) -> Self {
        NpcRival {
            id,
            nome: nome.to_string(),
            faccao: faccao.to_string(),
            patente: patente.to_string(),
            status: "ativo".to_string(),
            tracos: Vec::new(),
            cicatrizes: Vec::new(),
            revenge_score: 0,
            fear_score: 0,
            respect_score: 0,
            historico: Vec::new(),
            ultima_causa: String::new(),
        }
    }

    pub fn adicionar_historico(&mut self, entrada: &str) {
        self.historico.push(entrada.to_string());
        if self.historico.len() > MAX_HISTORICO_NPC {
            let excesso = self.historico.len() - MAX_HISTORICO_NPC;
            self.historico.drain(0..excesso);
        }
    }

    pub fn adicionar_traco_unico(&mut self, traco: &str) {
        if !self.tracos.iter().any(|t| t == traco) {
            self.tracos.push(traco.to_string());
        }
    }

    pub fn adicionar_cicatriz_unica(&mut self, cicatriz: &str) {
        if !self.cicatrizes.iter().any(|c| c == cicatriz) {
            self.cicatrizes.push(cicatriz.to_string());
        }
    }
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct NemesisEvent {
    pub tipo: String,
    pub alvo_id: u64,
    pub detalhes: String,
    pub timestamp: u64,
}

/// Resultado do cadastro de NPC via FFI.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RegistroNpcResultado {
    pub sucesso: bool,
    pub id: u64,
    pub mensagem: String,
    pub duplicado: bool,
}
