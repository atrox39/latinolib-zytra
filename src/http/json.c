#include "jsmn.h"
#include "zytra/json.h"

#include <stdlib.h>
#include <string.h>

static void zytra_json_resetear(zytra_json_documento *documento) {
  if (documento == NULL) {
    return;
  }
  documento->texto = NULL;
  documento->tokens = NULL;
  documento->cantidad_tokens = 0;
}

static int zytra_json_indice_token(const zytra_json_documento *documento,
                                   const jsmntok_t *token) {
  ptrdiff_t indice;

  if (documento == NULL || token == NULL || documento->tokens == NULL) {
    return -1;
  }
  indice = token - documento->tokens;
  if (indice < 0 || indice >= documento->cantidad_tokens) {
    return -1;
  }
  return (int)indice;
}

static int zytra_json_span_token(const zytra_json_documento *documento,
                                 int indice) {
  int hijos;
  int cursor;
  int span = 1;

  if (documento == NULL || indice < 0 || indice >= documento->cantidad_tokens) {
    return 0;
  }
  hijos = documento->tokens[indice].size;
  cursor = indice + 1;
  while (hijos > 0 && cursor < documento->cantidad_tokens) {
    int child_span = zytra_json_span_token(documento, cursor);
    if (child_span <= 0) {
      return 0;
    }
    span += child_span;
    cursor += child_span;
    hijos--;
  }
  return span;
}

bool zytra_json_parse(const char *texto, zytra_json_documento *documento) {
  jsmn_parser parser;
  int cantidad_tokens;
  size_t longitud;
  char *copia;
  jsmntok_t *tokens;
  int resultado;

  if (texto == NULL || documento == NULL) {
    return false;
  }

  zytra_json_liberar(documento);

  longitud = strlen(texto);
  copia = (char *)malloc(longitud + 1);
  if (copia == NULL) {
    zytra_json_resetear(documento);
    return false;
  }
  memcpy(copia, texto, longitud + 1);

  jsmn_init(&parser);
  cantidad_tokens = jsmn_parse(&parser, copia, longitud, NULL, 0);
  if (cantidad_tokens <= 0) {
    free(copia);
    zytra_json_resetear(documento);
    return false;
  }

  tokens = (jsmntok_t *)calloc((size_t)cantidad_tokens, sizeof(jsmntok_t));
  if (tokens == NULL) {
    free(copia);
    zytra_json_resetear(documento);
    return false;
  }

  jsmn_init(&parser);
  resultado = jsmn_parse(&parser, copia, longitud, tokens,
                         (unsigned int)cantidad_tokens);
  if (resultado < 0) {
    free(tokens);
    free(copia);
    zytra_json_resetear(documento);
    return false;
  }

  documento->texto = copia;
  documento->tokens = tokens;
  documento->cantidad_tokens = resultado;
  return true;
}

void zytra_json_liberar(zytra_json_documento *documento) {
  if (documento == NULL) {
    return;
  }
  free(documento->texto);
  free(documento->tokens);
  zytra_json_resetear(documento);
}

const jsmntok_t *zytra_json_raiz(const zytra_json_documento *documento) {
  if (documento == NULL || documento->tokens == NULL ||
      documento->cantidad_tokens <= 0) {
    return NULL;
  }
  return &documento->tokens[0];
}

size_t zytra_json_token_longitud(const jsmntok_t *token) {
  if (token == NULL || token->start < 0 || token->end < token->start) {
    return 0;
  }
  return (size_t)(token->end - token->start);
}

bool zytra_json_token_eq(const zytra_json_documento *documento,
                         const jsmntok_t *token, const char *texto) {
  size_t longitud_token;
  size_t longitud_texto;

  if (documento == NULL || documento->texto == NULL || token == NULL ||
      texto == NULL) {
    return false;
  }
  longitud_token = zytra_json_token_longitud(token);
  longitud_texto = strlen(texto);
  if (longitud_token != longitud_texto) {
    return false;
  }
  return strncmp(documento->texto + token->start, texto, longitud_token) == 0;
}

int zytra_json_token_copiar(const zytra_json_documento *documento,
                            const jsmntok_t *token, char *salida,
                            size_t tamano_salida) {
  size_t longitud;

  if (documento == NULL || documento->texto == NULL || token == NULL ||
      salida == NULL || tamano_salida == 0) {
    return -1;
  }
  longitud = zytra_json_token_longitud(token);
  if (longitud >= tamano_salida) {
    return -1;
  }
  memcpy(salida, documento->texto + token->start, longitud);
  salida[longitud] = '\0';
  return (int)longitud;
}

