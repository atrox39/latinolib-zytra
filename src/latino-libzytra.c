#ifdef _WIN32
#define LATINO_BUILD_AS_DLL
#endif

#define LATINO_LIB

#include <stdlib.h>
#include <stdio.h>
#include <latino.h>
#include <latmv.h>
#include <stdbool.h>

#include "zytra/http.h"
#include "zytra/json.h"
#include "zytra/router.h"
#include "zytra/static.h"

#define NOMBRE_LIB "zytra"

typedef struct {
  lat_mv *mv;
  lat_objeto *callback;
} zytra_latino_handler;

typedef struct {
  char *datos;
  size_t longitud;
  size_t capacidad;
} zytra_buffer;

static void zytra_dic_asignar(lat_mv *mv, lat_objeto *dic, const char *clave,
                              lat_objeto *valor);
static int zytra_latino_a_estado(lat_mv *mv, lat_objeto *objeto,
                                 int predeterminado);
static lat_objeto *zytra_obtener_campo(lat_mv *mv, lat_objeto *objeto,
                                       const char *clave_a,
                                       const char *clave_b);

static void zytra_apilar_logico(lat_mv *mv, bool valor) {
  latC_apilar(mv, latC_crear_logico(mv, valor));
}

static lat_objeto *zytra_crear_respuesta_dic(lat_mv *mv, int estado,
                                             const char *tipo,
                                             lat_objeto *cuerpo) {
  lat_objeto *respuesta = latC_crear_dic(mv, latH_crear(mv));
  if (respuesta == NULL) {
    return NULL;
  }

  zytra_dic_asignar(mv, respuesta, "estado", latC_crear_entero(mv, estado));
  if (tipo != NULL) {
    zytra_dic_asignar(mv, respuesta, "tipo", latC_crear_cadena(mv, tipo));
  }
  if (cuerpo != NULL) {
    zytra_dic_asignar(mv, respuesta, "cuerpo", cuerpo);
  }
  return respuesta;
}

static lat_objeto *zytra_crear_redireccion_dic(lat_mv *mv, int estado,
                                               const char *ubicacion,
                                               lat_objeto *cuerpo) {
  lat_objeto *respuesta = zytra_crear_respuesta_dic(mv, estado, NULL, cuerpo);
  if (respuesta == NULL) {
    return NULL;
  }
  if (ubicacion != NULL) {
    zytra_dic_asignar(mv, respuesta, "ubicacion",
                      latC_crear_cadena(mv, ubicacion));
  }
  return respuesta;
}

static void zytra_buffer_liberar(zytra_buffer *buffer) {
  if (buffer == NULL) {
    return;
  }
  free(buffer->datos);
  buffer->datos = NULL;
  buffer->longitud = 0;
  buffer->capacidad = 0;
}

static bool zytra_buffer_reservar(zytra_buffer *buffer, size_t extra) {
  char *nuevo;
  size_t requerido;
  size_t capacidad;

  if (buffer == NULL) {
    return false;
  }

  requerido = buffer->longitud + extra + 1;
  if (requerido <= buffer->capacidad) {
    return true;
  }

  capacidad = buffer->capacidad == 0 ? 64 : buffer->capacidad;
  while (capacidad < requerido) {
    capacidad *= 2;
  }

  nuevo = (char *)realloc(buffer->datos, capacidad);
  if (nuevo == NULL) {
    return false;
  }

  buffer->datos = nuevo;
  buffer->capacidad = capacidad;
  return true;
}

static bool zytra_buffer_agregar_n(zytra_buffer *buffer, const char *texto,
                                   size_t longitud) {
  if (buffer == NULL || texto == NULL) {
    return false;
  }
  if (!zytra_buffer_reservar(buffer, longitud)) {
    return false;
  }
  memcpy(buffer->datos + buffer->longitud, texto, longitud);
  buffer->longitud += longitud;
  buffer->datos[buffer->longitud] = '\0';
  return true;
}

static bool zytra_buffer_agregar(zytra_buffer *buffer, const char *texto) {
  return texto != NULL && zytra_buffer_agregar_n(buffer, texto, strlen(texto));
}

static bool zytra_buffer_agregar_char(zytra_buffer *buffer, char c) {
  if (!zytra_buffer_reservar(buffer, 1)) {
    return false;
  }
  buffer->datos[buffer->longitud++] = c;
  buffer->datos[buffer->longitud] = '\0';
  return true;
}

static char *zytra_c_strdup(const char *texto) {
  size_t longitud;
  char *copia;

  if (texto == NULL) {
    return NULL;
  }

  longitud = strlen(texto);
  copia = (char *)malloc(longitud + 1);
  if (copia == NULL) {
    return NULL;
  }
  memcpy(copia, texto, longitud + 1);
  return copia;
}

static lat_objeto *zytra_crear_cadena_rango(lat_mv *mv, const char *texto,
                                            size_t longitud) {
  char *copia;
  lat_objeto *cadena;

  if (texto == NULL) {
    return latC_crear_cadena(mv, "");
  }

  copia = (char *)malloc(longitud + 1);
  if (copia == NULL) {
    return NULL;
  }
  memcpy(copia, texto, longitud);
  copia[longitud] = '\0';
  cadena = latC_crear_cadena(mv, copia);
  free(copia);
  return cadena;
}

static bool zytra_objeto_es_funcion(const lat_objeto *objeto) {
  return objeto != NULL &&
         (objeto->tipo == T_FUN || objeto->tipo == T_CFUN);
}

static bool zytra_objeto_es_json(const lat_objeto *objeto) {
  if (objeto == NULL) {
    return true;
  }

  switch (objeto->tipo) {
    case T_NULL:
    case T_BOOL:
    case T_NUMERIC:
    case T_INTEGER:
    case T_STR:
    case T_LABEL:
    case T_CHAR:
    case T_LIST:
    case T_DIC:
      return true;
    default:
      return false;
  }
}

