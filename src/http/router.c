#include "internal.h"
#include "zytra/router.h"

typedef struct {
  bool en_uso;
  bool es_handler;
  char *metodo;
  char *ruta;
  char *cuerpo;
  char *tipo_contenido;
  int estado;
  zytra_router_handler_fn handler;
  void *datos_handler;
  zytra_router_handler_cleanup_fn cleanup;
} zytra_ruta_interna;

static zytra_ruta_interna g_rutas[ZYTRA_MAX_ROUTES];

void zytra_respuesta_inicializar(zytra_respuesta *respuesta) {
  if (respuesta == NULL) {
    return;
  }
  memset(respuesta, 0, sizeof(*respuesta));
}

void zytra_respuesta_liberar(zytra_respuesta *respuesta) {
  if (respuesta == NULL) {
    return;
  }
  if (respuesta->liberar_tipo_contenido) {
    free((char *)respuesta->tipo_contenido);
  }
  if (respuesta->liberar_cuerpo) {
    free((char *)respuesta->cuerpo);
  }
  if (respuesta->liberar_ubicacion) {
    free((char *)respuesta->ubicacion);
  }
  if (respuesta->liberar_cabeceras_extra) {
    free((char *)respuesta->cabeceras_extra);
  }
  memset(respuesta, 0, sizeof(*respuesta));
}

bool zytra_respuesta_establecer(zytra_respuesta *respuesta, int estado,
                                const char *tipo_contenido,
                                const char *cuerpo) {
  char *tipo_copia;
  char *cuerpo_copia;

  if (respuesta == NULL) {
    return false;
  }

  tipo_copia =
      zytra_strdup(tipo_contenido == NULL ? "text/plain; charset=utf-8"
                                          : tipo_contenido);
  cuerpo_copia = zytra_strdup(cuerpo == NULL ? "" : cuerpo);
  if (tipo_copia == NULL || cuerpo_copia == NULL) {
    free(tipo_copia);
    free(cuerpo_copia);
    return false;
  }

  zytra_respuesta_liberar(respuesta);
  respuesta->estado = estado;
  respuesta->tipo_contenido = tipo_copia;
  respuesta->cuerpo = cuerpo_copia;
  respuesta->liberar_tipo_contenido = true;
  respuesta->liberar_cuerpo = true;
  return true;
}

void zytra_respuesta_establecer_prestada(zytra_respuesta *respuesta, int estado,
                                         const char *tipo_contenido,
                                         const char *cuerpo) {
  if (respuesta == NULL) {
    return;
  }
  zytra_respuesta_liberar(respuesta);
  respuesta->estado = estado;
  respuesta->tipo_contenido =
      tipo_contenido == NULL ? "text/plain; charset=utf-8" : tipo_contenido;
  respuesta->cuerpo = cuerpo == NULL ? "" : cuerpo;
}

static void zytra_router_liberar(zytra_ruta_interna *ruta) {
  if (ruta == NULL) {
    return;
  }
  free(ruta->metodo);
  free(ruta->ruta);
  free(ruta->cuerpo);
  free(ruta->tipo_contenido);
  if (ruta->cleanup != NULL && ruta->datos_handler != NULL) {
    ruta->cleanup(ruta->datos_handler);
  }
  memset(ruta, 0, sizeof(*ruta));
}

bool zytra_router_agregar(const char *metodo, const char *ruta,
                          const char *cuerpo, const char *tipo_contenido,
                          int estado) {
  int indice;
  int libre = -1;

  for (indice = 0; indice < ZYTRA_MAX_ROUTES; indice++) {
    if (g_rutas[indice].en_uso) {
      if (ZYTRA_STRICMP(g_rutas[indice].metodo, metodo) == 0 &&
          strcmp(g_rutas[indice].ruta, ruta) == 0) {
        zytra_router_liberar(&g_rutas[indice]);
        libre = indice;
        break;
      }
    } else if (libre < 0) {
      libre = indice;
    }
  }

  if (libre < 0) {
    return false;
  }

  memset(&g_rutas[libre], 0, sizeof(g_rutas[libre]));
  g_rutas[libre].metodo = zytra_strdup(metodo);
  g_rutas[libre].ruta = zytra_normalizar_prefijo(ruta);
  g_rutas[libre].cuerpo = zytra_strdup(cuerpo);
  g_rutas[libre].tipo_contenido = zytra_strdup(tipo_contenido);
  g_rutas[libre].estado = estado;
  g_rutas[libre].en_uso = g_rutas[libre].metodo != NULL &&
                          g_rutas[libre].ruta != NULL &&
                          g_rutas[libre].cuerpo != NULL &&
                          g_rutas[libre].tipo_contenido != NULL;

  if (!g_rutas[libre].en_uso) {
    zytra_router_liberar(&g_rutas[libre]);
    return false;
  }

  return true;
}

bool zytra_router_agregar_handler(const char *metodo, const char *ruta,
                                  zytra_router_handler_fn handler,
                                  void *datos_handler,
                                  zytra_router_handler_cleanup_fn cleanup) {
  int indice;
  int libre = -1;

  if (handler == NULL) {
    return false;
  }

  for (indice = 0; indice < ZYTRA_MAX_ROUTES; indice++) {
    if (g_rutas[indice].en_uso) {
      if (ZYTRA_STRICMP(g_rutas[indice].metodo, metodo) == 0 &&
          strcmp(g_rutas[indice].ruta, ruta) == 0) {
        zytra_router_liberar(&g_rutas[indice]);
        libre = indice;
        break;
      }
    } else if (libre < 0) {
      libre = indice;
    }
  }

  if (libre < 0) {
    return false;
  }

  memset(&g_rutas[libre], 0, sizeof(g_rutas[libre]));
  g_rutas[libre].metodo = zytra_strdup(metodo);
  g_rutas[libre].ruta = zytra_normalizar_prefijo(ruta);
  g_rutas[libre].handler = handler;
  g_rutas[libre].datos_handler = datos_handler;
  g_rutas[libre].cleanup = cleanup;
  g_rutas[libre].es_handler = true;
  g_rutas[libre].en_uso =
      g_rutas[libre].metodo != NULL && g_rutas[libre].ruta != NULL;

  if (!g_rutas[libre].en_uso) {
    zytra_router_liberar(&g_rutas[libre]);
    return false;
  }

  return true;
}

bool zytra_router_resolver(const char *metodo, const char *ruta,
                           const zytra_http_request *request,
                           zytra_respuesta *respuesta) {
  int indice;

  for (indice = 0; indice < ZYTRA_MAX_ROUTES; indice++) {
    if (g_rutas[indice].en_uso &&
        ZYTRA_STRICMP(g_rutas[indice].metodo, metodo) == 0 &&
        strcmp(g_rutas[indice].ruta, ruta) == 0) {
      if (respuesta == NULL) {
        return true;
      }
      if (g_rutas[indice].es_handler) {
        if (!g_rutas[indice].handler(g_rutas[indice].datos_handler, request,
                                     respuesta)) {
          zytra_respuesta_establecer_prestada(
              respuesta, 500, "text/plain; charset=utf-8",
              "Error interno del handler");
        }
        return true;
      }
      zytra_respuesta_establecer_prestada(
          respuesta, g_rutas[indice].estado, g_rutas[indice].tipo_contenido,
          g_rutas[indice].cuerpo);
      return true;
    }
  }

  return false;
}

void zytra_router_limpiar(void) {
  int indice;

  for (indice = 0; indice < ZYTRA_MAX_ROUTES; indice++) {
    zytra_router_liberar(&g_rutas[indice]);
  }
}
