#ifndef ZYTRA_HTTP_H
#define ZYTRA_HTTP_H

#include <stdbool.h>
#include <stddef.h>

#include "zytra/json.h"

typedef struct {
  char *nombre;
  char *valor;
} zytra_http_campo;

typedef struct {
  char metodo[16];
  char ruta[1024];
  char version[32];
  char ruta_normalizada[1024];
  char tipo_contenido[128];
  const char *cuerpo;
  size_t longitud_cuerpo;
  zytra_http_campo *headers;
  size_t cantidad_headers;
  zytra_http_campo *cookies;
  size_t cantidad_cookies;
  bool tiene_json;
  zytra_json_documento json;
} zytra_http_request;

bool zytra_http_escuchar(int puerto);

#endif