static bool zytra_json_escape_cadena(zytra_buffer *buffer, const char *texto) {
  const unsigned char *cursor = (const unsigned char *)texto;

  if (!zytra_buffer_agregar_char(buffer, '"')) {
    return false;
  }

  while (cursor != NULL && *cursor != '\0') {
    switch (*cursor) {
      case '\"':
        if (!zytra_buffer_agregar(buffer, "\\\"")) {
          return false;
        }
        break;
      case '\\':
        if (!zytra_buffer_agregar(buffer, "\\\\")) {
          return false;
        }
        break;
      case '\b':
        if (!zytra_buffer_agregar(buffer, "\\b")) {
          return false;
        }
        break;
      case '\f':
        if (!zytra_buffer_agregar(buffer, "\\f")) {
          return false;
        }
        break;
      case '\n':
        if (!zytra_buffer_agregar(buffer, "\\n")) {
          return false;
        }
        break;
      case '\r':
        if (!zytra_buffer_agregar(buffer, "\\r")) {
          return false;
        }
        break;
      case '\t':
        if (!zytra_buffer_agregar(buffer, "\\t")) {
          return false;
        }
        break;
      default:
        if (*cursor < 0x20) {
          char escape[7];
          snprintf(escape, sizeof(escape), "\\u%04x", (unsigned int)*cursor);
          if (!zytra_buffer_agregar(buffer, escape)) {
            return false;
          }
        } else if (!zytra_buffer_agregar_char(buffer, (char)*cursor)) {
          return false;
        }
        break;
    }
    cursor++;
  }

  return zytra_buffer_agregar_char(buffer, '"');
}

static bool zytra_json_serializar_objeto(lat_mv *mv, lat_objeto *objeto,
                                         zytra_buffer *buffer);

static bool zytra_json_serializar_lista(lat_mv *mv, lista *lista_obj,
                                        zytra_buffer *buffer) {
  nodo_lista *nodo;
  bool primero = true;

  if (!zytra_buffer_agregar_char(buffer, '[')) {
    return false;
  }

  if (lista_obj != NULL) {
    for (nodo = lista_obj->primero; nodo != NULL; nodo = nodo->siguiente) {
      if (!primero && !zytra_buffer_agregar_char(buffer, ',')) {
        return false;
      }
      if (!zytra_json_serializar_objeto(mv, (lat_objeto *)nodo->valor, buffer)) {
        return false;
      }
      primero = false;
    }
  }

  return zytra_buffer_agregar_char(buffer, ']');
}

static bool zytra_json_serializar_dic(lat_mv *mv, hash_map *dic,
                                      zytra_buffer *buffer) {
  int indice;
  bool primero = true;

  if (!zytra_buffer_agregar_char(buffer, '{')) {
    return false;
  }

  if (dic != NULL) {
    for (indice = 0; indice < 256; indice++) {
      lista *bucket = dic->buckets[indice];
      nodo_lista *nodo;
      if (bucket == NULL) {
        continue;
      }
      for (nodo = bucket->primero; nodo != NULL; nodo = nodo->siguiente) {
        hash_val *entrada = (hash_val *)nodo->valor;
        if (entrada == NULL) {
          continue;
        }
        if (!primero && !zytra_buffer_agregar_char(buffer, ',')) {
          return false;
        }
        if (!zytra_json_escape_cadena(buffer, entrada->llave) ||
            !zytra_buffer_agregar_char(buffer, ':') ||
            !zytra_json_serializar_objeto(mv, entrada->valor, buffer)) {
          return false;
        }
        primero = false;
      }
    }
  }

  return zytra_buffer_agregar_char(buffer, '}');
}

static bool zytra_json_serializar_objeto(lat_mv *mv, lat_objeto *objeto,
                                         zytra_buffer *buffer) {
  char numero[64];

  if (objeto == NULL || objeto->tipo == T_NULL) {
    return zytra_buffer_agregar(buffer, "null");
  }

  switch (objeto->tipo) {
    case T_NULL:
      return zytra_buffer_agregar(buffer, "null");
    case T_BOOL:
      return zytra_buffer_agregar(buffer,
                                  latC_checar_logico(mv, objeto) ? "true"
                                                                 : "false");
    case T_NUMERIC:
    case T_INTEGER:
      snprintf(numero, sizeof(numero), LAT_NUMERIC_FMT, latC_adouble(mv, objeto));
      return zytra_buffer_agregar(buffer, numero);
    case T_STR:
    case T_LABEL:
      return zytra_json_escape_cadena(buffer, latC_checar_cadena(mv, objeto));
    case T_CHAR: {
      char texto[2];
      texto[0] = latC_checar_caracter(mv, objeto);
      texto[1] = '\0';
      return zytra_json_escape_cadena(buffer, texto);
    }
    case T_LIST:
      return zytra_json_serializar_lista(mv, latC_checar_lista(mv, objeto),
                                         buffer);
    case T_DIC:
      return zytra_json_serializar_dic(mv, latC_checar_dic(mv, objeto), buffer);
    default:
      return false;
  }
}

static char *zytra_json_desde_latino(lat_mv *mv, lat_objeto *objeto) {
  zytra_buffer buffer = {0};

  if (!zytra_objeto_es_json(objeto)) {
    return NULL;
  }
  if (!zytra_json_serializar_objeto(mv, objeto, &buffer)) {
    zytra_buffer_liberar(&buffer);
    return NULL;
  }
  return buffer.datos;
}

static char *zytra_texto_desde_latino(lat_mv *mv, lat_objeto *objeto) {
  char *json;

  if (objeto == NULL || objeto->tipo == T_NULL) {
    return zytra_c_strdup("");
  }

  switch (objeto->tipo) {
    case T_STR:
    case T_LABEL:
      return zytra_c_strdup(latC_checar_cadena(mv, objeto));
    case T_CHAR: {
      char texto[2];
      texto[0] = latC_checar_caracter(mv, objeto);
      texto[1] = '\0';
      return zytra_c_strdup(texto);
    }
    case T_BOOL:
    case T_NUMERIC:
    case T_INTEGER:
    case T_LIST:
    case T_DIC:
      json = zytra_json_desde_latino(mv, objeto);
      return json;
    default:
      return NULL;
  }
}

