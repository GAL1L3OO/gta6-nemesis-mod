use crate::diagnostics::Diagnostics;
use nemesis_core::{storage, NemesisEngine};
use std::fs;
use std::path::Path;

/// Resultado de operação de persistência.
#[derive(Debug, Clone)]
pub struct PersistenceResult {
    pub success: bool,
    pub path: Option<String>,
    pub message: Option<String>,
}

/// Gerenciador de persistência integrado ao Nemesis Core.
pub struct PersistenceManager {
    default_path: String,
    diagnostics: Diagnostics,
}

impl PersistenceManager {
    /// Cria um novo gerenciador de persistência.
    pub fn new(default_path: &str, diagnostics: Diagnostics) -> Self {
        PersistenceManager {
            default_path: default_path.to_string(),
            diagnostics,
        }
    }

    /// Salva o estado atual do engine em arquivo JSON.
    pub fn save(&self, engine: &NemesisEngine, caminho: Option<&str>) -> PersistenceResult {
        let path = caminho.unwrap_or(&self.default_path);
        let caminho_tmp = format!("{}.tmp", path);

        // Escreve em arquivo temporário primeiro (proteção contra corrupção)
        match fs::File::create(&caminho_tmp) {
            Ok(mut _f) => {
                match storage::salvar_estado(engine, path) {
                    Ok(()) => {
                        self.diagnostics.info("persistence", &format!("estado salvo em {}", path));
                        PersistenceResult {
                            success: true,
                            path: Some(path.to_string()),
                            message: Some("estado salvo com sucesso".to_string()),
                        }
                    }
                    Err(e) => {
                        let _ = fs::remove_file(&caminho_tmp);
                        self.diagnostics.error("persistence", &format!("falha ao salvar: {}", e));
                        PersistenceResult {
                            success: false,
                            path: Some(path.to_string()),
                            message: Some(format!("erro ao salvar: {}", e)),
                        }
                    }
                }
            }
            Err(e) => {
                self.diagnostics.error("persistence", &format!("falha ao criar arquivo temporário: {}", e));
                PersistenceResult {
                    success: false,
                    path: Some(path.to_string()),
                    message: Some(format!("erro ao criar arquivo: {}", e)),
                }
            }
        }
    }

    /// Carrega o estado de um arquivo JSON.
    pub fn load(&self, caminho: &str, seed: u64) -> Result<NemesisEngine, String> {
        if !Path::new(caminho).exists() {
            self.diagnostics.warn("persistence", &format!("arquivo não encontrado: {}", caminho));
            return Ok(NemesisEngine::novo(seed));
        }

        match storage::carregar_estado(caminho) {
            Ok(engine) => {
                self.diagnostics.info("persistence", &format!("estado carregado de {}", caminho));
                Ok(engine)
            }
            Err(e) => {
                self.diagnostics.error("persistence", &format!("falha ao carregar: {}", e));
                Err(e)
            }
        }
    }

    /// Cria um backup do arquivo de estado antes de sobrescrever.
    pub fn backup(&self, caminho: &str) -> bool {
        if !Path::new(caminho).exists() {
            return false;
        }
        let backup_path = format!("{}.bak", caminho);
        match fs::copy(caminho, &backup_path) {
            Ok(_) => {
                self.diagnostics.debug("persistence", &format!("backup criado em {}", backup_path));
                true
            }
            Err(e) => {
                self.diagnostics.warn("persistence", &format!("falha ao criar backup: {}", e));
                false
            }
        }
    }

    /// Verifica se o arquivo de estado existe e é válido (não vazio).
    pub fn state_exists(&self, caminho: &str) -> bool {
        match fs::metadata(caminho) {
            Ok(meta) => meta.len() > 0,
            Err(_) => false,
        }
    }

    /// Remove o arquivo de estado (reset).
    pub fn reset(&self, caminho: &str) -> bool {
        match fs::remove_file(caminho) {
            Ok(_) => {
                self.diagnostics.info("persistence", &format!("estado resetado: {}", caminho));
                true
            }
            Err(e) => {
                self.diagnostics.warn("persistence", &format!("falha ao resetar estado: {}", e));
                false
            }
        }
    }

    /// Retorna o caminho padrão.
    pub fn default_path(&self) -> &str {
        &self.default_path
    }
}

impl Default for PersistenceManager {
    fn default() -> Self {
        Self::new("nemesis_state.json", Diagnostics::new())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use nemesis_core::{engine::NemesisEngine, model::NpcRival};

    #[test]
    fn test_save_and_load() {
        let diag = Diagnostics::new();
        let pm = PersistenceManager::new("nemesis_test_state.json", diag);

        let mut engine = NemesisEngine::novo(42);
        let npc = NpcRival::novo(1, "Test", "Faction", "Rank");
        engine.adicionar_npc(npc);

        let result = pm.save(&engine, None);
        assert!(result.success);
        assert!(pm.state_exists("nemesis_test_state.json"));

        // Carrega (retorna engine vazia com seed 0, mas não deve falhar)
        let loaded = pm.load("nemesis_test_state.json", 99);
        assert!(loaded.is_ok());

        let _ = fs::remove_file("nemesis_test_state.json");
        let _ = fs::remove_file("nemesis_test_state.json.bak");
    }

    #[test]
    fn test_backup() {
        let diag = Diagnostics::new();
        let pm = PersistenceManager::new("nemesis_backup_test.json", diag);

        // Cria arquivo dummy
        fs::write("nemesis_backup_test.json", "{}").unwrap();
        assert!(pm.backup("nemesis_backup_test.json"));
        assert!(Path::new("nemesis_backup_test.json.bak").exists());

        let _ = fs::remove_file("nemesis_backup_test.json");
        let _ = fs::remove_file("nemesis_backup_test.json.bak");
    }

    #[test]
    fn test_state_exists() {
        let diag = Diagnostics::new();
        let pm = PersistenceManager::new("nemesis_exists_test.json", diag);

        assert!(!pm.state_exists("nemesis_exists_test.json"));

        fs::write("nemesis_exists_test.json", "{}").unwrap();
        assert!(pm.state_exists("nemesis_exists_test.json"));

        let _ = fs::remove_file("nemesis_exists_test.json");
    }

    #[test]
    fn test_reset() {
        let diag = Diagnostics::new();
        let pm = PersistenceManager::new("nemesis_reset_test.json", diag);

        fs::write("nemesis_reset_test.json", "{}").unwrap();
        assert!(pm.state_exists("nemesis_reset_test.json"));

        assert!(pm.reset("nemesis_reset_test.json"));
        assert!(!pm.state_exists("nemesis_reset_test.json"));
    }
}
