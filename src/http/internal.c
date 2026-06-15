#include "internal.h"

char *zytra_strdup(const char *texto) {
  size_t longitud;
  char *copia;

  if (texto == NULL) {
    return NULL;
  }
  longitud = strlen(texto) + 1;
  copia = (char *)malloc(longitud);
  if (copia == NULL) {
    return NULL;
  }
  memcpy(copia, texto, longitud);
  return copia;
}

char *zytra_normalizar_prefijo(const char *prefijo) {
  char *resultado;
  size_t longitud;

  if (prefijo == NULL || prefijo[0] == '\0') {
    return zytra_strdup("/");
  }
  resultado = zytra_strdup(prefijo);
  if (resultado == NULL) {
    return NULL;
  }
  if (resultado[0] != '/') {
    free(resultado);
    longitud = strlen(prefijo) + 2;
    resultado = (char *)malloc(longitud);
    if (resultado == NULL) {
      return NULL;
    }
    snprintf(resultado, longitud, "/%s", prefijo);
  }
  longitud = strlen(resultado);
  while (longitud > 1 && resultado[longitud - 1] == '/') {
    resultado[longitud - 1] = '\0';
    longitud--;
  }
  return resultado;
}

bool zytra_comienza_con(const char *texto, const char *prefijo) {
  size_t longitud;

  if (texto == NULL || prefijo == NULL) {
    return false;
  }
  longitud = strlen(prefijo);
  return strncmp(texto, prefijo, longitud) == 0;
}

bool zytra_ruta_invalida(const char *ruta) {
  return ruta == NULL || strstr(ruta, "..") != NULL || strchr(ruta, '\\') != NULL;
}

void zytra_normalizar_ruta_peticion(const char *ruta_entrada, char *ruta_salida,
                                    size_t tamano_salida) {
  const char *query;
  size_t longitud;

  if (ruta_entrada == NULL || ruta_entrada[0] == '\0') {
    snprintf(ruta_salida, tamano_salida, "%s", "/");
    return;
  }
  query = strchr(ruta_entrada, '?');
  longitud = query == NULL ? strlen(ruta_entrada) : (size_t)(query - ruta_entrada);
  if (longitud == 0) {
    snprintf(ruta_salida, tamano_salida, "%s", "/");
    return;
  }
  if (ruta_entrada[0] != '/') {
    snprintf(ruta_salida, tamano_salida, "/%.*s", (int)longitud, ruta_entrada);
    return;
  }
  snprintf(ruta_salida, tamano_salida, "%.*s", (int)longitud, ruta_entrada);
}