static bool zytra_tipo_es_json(const char *tipo) {
  return tipo != NULL && strncmp(tipo, "application/json", 16) == 0;
}

static bool zytra_buffer_agregar_header(zytra_buffer *buffer, const char *nombre,
                                        const char *valor) {
  return nombre != NULL && valor != NULL && zytra_buffer_agregar(buffer, nombre) &&
         zytra_buffer_agregar(buffer, ": ") &&
         zytra_buffer_agregar(buffer, valor) &&
         zytra_buffer_agregar(buffer, "\r\n");
}

static bool zytra_buffer_agregar_header_crudo(zytra_buffer *buffer,
                                              const char *header) {
  return header != NULL && zytra_buffer_agregar(buffer, header) &&
         zytra_buffer_agregar(buffer, "\r\n");
}

static bool zytra_dic_parece_respuesta(lat_mv *mv, lat_objeto *objeto) {
  if (objeto == NULL || objeto->tipo != T_DIC) {
    return false;
  }

  return zytra_obtener_campo(mv, objeto, "estado", "status") != NULL ||
         zytra_obtener_campo(mv, objeto, "tipo", "content_type") != NULL ||
         zytra_obtener_campo(mv, objeto, "cuerpo", "body") != NULL ||
         zytra_obtener_campo(mv, objeto, "ubicacion", "location") != NULL ||
         zytra_obtener_campo(mv, objeto, "headers", "headers") != NULL ||
         zytra_obtener_campo(mv, objeto, "cookies", "cookies") != NULL;
}

static void lat_json(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  int estado = 200;
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args == 1) {
    cuerpo = latC_desapilar(mv);
  } else if (cantidad_args == 2) {
    cuerpo = latC_desapilar(mv);
    estado = zytra_latino_a_estado(mv, latC_desapilar(mv), 200);
  } else {
    latC_error(mv, "Uso: zytra.json(cuerpo) o zytra.json(estado, cuerpo)");
    return;
  }

  respuesta = zytra_crear_respuesta_dic(
      mv, estado, "application/json; charset=utf-8", cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la respuesta JSON");
    return;
  }
  latC_apilar(mv, respuesta);
}

static void lat_ok(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args > 1) {
    latC_error(mv, "Uso: zytra.ok() o zytra.ok(cuerpo)");
    return;
  }
  if (cantidad_args == 1) {
    cuerpo = latC_desapilar(mv);
  }

  respuesta = zytra_crear_respuesta_dic(mv, 200, NULL, cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la respuesta OK");
    return;
  }
  latC_apilar(mv, respuesta);
}

static void lat_creado(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args > 1) {
    latC_error(mv, "Uso: zytra.creado() o zytra.creado(cuerpo)");
    return;
  }
  if (cantidad_args == 1) {
    cuerpo = latC_desapilar(mv);
  }

  respuesta = zytra_crear_respuesta_dic(mv, 201, NULL, cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la respuesta Creado");
    return;
  }
  latC_apilar(mv, respuesta);
}

static void lat_no_encontrado(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args > 1) {
    latC_error(mv,
               "Uso: zytra.no_encontrado() o zytra.no_encontrado(cuerpo)");
    return;
  }
  if (cantidad_args == 1) {
    cuerpo = latC_desapilar(mv);
  }

  respuesta = zytra_crear_respuesta_dic(mv, 404, NULL, cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la respuesta No Encontrado");
    return;
  }
  latC_apilar(mv, respuesta);
}

static void lat_error_http(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  int estado = 500;
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args == 0) {
    cuerpo = latO_nulo;
  } else if (cantidad_args == 1) {
    lat_objeto *arg = latC_desapilar(mv);
    if (arg->tipo == T_INTEGER || arg->tipo == T_NUMERIC) {
      estado = zytra_latino_a_estado(mv, arg, 500);
    } else {
      cuerpo = arg;
    }
  } else if (cantidad_args == 2) {
    cuerpo = latC_desapilar(mv);
    estado = zytra_latino_a_estado(mv, latC_desapilar(mv), 500);
  } else {
    latC_error(mv,
               "Uso: zytra.error(), zytra.error(cuerpo) o "
               "zytra.error(estado, cuerpo)");
    return;
  }

  respuesta = zytra_crear_respuesta_dic(mv, estado, NULL, cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la respuesta de error");
    return;
  }
  latC_apilar(mv, respuesta);
}

static void lat_redirigir(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);
  int estado = 302;
  const char *ubicacion;
  lat_objeto *cuerpo = latO_nulo;
  lat_objeto *respuesta;

  if (cantidad_args == 1) {
    ubicacion = latC_checar_cadena(mv, latC_desapilar(mv));
  } else if (cantidad_args == 2) {
    ubicacion = latC_checar_cadena(mv, latC_desapilar(mv));
    estado = zytra_latino_a_estado(mv, latC_desapilar(mv), 302);
  } else if (cantidad_args == 3) {
    cuerpo = latC_desapilar(mv);
    ubicacion = latC_checar_cadena(mv, latC_desapilar(mv));
    estado = zytra_latino_a_estado(mv, latC_desapilar(mv), 302);
  } else {
    latC_error(mv,
               "Uso: zytra.redirigir(url), zytra.redirigir(estado, url) o "
               "zytra.redirigir(estado, url, cuerpo)");
    return;
  }

  respuesta = zytra_crear_redireccion_dic(mv, estado, ubicacion, cuerpo);
  if (respuesta == NULL) {
    latC_error(mv, "No se pudo crear la redireccion");
    return;
  }
  latC_apilar(mv, respuesta);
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

