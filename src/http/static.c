#include "internal.h"
#include "zytra/static.h"

typedef struct {
  bool en_uso;
  char *prefijo;
  char *directorio;
} zytra_estatico_interno;

static zytra_estatico_interno g_estaticos[ZYTRA_MAX_STATIC_MOUNTS];

static void zytra_static_liberar(zytra_estatico_interno *estatico) {
  if (estatico == NULL) {
    return;
  }
  free(estatico->prefijo);
  free(estatico->directorio);
  memset(estatico, 0, sizeof(*estatico));
}

bool zytra_static_montar(const char *prefijo, const char *directorio) {
  int indice;
  int libre = -1;
  char *prefijo_normalizado;

  prefijo_normalizado = zytra_normalizar_prefijo(prefijo);
  if (prefijo_normalizado == NULL) {
    return false;
  }

  for (indice = 0; indice < ZYTRA_MAX_STATIC_MOUNTS; indice++) {
    if (g_estaticos[indice].en_uso) {
      if (strcmp(g_estaticos[indice].prefijo, prefijo_normalizado) == 0) {
        zytra_static_liberar(&g_estaticos[indice]);
        libre = indice;
        break;
      }
    } else if (libre < 0) {
      libre = indice;
    }
  }

  if (libre < 0) {
    free(prefijo_normalizado);
    return false;
  }

  g_estaticos[libre].prefijo = prefijo_normalizado;
  g_estaticos[libre].directorio = zytra_strdup(directorio);
  g_estaticos[libre].en_uso = g_estaticos[libre].directorio != NULL;

  if (!g_estaticos[libre].en_uso) {
    zytra_static_liberar(&g_estaticos[libre]);
    return false;
  }

  return true;
}

bool zytra_static_resolver(const char *ruta, char *salida, size_t tamano_salida) {
  int indice;

  for (indice = 0; indice < ZYTRA_MAX_STATIC_MOUNTS; indice++) {
    const char *resto;
    const char *ruta_relativa;
    size_t prefijo_len;

    if (!g_estaticos[indice].en_uso) {
      continue;
    }

    prefijo_len = strlen(g_estaticos[indice].prefijo);
    if (!zytra_comienza_con(ruta, g_estaticos[indice].prefijo)) {
      continue;
    }
    if (strcmp(g_estaticos[indice].prefijo, "/") != 0 &&
        ruta[prefijo_len] != '\0' &&
        ruta[prefijo_len] != '/') {
      continue;
    }

    resto = ruta + prefijo_len;
    if (*resto == '\0' || strcmp(resto, "/") == 0) {
      ruta_relativa = "index.html";
    } else if (*resto == '/') {
      ruta_relativa = resto + 1;
    } else {
      ruta_relativa = resto;
    }

    if (zytra_ruta_invalida(ruta_relativa)) {
      return false;
    }

    snprintf(salida, tamano_salida, "%s/%s",
             g_estaticos[indice].directorio, ruta_relativa);
    return true;
  }

  return false;
}

const char *zytra_static_tipo_contenido(const char *ruta) {
  const char *extension = strrchr(ruta, '.');

  if (extension == NULL) {
    return "application/octet-stream";
  }
  if (ZYTRA_STRICMP(extension, ".html") == 0 ||
      ZYTRA_STRICMP(extension, ".htm") == 0) {
    return "text/html; charset=utf-8";
  }
  if (ZYTRA_STRICMP(extension, ".css") == 0) {
    return "text/css; charset=utf-8";
  }
  if (ZYTRA_STRICMP(extension, ".js") == 0) {
    return "application/javascript; charset=utf-8";
  }
  if (ZYTRA_STRICMP(extension, ".json") == 0) {
    return "application/json; charset=utf-8";
  }
  if (ZYTRA_STRICMP(extension, ".txt") == 0) {
    return "text/plain; charset=utf-8";
  }
  if (ZYTRA_STRICMP(extension, ".svg") == 0) {
    return "image/svg+xml";
  }
  if (ZYTRA_STRICMP(extension, ".png") == 0) {
    return "image/png";
  }
  if (ZYTRA_STRICMP(extension, ".jpg") == 0 ||
      ZYTRA_STRICMP(extension, ".jpeg") == 0) {
    return "image/jpeg";
  }
  if (ZYTRA_STRICMP(extension, ".gif") == 0) {
    return "image/gif";
  }
  if (ZYTRA_STRICMP(extension, ".ico") == 0) {
    return "image/x-icon";
  }

  return "application/octet-stream";
}

void zytra_static_limpiar(void) {
  int indice;

  for (indice = 0; indice < ZYTRA_MAX_STATIC_MOUNTS; indice++) {
    zytra_static_liberar(&g_estaticos[indice]);
  }
}
