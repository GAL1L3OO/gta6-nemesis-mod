#ifndef NEMESIS_API_H
#define NEMESIS_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void NemesisEngine;

/* Inicializa o motor com seed determinística. Retorna handle opaco. */
NemesisEngine* nemesis_init(uint64_t seed);

/* Envia evento em formato JSON (suporta schema C++ {npc_id, kind, context, nome, faccao, patente}
   e schema Rust {alvo_id, tipo, detalhes}). Retorna JSON de resultado (liberar com nemesis_free_string). */
char* nemesis_push_event_json(NemesisEngine* engine, const char* json);

/* Registra ou atualiza um NPC no motor. Recebe JSON com id, nome, faccao, patente, status, reputacao, historico.
   Retorna JSON com sucesso, id, mensagem, duplicado. */
char* nemesis_register_npc(NemesisEngine* engine, const char* json);

/* Retorna o dossiê completo de um NPC específico em JSON (historico, tracos, cicatrizes, scores). */
char* nemesis_get_npc_json(NemesisEngine* engine, uint64_t npc_id);

/* Aplica decaimento temporal (Memory Decay) em rancor e medo dos NPCs registrados. */
char* nemesis_decay(NemesisEngine* engine);

/* Retorna próximo encontro recomendado em JSON. */
char* nemesis_next_encounter_json(NemesisEngine* engine);

/* Carrega estado de arquivo JSON no engine existente (sem duplicar histórico). */
char* nemesis_load(NemesisEngine* engine, const char* caminho);

/* Salva estado em caminho (JSON atômico). Retorna JSON de status/erro. */
char* nemesis_save(NemesisEngine* engine, const char* caminho);

/* Libera string alocada pelo Rust. */
void nemesis_free_string(char* s);

/* Encerra e libera o motor. */
void nemesis_shutdown(NemesisEngine* engine);

#ifdef __cplusplus
}
#endif

#endif /* NEMESIS_API_H */