static lat_objeto *zytra_json_a_latino(lat_mv *mv,
                                       const zytra_json_documento *documento,
                                       const jsmntok_t *token) {
  if (documento == NULL || token == NULL) {
    return latO_nulo;
  }

  switch (token->type) {
    case JSMN_OBJECT: {
      int indice_objeto = zytra_json_indice_token(documento, token);
      int cursor;
      int consumidos = 0;
      lat_objeto *dic = latC_crear_dic(mv, latH_crear(mv));
      if (indice_objeto < 0 || dic == NULL) {
        return latO_nulo;
      }

      cursor = indice_objeto + 1;
      while (consumidos < token->size && cursor < documento->cantidad_tokens) {
        const jsmntok_t *token_clave = &documento->tokens[cursor];
        const jsmntok_t *token_valor = &documento->tokens[cursor + 1];
        char *clave;
        lat_objeto *valor;
        int span_valor;

        if (cursor + 1 >= documento->cantidad_tokens ||
            token_clave->type != JSMN_STRING) {
          return dic;
        }

        clave = zytra_json_string_dup(documento, token_clave);
        if (clave == NULL) {
          return dic;
        }

        valor = zytra_json_a_latino(mv, documento, token_valor);
        latH_asignar(mv, latC_checar_dic(mv, dic), clave, valor);
        free(clave);

        span_valor = zytra_json_span_token(documento, cursor + 1);
        if (span_valor <= 0) {
          return dic;
        }
        cursor += 1 + span_valor;
        consumidos += 2;
      }
      return dic;
    }
    case JSMN_ARRAY: {
      int indice_arreglo = zytra_json_indice_token(documento, token);
      int cursor;
      int i;
      lat_objeto *lista = latC_crear_lista(mv, latL_crear(mv));
      if (indice_arreglo < 0 || lista == NULL) {
        return latO_nulo;
      }

      cursor = indice_arreglo + 1;
      for (i = 0; i < token->size && cursor < documento->cantidad_tokens; i++) {
        int span = zytra_json_span_token(documento, cursor);
        lat_objeto *valor = zytra_json_a_latino(mv, documento,
                                                &documento->tokens[cursor]);
        latL_agregar(mv, latC_checar_lista(mv, lista), valor);
        if (span <= 0) {
          break;
        }
        cursor += span;
      }
      return lista;
    }
    case JSMN_STRING: {
      char *texto = zytra_json_string_dup(documento, token);
      lat_objeto *cadena;
      if (texto == NULL) {
        return latO_nulo;
      }
      cadena = latC_crear_cadena(mv, texto);
      free(texto);
      return cadena;
    }
    case JSMN_PRIMITIVE: {
      bool valor_logico;
      double valor_numerico;
      if (zytra_json_is_null(documento, token)) {
        return latO_nulo;
      }
      if (zytra_json_bool(documento, token, &valor_logico)) {
        return latC_crear_logico(mv, valor_logico);
      }
      if (zytra_json_number(documento, token, &valor_numerico)) {
        return latC_crear_numerico(mv, valor_numerico);
      }
      return latO_nulo;
    }
    default:
      return latO_nulo;
  }
}

static void zytra_dic_asignar(lat_mv *mv, lat_objeto *dic, const char *clave,
                              lat_objeto *valor) {
  if (dic == NULL || dic->tipo != T_DIC || clave == NULL || valor == NULL) {
    return;
  }
  latH_asignar(mv, latC_checar_dic(mv, dic), clave, valor);
}

static lat_objeto *zytra_request_campos_a_dic(lat_mv *mv,
                                              const zytra_http_campo *campos,
                                              size_t cantidad) {
  lat_objeto *dic;
  size_t indice;

  dic = latC_crear_dic(mv, latH_crear(mv));
  if (dic == NULL) {
    return NULL;
  }

  for (indice = 0; indice < cantidad; indice++) {
    if (campos[indice].nombre == NULL || campos[indice].valor == NULL) {
      continue;
    }
    zytra_dic_asignar(mv, dic, campos[indice].nombre,
                      latC_crear_cadena(mv, campos[indice].valor));
  }

  return dic;
}

static lat_objeto *zytra_request_a_dic(lat_mv *mv,
                                       const zytra_http_request *request) {
  lat_objeto *dic;
  lat_objeto *cuerpo;
  lat_objeto *json = latO_nulo;
  lat_objeto *headers;
  lat_objeto *cookies;

  if (request == NULL) {
    return NULL;
  }

  dic = latC_crear_dic(mv, latH_crear(mv));
  if (dic == NULL) {
    return NULL;
  }

  cuerpo = zytra_crear_cadena_rango(
      mv, request->cuerpo == NULL ? "" : request->cuerpo, request->longitud_cuerpo);
  if (cuerpo == NULL) {
    return NULL;
  }

  if (request->tiene_json) {
    json = zytra_json_a_latino(mv, &request->json, zytra_json_raiz(&request->json));
  }

  headers =
      zytra_request_campos_a_dic(mv, request->headers, request->cantidad_headers);
  cookies =
      zytra_request_campos_a_dic(mv, request->cookies, request->cantidad_cookies);
  if (headers == NULL || cookies == NULL) {
    return NULL;
  }

  zytra_dic_asignar(mv, dic, "metodo", latC_crear_cadena(mv, request->metodo));
  zytra_dic_asignar(mv, dic, "method", latC_crear_cadena(mv, request->metodo));
  zytra_dic_asignar(mv, dic, "ruta", latC_crear_cadena(mv, request->ruta));
  zytra_dic_asignar(mv, dic, "path", latC_crear_cadena(mv, request->ruta));
  zytra_dic_asignar(mv, dic, "ruta_normalizada",
                    latC_crear_cadena(mv, request->ruta_normalizada));
  zytra_dic_asignar(mv, dic, "normalized_path",
                    latC_crear_cadena(mv, request->ruta_normalizada));
  zytra_dic_asignar(mv, dic, "version", latC_crear_cadena(mv, request->version));
  zytra_dic_asignar(mv, dic, "tipo_contenido",
                    latC_crear_cadena(mv, request->tipo_contenido));
  zytra_dic_asignar(mv, dic, "content_type",
                    latC_crear_cadena(mv, request->tipo_contenido));
  zytra_dic_asignar(mv, dic, "cuerpo", cuerpo);
  zytra_dic_asignar(
      mv, dic, "body",
      zytra_crear_cadena_rango(mv, request->cuerpo == NULL ? "" : request->cuerpo,
                               request->longitud_cuerpo));
  zytra_dic_asignar(mv, dic, "longitud_cuerpo",
                    latC_crear_entero(mv, (int)request->longitud_cuerpo));
  zytra_dic_asignar(mv, dic, "content_length",
                    latC_crear_entero(mv, (int)request->longitud_cuerpo));
  zytra_dic_asignar(mv, dic, "tiene_json",
                    latC_crear_logico(mv, request->tiene_json));
  zytra_dic_asignar(mv, dic, "has_json",
                    latC_crear_logico(mv, request->tiene_json));
  zytra_dic_asignar(mv, dic, "cabeceras", headers);
  zytra_dic_asignar(mv, dic, "headers", headers);
  zytra_dic_asignar(mv, dic, "cookies", cookies);
  zytra_dic_asignar(mv, dic, "json", json);
  return dic;
}