char *zytra_json_token_dup(const zytra_json_documento *documento,
                           const jsmntok_t *token) {
  size_t longitud;
  char *salida;

  if (documento == NULL || documento->texto == NULL || token == NULL) {
    return NULL;
  }
  longitud = zytra_json_token_longitud(token);
  salida = (char *)malloc(longitud + 1);
  if (salida == NULL) {
    return NULL;
  }
  memcpy(salida, documento->texto + token->start, longitud);
  salida[longitud] = '\0';
  return salida;
}

const jsmntok_t *zytra_json_object_get(const zytra_json_documento *documento,
                                       const jsmntok_t *objeto,
                                       const char *clave) {
  int indice_objeto;
  int cursor;
  int consumidos = 0;

  if (documento == NULL || objeto == NULL || clave == NULL ||
      objeto->type != JSMN_OBJECT) {
    return NULL;
  }

  indice_objeto = zytra_json_indice_token(documento, objeto);
  if (indice_objeto < 0) {
    return NULL;
  }

  cursor = indice_objeto + 1;
  while (consumidos < objeto->size && cursor < documento->cantidad_tokens) {
    const jsmntok_t *token_clave = &documento->tokens[cursor];
    int span_valor;
    int indice_valor = cursor + 1;

    if (token_clave->type != JSMN_STRING || indice_valor >= documento->cantidad_tokens) {
      return NULL;
    }
    if (zytra_json_token_eq(documento, token_clave, clave)) {
      return &documento->tokens[indice_valor];
    }

    span_valor = zytra_json_span_token(documento, indice_valor);
    if (span_valor <= 0) {
      return NULL;
    }
    cursor = indice_valor + span_valor;
    consumidos += 2;
  }

  return NULL;
}

const jsmntok_t *zytra_json_array_get(const zytra_json_documento *documento,
                                      const jsmntok_t *arreglo, int indice) {
  int indice_arreglo;
  int cursor;
  int i;

  if (documento == NULL || arreglo == NULL || indice < 0 ||
      arreglo->type != JSMN_ARRAY) {
    return NULL;
  }

  indice_arreglo = zytra_json_indice_token(documento, arreglo);
  if (indice_arreglo < 0) {
    return NULL;
  }

  cursor = indice_arreglo + 1;
  for (i = 0; i < arreglo->size && cursor < documento->cantidad_tokens; i++) {
    int span = zytra_json_span_token(documento, cursor);
    if (i == indice) {
      return &documento->tokens[cursor];
    }
    if (span <= 0) {
      return NULL;
    }
    cursor += span;
  }

  return NULL;
}

bool zytra_json_string(const zytra_json_documento *documento,
                       const jsmntok_t *token, char *salida,
                       size_t tamano_salida) {
  if (token == NULL || token->type != JSMN_STRING) {
    return false;
  }
  return zytra_json_token_copiar(documento, token, salida, tamano_salida) >= 0;
}

char *zytra_json_string_dup(const zytra_json_documento *documento,
                            const jsmntok_t *token) {
  if (token == NULL || token->type != JSMN_STRING) {
    return NULL;
  }
  return zytra_json_token_dup(documento, token);
}

bool zytra_json_number(const zytra_json_documento *documento,
                       const jsmntok_t *token, double *salida) {
  char *texto;
  char *fin;
  double valor;

  if (documento == NULL || token == NULL || salida == NULL ||
      token->type != JSMN_PRIMITIVE) {
    return false;
  }

  texto = zytra_json_token_dup(documento, token);
  if (texto == NULL) {
    return false;
  }
  valor = strtod(texto, &fin);
  if (fin == texto || *fin != '\0') {
    free(texto);
    return false;
  }
  *salida = valor;
  free(texto);
  return true;
}

bool zytra_json_bool(const zytra_json_documento *documento,
                     const jsmntok_t *token, bool *salida) {
  if (documento == NULL || token == NULL || salida == NULL ||
      token->type != JSMN_PRIMITIVE) {
    return false;
  }
  if (zytra_json_token_eq(documento, token, "true")) {
    *salida = true;
    return true;
  }
  if (zytra_json_token_eq(documento, token, "false")) {
    *salida = false;
    return true;
  }
  return false;
}

bool zytra_json_is_null(const zytra_json_documento *documento,
                        const jsmntok_t *token) {
  if (documento == NULL || token == NULL || token->type != JSMN_PRIMITIVE) {
    return false;
  }
  return zytra_json_token_eq(documento, token, "null");
}
