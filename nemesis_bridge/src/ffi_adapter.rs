use crate::diagnostics::Diagnostics;
use nemesis_core::ffi;
use nemesis_core::model::RegistroNpcResultado;
use std::ffi::CString;
use std::sync::Mutex;

/// Wrapper seguro sobre o ponteiro opaco do Nemesis Core.
/// Garante que o engine seja liberado quando o wrapper for descartado.
pub struct EngineHandle {
    ptr: *mut std::ffi::c_void,
    owned: bool,
}

impl EngineHandle {
    /// Cria um novo handle a partir de um ponteiro existente (não-owning).
    pub fn from_raw(ptr: *mut std::ffi::c_void) -> Self {
        EngineHandle { ptr, owned: false }
    }

    /// Cria um novo engine e retorna um handle owning.
    pub fn new(seed: u64) -> Option<Self> {
        let ptr = ffi::nemesis_init(seed);
        if ptr.is_null() {
            None
        } else {
            Some(EngineHandle { ptr, owned: true })
        }
    }

    /// Retorna o ponteiro bruto.
    pub fn as_ptr(&self) -> *mut std::ffi::c_void {
        self.ptr
    }

    /// Verifica se o ponteiro é válido (não nulo).
    pub fn is_valid(&self) -> bool {
        !self.ptr.is_null()
    }
}

impl Drop for EngineHandle {
    fn drop(&mut self) {
        if self.owned && !self.ptr.is_null() {
            ffi::nemesis_shutdown(self.ptr);
        }
    }
}

/// Erros do adaptador FFI.
#[derive(Debug, Clone, PartialEq)]
pub enum FfiError {
    NullPointer,
    NullJson,
    StringConversion,
    EngineNotInitialized,
    SaveFailed(String),
    LoadFailed(String),
    RegisterFailed(String),
}

impl std::fmt::Display for FfiError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            FfiError::NullPointer => write!(f, "ponteiro nulo"),
            FfiError::NullJson => write!(f, "json nulo"),
            FfiError::StringConversion => write!(f, "erro de conversão de string"),
            FfiError::EngineNotInitialized => write!(f, "engine não inicializado"),
            FfiError::SaveFailed(msg) => write!(f, "falha ao salvar: {}", msg),
            FfiError::LoadFailed(msg) => write!(f, "falha ao carregar: {}", msg),
            FfiError::RegisterFailed(msg) => write!(f, "falha ao registrar NPC: {}", msg),
        }
    }
}

/// Adaptador seguro para a API FFI do Nemesis Core.
pub struct FfiAdapter {
    engine: Mutex<Option<EngineHandle>>,
    diagnostics: Diagnostics,
}

impl FfiAdapter {
    /// Cria um novo adaptador sem engine inicializado.
    pub fn new(diagnostics: Diagnostics) -> Self {
        FfiAdapter {
            engine: Mutex::new(None),
            diagnostics,
        }
    }

    /// Inicializa o engine Nemesis Core com uma seed.
    pub fn init(&self, seed: u64) -> Result<(), FfiError> {
        let mut eng = self.engine.lock().unwrap();
        if eng.is_some() {
            self.diagnostics.warn("ffi", "engine já inicializado, reiniciando");
            eng.take();
        }
        let handle = EngineHandle::new(seed).ok_or(FfiError::EngineNotInitialized)?;
        *eng = Some(handle);
        self.diagnostics.info("ffi", &format!("engine inicializado com seed={}", seed));
        Ok(())
    }

    /// Verifica se o engine está inicializado.
    pub fn is_initialized(&self) -> bool {
        self.engine.lock().unwrap().is_some()
    }

    /// Envia um evento JSON para o engine via FFI.
    /// O JSON deve estar em formato UTF-8.
    pub fn push_event_json(&self, json: &str) -> Result<String, FfiError> {
        let eng = self.engine.lock().unwrap();
        let handle = eng.as_ref().ok_or(FfiError::EngineNotInitialized)?;

        if !handle.is_valid() {
            return Err(FfiError::NullPointer);
        }

        let c_json = CString::new(json).map_err(|_| FfiError::StringConversion)?;
        let result_ptr = ffi::nemesis_push_event_json(handle.as_ptr(), c_json.as_ptr());

        if result_ptr.is_null() {
            return Err(FfiError::NullPointer);
        }

        let result_str = unsafe {
            let c_str = std::ffi::CStr::from_ptr(result_ptr);
            let s = c_str.to_string_lossy().into_owned();
            ffi::nemesis_free_string(result_ptr);
            s
        };

        self.diagnostics.debug("ffi", &format!("push_event_json: {}", result_str));
        Ok(result_str)
    }