static lat_objeto *zytra_obtener_campo(lat_mv *mv, lat_objeto *objeto,
                                       const char *clave_a,
                                       const char *clave_b) {
  hash_map *dic;
  lat_objeto *valor;

  if (objeto == NULL || objeto->tipo != T_DIC) {
    return NULL;
  }

  dic = latC_checar_dic(mv, objeto);
  valor = (lat_objeto *)latH_obtener(dic, clave_a);
  if (valor == NULL && clave_b != NULL) {
    valor = (lat_objeto *)latH_obtener(dic, clave_b);
  }
  return valor;
}

static char *zytra_latino_dup_texto(lat_mv *mv, lat_objeto *objeto) {
  char buffer[64];

  if (objeto == NULL || objeto->tipo == T_NULL) {
    return zytra_c_strdup("");
  }

  switch (objeto->tipo) {
    case T_STR:
    case T_LABEL:
      return zytra_c_strdup(latC_checar_cadena(mv, objeto));
    case T_NUMERIC:
    case T_INTEGER:
      snprintf(buffer, sizeof(buffer), LAT_NUMERIC_FMT,
               latC_adouble(mv, objeto));
      return zytra_c_strdup(buffer);
    case T_BOOL:
      return zytra_c_strdup(latC_checar_logico(mv, objeto) ? "verdadero"
                                                           : "falso");
    case T_CHAR:
      buffer[0] = latC_checar_caracter(mv, objeto);
      buffer[1] = '\0';
      return zytra_c_strdup(buffer);
    default:
      return NULL;
  }
}

static bool zytra_cookie_descriptor(lat_mv *mv, lat_objeto *objeto,
                                    zytra_buffer *buffer) {
  lat_objeto *nombre_obj;
  lat_objeto *valor_obj;
  lat_objeto *path_obj;
  lat_objeto *domain_obj;
  lat_objeto *max_age_obj;
  lat_objeto *secure_obj;
  lat_objeto *http_only_obj;
  lat_objeto *same_site_obj;
  char *nombre;
  char *valor;
  char *path = NULL;
  char *domain = NULL;
  char *max_age = NULL;
  char *same_site = NULL;
  bool secure = false;
  bool http_only = false;
  bool ok = false;

  if (objeto == NULL || objeto->tipo != T_DIC) {
    return false;
  }

  nombre_obj = zytra_obtener_campo(mv, objeto, "nombre", "name");
  valor_obj = zytra_obtener_campo(mv, objeto, "valor", "value");
  if (nombre_obj == NULL || valor_obj == NULL) {
    return false;
  }

  nombre = zytra_latino_dup_texto(mv, nombre_obj);
  valor = zytra_latino_dup_texto(mv, valor_obj);
  if (nombre == NULL || valor == NULL) {
    free(nombre);
    free(valor);
    return false;
  }

  path_obj = zytra_obtener_campo(mv, objeto, "path", "ruta");
  domain_obj = zytra_obtener_campo(mv, objeto, "domain", "dominio");
  max_age_obj = zytra_obtener_campo(mv, objeto, "max_age", "maxAge");
  secure_obj = zytra_obtener_campo(mv, objeto, "secure", "seguro");
  http_only_obj = zytra_obtener_campo(mv, objeto, "http_only", "httpOnly");
  same_site_obj = zytra_obtener_campo(mv, objeto, "same_site", "sameSite");

  path = zytra_latino_dup_texto(mv, path_obj);
  domain = zytra_latino_dup_texto(mv, domain_obj);
  max_age = zytra_latino_dup_texto(mv, max_age_obj);
  same_site = zytra_latino_dup_texto(mv, same_site_obj);
  secure = secure_obj != NULL && latC_checar_logico(mv, secure_obj);
  http_only = http_only_obj != NULL && latC_checar_logico(mv, http_only_obj);

  ok = zytra_buffer_agregar(buffer, "Set-Cookie: ") &&
       zytra_buffer_agregar(buffer, nombre) &&
       zytra_buffer_agregar(buffer, "=") &&
       zytra_buffer_agregar(buffer, valor);
  if (ok && path != NULL && *path != '\0') {
    ok = zytra_buffer_agregar(buffer, "; Path=") &&
         zytra_buffer_agregar(buffer, path);
  }
  if (ok && domain != NULL && *domain != '\0') {
    ok = zytra_buffer_agregar(buffer, "; Domain=") &&
         zytra_buffer_agregar(buffer, domain);
  }
  if (ok && max_age != NULL && *max_age != '\0') {
    ok = zytra_buffer_agregar(buffer, "; Max-Age=") &&
         zytra_buffer_agregar(buffer, max_age);
  }
  if (ok && same_site != NULL && *same_site != '\0') {
    ok = zytra_buffer_agregar(buffer, "; SameSite=") &&
         zytra_buffer_agregar(buffer, same_site);
  }
  if (ok && secure) {
    ok = zytra_buffer_agregar(buffer, "; Secure");
  }
  if (ok && http_only) {
    ok = zytra_buffer_agregar(buffer, "; HttpOnly");
  }
  if (ok) {
    ok = zytra_buffer_agregar(buffer, "\r\n");
  }

  free(nombre);
  free(valor);
  free(path);
  free(domain);
  free(max_age);
  free(same_site);
  return ok;
}

