#ifndef ZYTRA_JSON_H
#define ZYTRA_JSON_H

#include <stdbool.h>
#include <stddef.h>

#define JSMN_HEADER
#include "jsmn.h"
#undef JSMN_HEADER

typedef struct {
  char *texto;
  jsmntok_t *tokens;
  int cantidad_tokens;
} zytra_json_documento;

bool zytra_json_parse(const char *texto, zytra_json_documento *documento);
void zytra_json_liberar(zytra_json_documento *documento);

const jsmntok_t *zytra_json_raiz(const zytra_json_documento *documento);
size_t zytra_json_token_longitud(const jsmntok_t *token);
bool zytra_json_token_eq(const zytra_json_documento *documento,
                         const jsmntok_t *token, const char *texto);
int zytra_json_token_copiar(const zytra_json_documento *documento,
                            const jsmntok_t *token, char *salida,
                            size_t tamano_salida);
char *zytra_json_token_dup(const zytra_json_documento *documento,
                           const jsmntok_t *token);

const jsmntok_t *zytra_json_object_get(const zytra_json_documento *documento,
                                       const jsmntok_t *objeto,
                                       const char *clave);
const jsmntok_t *zytra_json_array_get(const zytra_json_documento *documento,
                                      const jsmntok_t *arreglo, int indice);

bool zytra_json_string(const zytra_json_documento *documento,
                       const jsmntok_t *token, char *salida,
                       size_t tamano_salida);
char *zytra_json_string_dup(const zytra_json_documento *documento,
                            const jsmntok_t *token);
bool zytra_json_number(const zytra_json_documento *documento,
                       const jsmntok_t *token, double *salida);
bool zytra_json_bool(const zytra_json_documento *documento,
                     const jsmntok_t *token, bool *salida);
bool zytra_json_is_null(const zytra_json_documento *documento,
                        const jsmntok_t *token);

#endif
