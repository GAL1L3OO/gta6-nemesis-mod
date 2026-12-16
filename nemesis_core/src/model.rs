use serde::{Deserialize, Serialize};

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct NpcRival {
    pub id: u64,
    pub nome: String,
    pub faccao: String,
    pub patente: String,
    pub status: String,
    pub tracos: Vec<String>,
    pub cicatrizes: Vec<String>,
    pub revenge_score: i32,
    pub fear_score: i32,
    pub respect_score: i32,
    pub historico: Vec<String>,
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
        }
    }

    pub fn adicionar_historico(&mut self, entrada: &str) {
        self.historico.push(entrada.to_string());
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