static bool zytra_headers_desde_objeto(lat_mv *mv, lat_objeto *objeto,
                                       zytra_buffer *buffer) {
  if (objeto == NULL || objeto->tipo == T_NULL) {
    return true;
  }

  if (objeto->tipo == T_STR || objeto->tipo == T_LABEL) {
    return zytra_buffer_agregar_header_crudo(buffer,
                                             latC_checar_cadena(mv, objeto));
  }

  if (objeto->tipo == T_DIC) {
    int indice;
    hash_map *dic = latC_checar_dic(mv, objeto);
    for (indice = 0; indice < 256; indice++) {
      lista *bucket = dic->buckets[indice];
      nodo_lista *nodo;
      if (bucket == NULL) {
        continue;
      }
      for (nodo = bucket->primero; nodo != NULL; nodo = nodo->siguiente) {
        hash_val *entrada = (hash_val *)nodo->valor;
        char *valor;
        if (entrada == NULL || entrada->valor == NULL) {
          continue;
        }
        valor = zytra_latino_dup_texto(mv, entrada->valor);
        if (valor == NULL ||
            !zytra_buffer_agregar_header(buffer, entrada->llave, valor)) {
          free(valor);
          return false;
        }
        free(valor);
      }
    }
    return true;
  }

  if (objeto->tipo == T_LIST) {
    lista *lista_obj = latC_checar_lista(mv, objeto);
    nodo_lista *nodo;
    for (nodo = lista_obj->primero; nodo != NULL; nodo = nodo->siguiente) {
      lat_objeto *item = (lat_objeto *)nodo->valor;
      if (item == NULL) {
        continue;
      }
      if (item->tipo == T_DIC) {
        char *nombre;
        char *valor;
        lat_objeto *nombre_obj = zytra_obtener_campo(mv, item, "nombre", "name");
        lat_objeto *valor_obj = zytra_obtener_campo(mv, item, "valor", "value");
        if (nombre_obj == NULL || valor_obj == NULL) {
          return false;
        }
        nombre = zytra_latino_dup_texto(mv, nombre_obj);
        valor = zytra_latino_dup_texto(mv, valor_obj);
        if (nombre == NULL || valor == NULL ||
            !zytra_buffer_agregar_header(buffer, nombre, valor)) {
          free(nombre);
          free(valor);
          return false;
        }
        free(nombre);
        free(valor);
      } else if (item->tipo == T_STR || item->tipo == T_LABEL) {
        if (!zytra_buffer_agregar_header_crudo(buffer,
                                               latC_checar_cadena(mv, item))) {
          return false;
        }
      } else {
        return false;
      }
    }
    return true;
  }

  return false;
}

static bool zytra_cookies_desde_objeto(lat_mv *mv, lat_objeto *objeto,
                                       zytra_buffer *buffer) {
  if (objeto == NULL || objeto->tipo == T_NULL) {
    return true;
  }

  if (objeto->tipo == T_STR || objeto->tipo == T_LABEL) {
    return zytra_buffer_agregar(buffer, "Set-Cookie: ") &&
           zytra_buffer_agregar(buffer, latC_checar_cadena(mv, objeto)) &&
           zytra_buffer_agregar(buffer, "\r\n");
  }

  if (objeto->tipo == T_DIC) {
    if (zytra_cookie_descriptor(mv, objeto, buffer)) {
      return true;
    }

    {
      int indice;
      hash_map *dic = latC_checar_dic(mv, objeto);
      for (indice = 0; indice < 256; indice++) {
        lista *bucket = dic->buckets[indice];
        nodo_lista *nodo;
        if (bucket == NULL) {
          continue;
        }
        for (nodo = bucket->primero; nodo != NULL; nodo = nodo->siguiente) {
          hash_val *entrada = (hash_val *)nodo->valor;
          char *valor;
          if (entrada == NULL || entrada->valor == NULL) {
            continue;
          }
          valor = zytra_latino_dup_texto(mv, entrada->valor);
          if (valor == NULL ||
              !zytra_buffer_agregar(buffer, "Set-Cookie: ") ||
              !zytra_buffer_agregar(buffer, entrada->llave) ||
              !zytra_buffer_agregar(buffer, "=") ||
              !zytra_buffer_agregar(buffer, valor) ||
              !zytra_buffer_agregar(buffer, "\r\n")) {
            free(valor);
            return false;
          }
          free(valor);
        }
      }
      return true;
    }
  }

  if (objeto->tipo == T_LIST) {
    lista *lista_obj = latC_checar_lista(mv, objeto);
    nodo_lista *nodo;
    for (nodo = lista_obj->primero; nodo != NULL; nodo = nodo->siguiente) {
      lat_objeto *item = (lat_objeto *)nodo->valor;
      if (item == NULL) {
        continue;
      }
      if (item->tipo == T_STR || item->tipo == T_LABEL) {
        if (!zytra_buffer_agregar(buffer, "Set-Cookie: ") ||
            !zytra_buffer_agregar(buffer, latC_checar_cadena(mv, item)) ||
            !zytra_buffer_agregar(buffer, "\r\n")) {
          return false;
        }
      } else if (item->tipo == T_DIC) {
        if (!zytra_cookie_descriptor(mv, item, buffer)) {
          return false;
        }
      } else {
        return false;
      }
    }
    return true;
  }

  return false;
}

static bool zytra_headers_extra_desde_respuesta(lat_mv *mv,
                                                lat_objeto *headers_obj,
                                                lat_objeto *cookies_obj,
                                                char **salida) {
  zytra_buffer buffer = {0};

  if (salida == NULL) {
    return false;
  }
  *salida = NULL;

  if (!zytra_headers_desde_objeto(mv, headers_obj, &buffer) ||
      !zytra_cookies_desde_objeto(mv, cookies_obj, &buffer)) {
    zytra_buffer_liberar(&buffer);
    return false;
  }

  *salida = buffer.datos;
  return true;
}