    /// Registra um NPC no engine via FFI.
    /// O JSON deve conter: id, nome, faccao, patente, e opcionalmente status, reputacao, historico.
    pub fn register_npc(&self, json: &str) -> Result<RegistroNpcResultado, FfiError> {
        let eng = self.engine.lock().unwrap();
        let handle = eng.as_ref().ok_or(FfiError::EngineNotInitialized)?;

        if !handle.is_valid() {
            return Err(FfiError::NullPointer);
        }

        let c_json = CString::new(json).map_err(|_| FfiError::StringConversion)?;
        let result_ptr = ffi::nemesis_register_npc(handle.as_ptr(), c_json.as_ptr());

        if result_ptr.is_null() {
            return Err(FfiError::NullPointer);
        }

        let result_str = unsafe {
            let c_str = std::ffi::CStr::from_ptr(result_ptr);
            let s = c_str.to_string_lossy().into_owned();
            ffi::nemesis_free_string(result_ptr);
            s
        };

        let resultado: RegistroNpcResultado = serde_json::from_str(&result_str)
            .map_err(|e| FfiError::RegisterFailed(e.to_string()))?;

        self.diagnostics.debug(
            "ffi",
            &format!("register_npc: {:?}", resultado),
        );
        Ok(resultado)
    }

    /// Solicita o próximo encontro ao engine.
    pub fn next_encounter(&self) -> Result<String, FfiError> {
        let eng = self.engine.lock().unwrap();
        let handle = eng.as_ref().ok_or(FfiError::EngineNotInitialized)?;

        if !handle.is_valid() {
            return Err(FfiError::NullPointer);
        }

        let result_ptr = ffi::nemesis_next_encounter_json(handle.as_ptr());

        if result_ptr.is_null() {
            return Err(FfiError::NullPointer);
        }

        let result_str = unsafe {
            let c_str = std::ffi::CStr::from_ptr(result_ptr);
            let s = c_str.to_string_lossy().into_owned();
            ffi::nemesis_free_string(result_ptr);
            s
        };

        self.diagnostics.debug("ffi", &format!("next_encounter: {}", result_str));
        Ok(result_str)
    }

    /// Salva o estado do engine em um arquivo.
    pub fn save(&self, caminho: &str) -> Result<String, FfiError> {
        let eng = self.engine.lock().unwrap();
        let handle = eng.as_ref().ok_or(FfiError::EngineNotInitialized)?;

        if !handle.is_valid() {
            return Err(FfiError::NullPointer);
        }

        let c_path = CString::new(caminho).map_err(|_| FfiError::StringConversion)?;
        let result_ptr = ffi::nemesis_save(handle.as_ptr(), c_path.as_ptr());

        if result_ptr.is_null() {
            return Err(FfiError::NullPointer);
        }

        let result_str = unsafe {
            let c_str = std::ffi::CStr::from_ptr(result_ptr);
            let s = c_str.to_string_lossy().into_owned();
            ffi::nemesis_free_string(result_ptr);
            s
        };

        self.diagnostics.info("ffi", &format!("save: {}", result_str));
        Ok(result_str)
    }

    /// Carrega o estado de um arquivo JSON no engine existente.
    pub fn load(&self, caminho: &str) -> Result<String, FfiError> {
        let eng = self.engine.lock().unwrap();
        let handle = eng.as_ref().ok_or(FfiError::EngineNotInitialized)?;

        if !handle.is_valid() {
            return Err(FfiError::NullPointer);
        }

        let c_path = CString::new(caminho).map_err(|_| FfiError::StringConversion)?;
        let result_ptr = ffi::nemesis_load(handle.as_ptr(), c_path.as_ptr());

        if result_ptr.is_null() {
            return Err(FfiError::NullPointer);
        }

        let result_str = unsafe {
            let c_str = std::ffi::CStr::from_ptr(result_ptr);
            let s = c_str.to_string_lossy().into_owned();
            ffi::nemesis_free_string(result_ptr);
            s
        };

        self.diagnostics.info("ffi", &format!("load: {}", result_str));
        Ok(result_str)
    }

