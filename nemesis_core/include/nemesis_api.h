#ifndef NEMESIS_API_H
#define NEMESIS_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void NemesisEngine;

/* Inicializa o motor com seed determinística. Retorna handle opaco. */
NemesisEngine* nemesis_init(uint64_t seed);

/* Envia evento em formato JSON. Retorna JSON de resultado (deve ser liberado com nemesis_free_string). */
char* nemesis_push_event_json(NemesisEngine* engine, const char* json);

/* Registra um NPC no motor. Recebe JSON com id, nome, faccao, patente, status, reputacao, historico.
   Retorna JSON com sucesso, id, mensagem, duplicado. */
char* nemesis_register_npc(NemesisEngine* engine, const char* json);

/* Retorna próximo encontro em JSON. */
char* nemesis_next_encounter_json(NemesisEngine* engine);

/* Carrega estado de arquivo JSON no engine existente. Retorna JSON de estado ou erro. */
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