static int zytra_latino_a_estado(lat_mv *mv, lat_objeto *objeto,
                                 int predeterminado) {
  if (objeto == NULL) {
    return predeterminado;
  }

  if (objeto->tipo == T_INTEGER || objeto->tipo == T_NUMERIC) {
    return (int)latC_adouble(mv, objeto);
  }
  if (objeto->tipo == T_STR || objeto->tipo == T_LABEL) {
    return atoi(latC_checar_cadena(mv, objeto));
  }
  return predeterminado;
}

static bool zytra_latino_retorno_a_respuesta(lat_mv *mv, lat_objeto *retorno,
                                             zytra_respuesta *respuesta) {
  char *cuerpo = NULL;
  char *tipo = NULL;
  char *ubicacion = NULL;
  char *cabeceras_extra = NULL;
  int estado = 200;
  bool ok;

  if (retorno == NULL || retorno->tipo == T_NULL) {
    zytra_respuesta_establecer_prestada(respuesta, 200,
                                        "text/plain; charset=utf-8", "");
    return true;
  }

  if (retorno->tipo == T_DIC && zytra_dic_parece_respuesta(mv, retorno)) {
    lat_objeto *estado_obj =
        zytra_obtener_campo(mv, retorno, "estado", "status");
    lat_objeto *tipo_obj =
        zytra_obtener_campo(mv, retorno, "tipo", "content_type");
    lat_objeto *cuerpo_obj =
        zytra_obtener_campo(mv, retorno, "cuerpo", "body");
    lat_objeto *ubicacion_obj =
        zytra_obtener_campo(mv, retorno, "ubicacion", "location");
    lat_objeto *headers_obj =
        zytra_obtener_campo(mv, retorno, "headers", "headers");
    lat_objeto *cookies_obj =
        zytra_obtener_campo(mv, retorno, "cookies", "cookies");

    estado = zytra_latino_a_estado(mv, estado_obj, 200);
    tipo = zytra_latino_dup_texto(mv, tipo_obj);
    ubicacion = zytra_latino_dup_texto(mv, ubicacion_obj);
    if (!zytra_headers_extra_desde_respuesta(mv, headers_obj, cookies_obj,
                                             &cabeceras_extra)) {
      zytra_respuesta_establecer_prestada(respuesta, 500,
                                          "text/plain; charset=utf-8",
                                          "No se pudieron construir los headers");
      free(tipo);
      free(ubicacion);
      return true;
    }
    if (cuerpo_obj != NULL &&
        (cuerpo_obj->tipo == T_DIC || cuerpo_obj->tipo == T_LIST)) {
      cuerpo = zytra_json_desde_latino(mv, cuerpo_obj);
      if (tipo == NULL) {
        tipo = zytra_c_strdup("application/json; charset=utf-8");
      }
    } else {
      cuerpo = zytra_latino_dup_texto(mv, cuerpo_obj);
    }
  } else if (retorno->tipo == T_DIC || retorno->tipo == T_LIST) {
    tipo = zytra_c_strdup("application/json; charset=utf-8");
    cuerpo = zytra_json_desde_latino(mv, retorno);
  } else {
    cuerpo = zytra_latino_dup_texto(mv, retorno);
  }

  if (tipo == NULL) {
    tipo = zytra_c_strdup("text/plain; charset=utf-8");
  }
  if (cuerpo == NULL) {
    cuerpo = zytra_c_strdup("");
  }
  if (tipo == NULL || cuerpo == NULL) {
    free(tipo);
    free(cuerpo);
    free(ubicacion);
    free(cabeceras_extra);
    zytra_respuesta_establecer_prestada(respuesta, 500,
                                        "text/plain; charset=utf-8",
                                        "No se pudo construir la respuesta");
    return true;
  }

  ok = zytra_respuesta_establecer(respuesta, estado, tipo, cuerpo);
  free(tipo);
  free(cuerpo);
  if (!ok) {
    free(ubicacion);
    free(cabeceras_extra);
    zytra_respuesta_establecer_prestada(respuesta, 500,
                                        "text/plain; charset=utf-8",
                                        "No se pudo construir la respuesta");
  } else if (ubicacion != NULL) {
    respuesta->ubicacion = ubicacion;
    respuesta->liberar_ubicacion = true;
    respuesta->cabeceras_extra = cabeceras_extra;
    respuesta->liberar_cabeceras_extra = cabeceras_extra != NULL;
  } else {
    respuesta->cabeceras_extra = cabeceras_extra;
    respuesta->liberar_cabeceras_extra = cabeceras_extra != NULL;
  }
  return true;
}

static void zytra_latino_handler_destruir(void *datos_handler) {
  zytra_latino_handler *handler = (zytra_latino_handler *)datos_handler;

  if (handler == NULL) {
    return;
  }
  free(handler);
}

static bool zytra_latino_handler_ejecutar(void *datos_handler,
                                          const zytra_http_request *request,
                                          zytra_respuesta *respuesta) {
  zytra_latino_handler *handler = (zytra_latino_handler *)datos_handler;
  lat_objeto *request_dic;
  lat_objeto *retorno = NULL;
  int pila_inicial;
  int status;

  if (handler == NULL || handler->mv == NULL || handler->callback == NULL) {
    zytra_respuesta_establecer_prestada(respuesta, 500,
                                        "text/plain; charset=utf-8",
                                        "Handler invalido");
    return true;
  }

  request_dic = zytra_request_a_dic(handler->mv, request);
  if (request_dic == NULL) {
    zytra_respuesta_establecer_prestada(respuesta, 500,
                                        "text/plain; charset=utf-8",
                                        "No se pudo construir el request");
    return true;
  }

  pila_inicial = handler->mv->ptrpila;
  latC_apilar(handler->mv, request_dic);
  status = latC_llamar_funcion(handler->mv, handler->callback);
  if (handler->mv->ptrpila > pila_inicial) {
    retorno = latC_desapilar(handler->mv);
  }
  while (handler->mv->ptrpila > pila_inicial) {
    latC_desapilar(handler->mv);
  }

  if (status != 0) {
    zytra_respuesta_establecer_prestada(respuesta, 500,
                                        "text/plain; charset=utf-8",
                                        "Error interno del handler");
    return true;
  }

  zytra_latino_retorno_a_respuesta(handler->mv, retorno, respuesta);
  return true;
}