    /// Habilita ou desabilita o auto-registro de NPCs desconhecidos.
    pub fn set_auto_registro(&self, habilitado: bool) -> Result<(), FfiError> {
        // O auto-registro é configurado diretamente no engine via FFI.
        // Como não há uma função FFI dedicada para isso, usamos um trabalho alternativo:
        // não há exposição direta, mas o método está disponível no engine Rust.
        // Para v0.3, deixamos como placeholder - o usuário pode configurar via FFI direto
        // ou podemos adicionar uma função FSI no futuro.
        let _ = habilitado;
        Ok(())
    }

    /// Desliga o engine e libera o handle.
    pub fn shutdown(&self) -> Result<(), FfiError> {
        let mut eng = self.engine.lock().unwrap();
        if eng.is_some() {
            eng.take(); // Drop chama nemesis_shutdown via Drop de EngineHandle
            self.diagnostics.info("ffi", "engine desligado");
        }
        Ok(())
    }
}

impl Default for FfiAdapter {
    fn default() -> Self {
        Self::new(Diagnostics::new())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_ffi_adapter_init_and_shutdown() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);

        assert!(!adapter.is_initialized());
        adapter.init(42).unwrap();
        assert!(adapter.is_initialized());
        adapter.shutdown().unwrap();
        assert!(!adapter.is_initialized());
    }

    #[test]
    fn test_ffi_adapter_push_event() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(7).unwrap();

        let json = r#"{"tipo":"rancor","alvo_id":1,"detalhes":"teste"}"#;
        let result = adapter.push_event_json(json);
        assert!(result.is_ok());
        let resp = result.unwrap();
        assert!(resp.contains("status") || resp.contains("erro"));

        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_register_npc() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(7).unwrap();

        let json = r#"{"id":1,"nome":"Villain","faccao":"Cartel","patente":"Sicario","status":"ativo","reputacao":50,"historico":["entrada"]}"#;
        let result = adapter.register_npc(json);
        assert!(result.is_ok());
        let reg = result.unwrap();
        assert!(reg.sucesso);
        assert!(!reg.duplicado);
        assert_eq!(reg.id, 1);

        // Tenta registrar novamente com mesmo ID (deve falhar - duplicado)
        let result2 = adapter.register_npc(json);
        assert!(result2.is_ok());
        let reg2 = result2.unwrap();
        assert!(!reg2.sucesso);
        assert!(reg2.duplicado);

        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_register_npc_invalid_json() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(7).unwrap();

        let result = adapter.register_npc("json invalido");
        assert!(result.is_err());

        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_next_encounter() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(99).unwrap();

        let result = adapter.next_encounter();
        assert!(result.is_ok());
        let resp = result.unwrap();
        assert!(resp.contains("proximo_encontro_id"));

        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_save() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(55).unwrap();

        let result = adapter.save("nemesis_ffi_test.json");
        assert!(result.is_ok());

        let _ = std::fs::remove_file("nemesis_ffi_test.json");
        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_load() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);
        adapter.init(55).unwrap();

        // Primeiro salva, depois carrega
        let _ = adapter.save("nemesis_ffi_load_test.json");
        let result = adapter.load("nemesis_ffi_load_test.json");
        assert!(result.is_ok());

        let _ = std::fs::remove_file("nemesis_ffi_load_test.json");
        adapter.shutdown().unwrap();
    }

    #[test]
    fn test_ffi_adapter_not_initialized() {
        let diag = Diagnostics::new();
        let adapter = FfiAdapter::new(diag);

        let result = adapter.push_event_json("{}");
        assert!(result.is_err());
        assert!(matches!(result.unwrap_err(), FfiError::EngineNotInitialized));
    }

    #[test]
    fn test_engine_handle_drop() {
        let handle = EngineHandle::new(123).unwrap();
        assert!(handle.is_valid());
        drop(handle);
        // Após drop, o ponteiro não deve ser usado (segurança garantida por Drop)
    }

    #[test]
    fn test_ffi_error_display() {
        let err = FfiError::NullPointer;
        assert_eq!(err.to_string(), "ponteiro nulo");

        let err = FfiError::SaveFailed("disco cheio".to_string());
        assert!(err.to_string().contains("disco cheio"));

        let err = FfiError::LoadFailed("arquivo não encontrado".to_string());
        assert!(err.to_string().contains("arquivo não encontrado"));

        let err = FfiError::RegisterFailed("id duplicado".to_string());
        assert!(err.to_string().contains("id duplicado"));
    }
}