static void lat_limpiar(lat_mv *mv) {
  zytra_router_limpiar();
  zytra_static_limpiar();
  zytra_apilar_logico(mv, true);
}

static void lat_ruta(lat_mv *mv) {
  lat_objeto *cantidad = latC_desapilar(mv);
  int cantidad_args = (int)latC_checar_numerico(mv, cantidad);

  if (cantidad_args == 3) {
    lat_objeto *tercero = latC_desapilar(mv);
    lat_objeto *ruta = latC_desapilar(mv);
    lat_objeto *metodo = latC_desapilar(mv);
    char *metodo_c;
    char *ruta_c;

    metodo_c = latC_checar_cadena(mv, metodo);
    ruta_c = latC_checar_cadena(mv, ruta);
    if (zytra_objeto_es_funcion(tercero)) {
      zytra_latino_handler *handler =
          (zytra_latino_handler *)calloc(1, sizeof(*handler));
      if (handler == NULL) {
        latC_error(mv, "No se pudo reservar memoria para el handler");
        return;
      }
      handler->mv = mv;
      handler->callback = tercero;

      if (handler->callback == NULL ||
          !zytra_router_agregar_handler(metodo_c, ruta_c,
                                        zytra_latino_handler_ejecutar, handler,
                                        zytra_latino_handler_destruir)) {
        zytra_latino_handler_destruir(handler);
        latC_error(mv, "No se pudo registrar la ruta con handler");
        return;
      }

      zytra_apilar_logico(mv, true);
      return;
    }

    {
      char *cuerpo_c = zytra_texto_desde_latino(mv, tercero);
      const char *tipo_c = (tercero->tipo == T_DIC || tercero->tipo == T_LIST)
                               ? "application/json; charset=utf-8"
                               : "text/plain; charset=utf-8";

      if (cuerpo_c == NULL) {
        latC_error(mv, "El tercer argumento no se puede convertir a respuesta");
        return;
      }

      if (!zytra_router_agregar(metodo_c, ruta_c, cuerpo_c, tipo_c, 200)) {
        free(cuerpo_c);
        latC_error(mv, "No se pudo registrar la ruta");
        return;
      }
      free(cuerpo_c);
      zytra_apilar_logico(mv, true);
      return;
    }
  }

  if (cantidad_args == 4) {
    lat_objeto *tipo = latC_desapilar(mv);
    lat_objeto *cuerpo = latC_desapilar(mv);
    lat_objeto *ruta = latC_desapilar(mv);
    lat_objeto *metodo = latC_desapilar(mv);
    char *metodo_c = latC_checar_cadena(mv, metodo);
    char *ruta_c = latC_checar_cadena(mv, ruta);
    char *tipo_c = latC_checar_cadena(mv, tipo);
    char *cuerpo_c;

    if ((cuerpo->tipo == T_DIC || cuerpo->tipo == T_LIST) &&
        !zytra_tipo_es_json(tipo_c)) {
      latC_error(mv,
                 "Si el cuerpo es objeto o lista, el tipo debe ser application/json");
      return;
    }

    cuerpo_c = zytra_texto_desde_latino(mv, cuerpo);
    if (cuerpo_c == NULL) {
      latC_error(mv, "El cuerpo no se puede convertir a respuesta");
      return;
    }

    if (!zytra_router_agregar(metodo_c, ruta_c, cuerpo_c, tipo_c, 200)) {
      free(cuerpo_c);
      latC_error(mv, "No se pudo registrar la ruta");
      return;
    }
    free(cuerpo_c);
    zytra_apilar_logico(mv, true);
    return;
  }

  latC_error(mv,
             "Uso: zytra.ruta(metodo, ruta, handler), zytra.ruta(metodo, "
             "ruta, cuerpo) o zytra.ruta(metodo, ruta, cuerpo, tipo)");
}

static void lat_estatico(lat_mv *mv) {
  lat_objeto *directorio = latC_desapilar(mv);
  lat_objeto *prefijo = latC_desapilar(mv);
  char *directorio_c = latC_checar_cadena(mv, directorio);
  char *prefijo_c = latC_checar_cadena(mv, prefijo);

  if (!zytra_static_montar(prefijo_c, directorio_c)) {
    latC_error(mv, "No se pudo montar el directorio estatico");
    return;
  }
  zytra_apilar_logico(mv, true);
}

static void lat_escuchar(lat_mv *mv) {
  lat_objeto *puerto = latC_desapilar(mv);
  int puerto_c;

  if (puerto->tipo == T_NUMERIC || puerto->tipo == T_INTEGER) {
    puerto_c = (int)latC_checar_numerico(mv, puerto);
  } else if (puerto->tipo == T_STR || puerto->tipo == T_LABEL) {
    puerto_c = atoi(latC_checar_cadena(mv, puerto));
  } else {
    latC_error(mv, "El puerto debe ser numero o cadena");
    return;
  }

  if (!zytra_http_escuchar(puerto_c)) {
    latC_error(mv, "No se pudo abrir el puerto %d", puerto_c);
    return;
  }
  zytra_apilar_logico(mv, true);
}

static const lat_CReg lib_zytra[] = {
    {"ruta", lat_ruta, FUNCION_VAR_ARGS},
    {"json", lat_json, FUNCION_VAR_ARGS},
    {"ok", lat_ok, FUNCION_VAR_ARGS},
    {"creado", lat_creado, FUNCION_VAR_ARGS},
    {"no_encontrado", lat_no_encontrado, FUNCION_VAR_ARGS},
    {"error", lat_error_http, FUNCION_VAR_ARGS},
    {"redirigir", lat_redirigir, FUNCION_VAR_ARGS},
    {"estatico", lat_estatico, 2},
    {"limpiar", lat_limpiar, 0},
    {"escuchar", lat_escuchar, 1},
    {NULL, NULL, 0},
};

LATINO_API void latC_abrir_liblatino_libzytra(lat_mv *mv) {
  latC_abrir_liblatino(mv, NOMBRE_LIB, lib_zytra);
}
